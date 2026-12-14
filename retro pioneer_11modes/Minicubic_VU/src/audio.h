#pragma once
#include <Arduino.h>
#include <math.h>
#include <driver/i2s.h>
#include "config.h"
#include "assets.h"
#include "display.h"

// ===================== ГЛОБАЛЬНЫЕ ДАННЫЕ АУДИО =====================
static int32_t i2sBuffer[SAMPLES_COUNT];
static int16_t waveSamples[SAMPLES_COUNT]; // Нормализованная волна (-32767..32767) для CRT-осциллографа
static float   currentDb   = -50.0f;
static float   lastRawDb   = -50.0f;

// Буферы FFT и 24-полосного спектра (общие для Winamp и Неонового пульсара)
static float   vReal[SAMPLES_COUNT];
static float   vImag[SAMPLES_COUNT];
static float   hannWin[SAMPLES_COUNT];
static float   cosLut[SAMPLES_COUNT / 2];
static float   sinLut[SAMPLES_COUNT / 2];

static float   bandPx[SPEC_BANDS]   = {0};
static float   peakPx[SPEC_BANDS]   = {0};
static uint8_t peakHold[SPEC_BANDS] = {0};

// ===================== ВСТРОЕННОЕ БПФ (RADIX-2 FFT) =====================
static void initFFT() {
  for (int i = 0; i < SAMPLES_COUNT; i++) {
    hannWin[i] = 0.5f * (1.0f - cosf(2.0f * M_PI * i / (SAMPLES_COUNT - 1)));
  }
  for (int i = 0; i < SAMPLES_COUNT / 2; i++) {
    float angle = -2.0f * M_PI * i / SAMPLES_COUNT;
    cosLut[i] = cosf(angle);
    sinLut[i] = sinf(angle);
  }
}

static void computeFFT() {
  int j = 0;
  for (int i = 1; i < SAMPLES_COUNT; i++) {
    int bit = SAMPLES_COUNT >> 1;
    while (j & bit) {
      j ^= bit;
      bit >>= 1;
    }
    j ^= bit;
    if (i < j) {
      float tmpR = vReal[i]; vReal[i] = vReal[j]; vReal[j] = tmpR;
      float tmpI = vImag[i]; vImag[i] = vImag[j]; vImag[j] = tmpI;
    }
  }

  for (int len = 2; len <= SAMPLES_COUNT; len <<= 1) {
    int halfLen = len >> 1;
    int step = SAMPLES_COUNT / len;
    for (int i = 0; i < SAMPLES_COUNT; i += len) {
      int idx = 0;
      for (int k = 0; k < halfLen; k++) {
        float wR = cosLut[idx];
        float wI = sinLut[idx];
        idx += step;

        int u = i + k;
        int v = u + halfLen;
        float tR = wR * vReal[v] - wI * vImag[v];
        float tI = wR * vImag[v] + wI * vReal[v];

        vReal[v] = vReal[u] - tR;
        vImag[v] = vImag[u] - tI;
        vReal[u] += tR;
        vImag[u] += tI;
      }
    }
  }
}

// ===================== ИНИЦИАЛИЗАЦИЯ И ЧТЕНИЕ I2S =====================
static void setupI2S() {
  i2s_config_t i2sConfig = {
    .mode                 = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate          = SAMPLE_RATE,
    .bits_per_sample      = I2S_BITS_PER_SAMPLE_32BIT,
    .channel_format       = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags     = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count        = 4,
    .dma_buf_len          = SAMPLES_COUNT,
    .use_apll             = false,
    .tx_desc_auto_clear   = false,
    .fixed_mclk           = 0
  };

  i2s_pin_config_t pinConfig = {
    .bck_io_num   = I2S_SCK,
    .ws_io_num    = I2S_WS,
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num  = I2S_SD
  };

  i2s_driver_install(I2S_PORT, &i2sConfig, 0, NULL);
  i2s_set_pin(I2S_PORT, &pinConfig);
  i2s_zero_dma_buffer(I2S_PORT);
}

// Целочисленный DC/RMS (без 64-битного double) + опциональный расчёт волны и 24-полосного БПФ
static void readAudio(bool computeSpectrum, bool captureWave = false) {
  size_t bytesRead = 0;
  i2s_read(I2S_PORT, &i2sBuffer, sizeof(i2sBuffer), &bytesRead, 25 / portTICK_PERIOD_MS);
  int count = (int)(bytesRead / sizeof(int32_t));
  if (count <= 0) return;

  int64_t sum = 0;
  for (int i = 0; i < count; i++) {
    sum += (i2sBuffer[i] >> 8);
  }
  int32_t mean = (int32_t)(sum / count);

  int64_t sumSq = 0;
  for (int i = 0; i < count; i++) {
    int32_t s = (i2sBuffer[i] >> 8) - mean;
    sumSq += (int64_t)s * (int64_t)s;
    if (captureWave) {
      int32_t v = s >> 7; // Масштабируем 24-бит -> 16-бит с запасом
      if (v >  32767) v =  32767;
      if (v < -32767) v = -32767;
      waveSamples[i] = (int16_t)v;
    }
  }
  if (captureWave) {
    for (int i = count; i < SAMPLES_COUNT; i++) waveSamples[i] = 0;
  }

  static const float INV_FULL_SCALE = 1.0f / 8388608.0f;
  float rms = sqrtf((float)sumSq / (float)count);
  if (rms < 1.0f) rms = 1.0f;

  float rawDb = 20.0f * log10f(rms * INV_FULL_SCALE) + MIC_GAIN_DB;
  if (rawDb < -50.0f) rawDb = -50.0f;
  if (rawDb > 10.0f)  rawDb = 10.0f;
  lastRawDb = rawDb;

  float alpha = (rawDb > currentDb) ? VU_ATTACK_ALPHA : VU_RELEASE_ALPHA;
  currentDb += alpha * (rawDb - currentDb);

  if (!computeSpectrum) return;

  static float hpPrevX = 0.0f;
  static float hpPrevY = 0.0f;

  for (int i = 0; i < SAMPLES_COUNT; i++) {
    float x = (i < count) ? (float)((i2sBuffer[i] >> 8) - mean) * INV_FULL_SCALE : 0.0f;
    float y = x - hpPrevX + SPEC_HPF_COEFF * hpPrevY;
    hpPrevX = x;
    hpPrevY = y;

    vReal[i] = y * hannWin[i];
    vImag[i] = 0.0f;
  }

  computeFFT();

  static const float INV_PARSEVAL_DENOM = 2.0f / ((float)SAMPLES_COUNT * (float)SAMPLES_COUNT * 0.37354f);
  float rawBandDb[SPEC_BANDS];
  float maxBandDb = -120.0f;

  for (int b = 0; b < SPEC_BANDS; b++) {
    float sumP2 = 0.0f;
    for (int k = bandStart[b]; k <= bandEnd[b]; k++) {
      sumP2 += vReal[k] * vReal[k] + vImag[k] * vImag[k];
    }

    float bandEnergy = sumP2 * INV_PARSEVAL_DENOM;
    if (bandEnergy < 1e-14f) bandEnergy = 1e-14f;

    float trimDb = (b < 4) ? SPEC_LOW_CUT_DB[b] : 0.0f;
    float bDb = 10.0f * log10f(bandEnergy) + MIC_GAIN_DB + trimDb + (b * SPEC_TREBLE_TILT);
    rawBandDb[b] = bDb;
    if (bDb > maxBandDb) maxBandDb = bDb;
  }

  float alignDb = rawDb - maxBandDb;
  if (alignDb < 0.0f)  alignDb = 0.0f;
  if (alignDb > 12.0f) alignDb = 12.0f;

  for (int b = 0; b < SPEC_BANDS; b++) {
    float finalDb  = rawBandDb[b] + alignDb + SPEC_GAIN_OFFSET;
    float targetPx = mapFloat(finalDb, SPEC_FLOOR_DB, SPEC_CEIL_DB, 0.0f, (float)SPEC_HEIGHT_PX);

    float kSmooth = (targetPx > bandPx[b]) ? SPEC_ATTACK : SPEC_RELEASE;
    bandPx[b] += kSmooth * (targetPx - bandPx[b]);

    if (bandPx[b] >= peakPx[b]) {
      peakPx[b]   = bandPx[b];
      peakHold[b] = SPEC_PEAK_HOLD;
    } else if (peakHold[b] > 0) {
      peakHold[b]--;
    } else {
      peakPx[b] -= SPEC_PEAK_FALL;
      if (peakPx[b] < 0.0f) peakPx[b] = 0.0f;
    }
  }
}
