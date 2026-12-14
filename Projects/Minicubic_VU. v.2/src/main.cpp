#include <Arduino.h>
#include <LovyanGFX.hpp>
#include <math.h>
#include <driver/i2s.h>
#include "pioneer_logo.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

// ===================== НАСТРОЙКА ДИСПЛЕЯ ST7735S (LovyanGFX) =====================
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7735S _panel_instance;
  lgfx::Bus_SPI       _bus_instance;

public:
  LGFX(void) {
    {
      auto cfg = _bus_instance.config();
      cfg.spi_host    = SPI2_HOST;
      cfg.spi_mode    = 0;
      cfg.freq_write  = 20000000;
      cfg.freq_read   = 16000000;
      cfg.spi_3wire   = true;
      cfg.use_lock    = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk    = 4;   // Экран пин 3 (SCK)
      cfg.pin_mosi    = 6;   // Экран пин 4 (SDA)
      cfg.pin_miso    = -1;
      cfg.pin_dc      = 10;  // Экран пин 6 (RS)
      _bus_instance.config(cfg);
      _panel_instance.setBus(&_bus_instance);
    }
    {
      auto cfg = _panel_instance.config();
      cfg.pin_cs           = 7;   // Экран пин 7 (CS)
      cfg.pin_rst          = 3;   // Экран пин 5 (RES)
      cfg.pin_busy         = -1;
      cfg.panel_width      = 128;
      cfg.panel_height     = 160;
      cfg.offset_x         = 0;   // Если по краю полоска шума — поставьте 2
      cfg.offset_y         = 0;   // Если по краю полоска шума — поставьте 1
      cfg.offset_rotation  = 0;
      cfg.dummy_read_pixel = 8;
      cfg.dummy_read_bits  = 1;
      cfg.readable         = false;
      cfg.invert           = false;
      cfg.rgb_order        = true; // Порядок RGB для вашей матрицы
      cfg.dlen_16bit       = false;
      cfg.bus_shared       = false;
      _panel_instance.config(cfg);
    }
    setPanel(&_panel_instance);
  }
};

// ===================== ПИНЫ КНОПКИ И МИКРОФОНА =====================
#define BUTTON_PIN  9     // Кнопка переключения режимов (совпадает с BOOT)
#define I2S_WS      0     // INMP441 WS
#define I2S_SCK     1     // INMP441 SCK
#define I2S_SD      5     // INMP441 SD
#define I2S_PORT    I2S_NUM_0

// ===================== ВАША КАЛИБРОВКА МИКРОФОНА И СПЕКТРА =====================
#define SAMPLE_RATE       16000
#define SAMPLES_COUNT     256
#define MIC_GAIN_DB       15.0f   // Ваше усиление микрофона (дБ)
#define NOISE_FLOOR_DB   -23.0f   // Ваш порог тишины для PLAY и лого Pioneer

#define SPEC_BANDS        24      // Количество столбцов анализатора
#define SPEC_SEGMENTS     26      // Сегментов в высоту
#define SPEC_GAIN_OFFSET  3.0f    // Ваша чувствительность столбиков спектра
#define SPEC_FLOOR_DB    -23.0f   // Нижняя граница шкалы спектра (дБ)
#define SPEC_CEIL_DB       4.0f   // Верхняя граница шкалы спектра (дБ)
#define SPEC_SHOW_PEAK    true    // Серые падающие плитки пиков (как в Winamp)

// ===================== НАСТРОЙКИ ЛОГО PIONEER И ЭКРАНА СНА =====================
#define SLEEP_TIMEOUT_MS    60000UL // Время тишины до сна (60000 мс = 1 минута)
#define SLEEP_WAKE_DB       -23.0f  // Порог громкости (дБ): выше него — музыка играет / выход из сна

// Яркость логотипа Pioneer в такт музыке (256 = 100% оригинала, >256 = яркая вспышка на пиках)
#define PIONEER_MIN_BRIGHT  65      // Тусклое свечение в тишине (режим 2)
#define PIONEER_MAX_BRIGHT  420     // Максимальная вспышка неона на басах/пиках

// Яркость логотипа Pioneer на экране сна (плавное «дыхание»; задайте одинаково для статики)
#define SLEEP_BRIGHT_MIN    150      // Минимум дыхания во сне
#define SLEEP_BRIGHT_MAX    300     // Максимум дыхания во сне
#define SLEEP_BREATH_MS     4500UL  // Длительность одного цикла дыхания (мс)

// ===================== ЭКРАН 160x128 =====================
#define SCREEN_W 160
#define SCREEN_H 128

LGFX tft;
LGFX_Sprite spr(&tft);

// ===================== ЦВЕТА (RGB565) =====================
static const uint16_t COLOR_BG         = 0x0000;
static const uint16_t COLOR_WHITE      = 0xFFFF;
static const uint16_t COLOR_RED        = 0xF800;
static const uint16_t COLOR_RED_DARK   = 0x4000;
static const uint16_t COLOR_ORANGE     = 0xFB40; // Оранжевый (для надписи dev by Goosiok)
static const uint16_t COLOR_GREEN_DARK = 0x0260;
static const uint16_t COLOR_GREEN_BR   = 0x07E0;
static const uint16_t COLOR_GRAY       = 0x7BEF;
static const uint16_t COLOR_DARK_GRAY  = 0x528A;
static const uint16_t COLOR_LIGHT_GRAY = 0xBDF7;
static const uint16_t COLOR_LIGHT_PINK = 0xFB56; // Яркий розовый (Hot Pink)

// Цвета для Winamp-анализатора спектра
static const uint16_t COLOR_WINAMP_PEAK  = 0xC618; // Серые падающие плитки пиков
static const uint16_t COLOR_WINAMP_OFF   = 0x1082; // Тусклая сетка неактивных плиток
static const uint16_t COLOR_WINAMP_GRID  = 0x2104; // Горизонтальные линии сетки dB
static const uint16_t COLOR_WINAMP_AXIS  = 0x52AA; // Оси шкалы сбоку и снизу
static const uint16_t COLOR_WINAMP_DB    = 0xFEA0; // Тёплый жёлто-золотой для шкалы dB
static const uint16_t COLOR_WINAMP_FREQ  = 0xCE59; // Светло-серый для шкалы частот снизу

// Классический градиент Winamp снизу вверх (зелёный -> салатовый -> жёлтый -> оранжевый -> красный)
static const uint16_t winampPalette[SPEC_SEGMENTS] = {
  0x06A0, 0x0EC0, 0x16E0, 0x1F00, 0x2F20, 0x3740, 0x3F60, 0x4780,
  0x6780, 0x8780, 0xA780, 0xC780, 0xE780, 0xEF20, 0xF6A0, 0xFE40,
  0xFDE0, 0xFD40, 0xFCA0, 0xFBE0, 0xFB40, 0xFA80, 0xF9C0, 0xF900,
  0xF880, 0xF000
};

// ===================== СОСТОЯНИЕ И РЕЖИМЫ =====================
// 0 = VU-метр, 1 = Winamp анализатор спектра, 2 = Заставка Pioneer (в такт музыке)
int mode = 0;
bool lastBtnState = HIGH;
unsigned long lastBtnTime = 0;

bool isSleeping = false;
unsigned long lastSoundTime = 0;

int32_t i2sBuffer[SAMPLES_COUNT];
float currentDb = -50.0f;
float pioneerGlow = 0.0f;

// ===================== БУФЕРЫ FFT И СПЕКТРА =====================
static float vReal[SAMPLES_COUNT];
static float vImag[SAMPLES_COUNT];
static float hannWin[SAMPLES_COUNT];
static float cosLut[SAMPLES_COUNT / 2];
static float sinLut[SAMPLES_COUNT / 2];

static const uint8_t bandStart[SPEC_BANDS] = {
  1,  2,  3,  4,  5,  6,  7,  8, 10, 12, 14, 17,
 20, 24, 28, 33, 39, 46, 54, 63, 73, 84, 96, 110
};
static const uint8_t bandEnd[SPEC_BANDS] = {
  1,  2,  3,  4,  5,  6,  7,  9, 11, 13, 16, 19,
 23, 27, 32, 38, 45, 53, 62, 72, 83, 95, 109, 124
};

static float   bandLevel[SPEC_BANDS] = {0};
static float   peakLevel[SPEC_BANDS] = {0};
static uint8_t peakHold[SPEC_BANDS]  = {0};

// ===================== ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ =====================
float mapFloat(float x, float in_min, float in_max, float out_min, float out_max) {
  if (x < in_min) x = in_min;
  if (x > in_max) x = in_max;
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

// ===================== ВСТРОЕННОЕ БПФ (RADIX-2 FFT) =====================
void initFFT() {
  for (int i = 0; i < SAMPLES_COUNT; i++) {
    hannWin[i] = 0.5f * (1.0f - cosf(2.0f * M_PI * i / (SAMPLES_COUNT - 1)));
  }
  for (int i = 0; i < SAMPLES_COUNT / 2; i++) {
    float angle = -2.0f * M_PI * i / SAMPLES_COUNT;
    cosLut[i] = cosf(angle);
    sinLut[i] = sinf(angle);
  }
}

void computeFFT() {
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

// ===================== ИНИЦИАЛИЗАЦИЯ I2S (INMP441) =====================
void setupI2S() {
  i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 4,
    .dma_buf_len = SAMPLES_COUNT,
    .use_apll = false,
    .tx_desc_auto_clear = false,
    .fixed_mclk = 0
  };

  i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_SCK,
    .ws_io_num = I2S_WS,
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num = I2S_SD
  };

  i2s_driver_install(I2S_PORT, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_PORT, &pin_config);
  i2s_zero_dma_buffer(I2S_PORT);
}

// Читает звук: всегда обновляет currentDb (для VU-метра, лого и таймера сна)
// При computeSpectrum=true дополнительно считает 24 полосы спектра
void readAudio(bool computeSpectrum) {
  size_t bytesRead = 0;
  i2s_read(I2S_PORT, &i2sBuffer, sizeof(i2sBuffer), &bytesRead, 25 / portTICK_PERIOD_MS);
  int count = bytesRead / sizeof(int32_t);
  if (count <= 0) return;

  double mean = 0.0;
  for (int i = 0; i < count; i++) {
    mean += (double)(i2sBuffer[i] >> 8);
  }
  mean /= count;

  // 1. Общий уровень громкости currentDb
  double sumSq = 0.0;
  for (int i = 0; i < count; i++) {
    double s = (double)(i2sBuffer[i] >> 8) - mean;
    sumSq += s * s;
  }
  double rms = sqrt(sumSq / count);
  if (rms < 1.0) rms = 1.0;

  float rawDb = 20.0f * log10f((float)(rms / 8388608.0)) + MIC_GAIN_DB;
  if (rawDb < -50.0f) rawDb = -50.0f;
  if (rawDb > 10.0f)  rawDb = 10.0f;

  float alpha = (rawDb > currentDb) ? 0.45f : 0.14f;
  currentDb = currentDb + alpha * (rawDb - currentDb);

  // 2. Расчёт FFT спектра (режим 1) с подавлением НЧ-гула
  if (computeSpectrum) {
    static float hpPrevX = 0.0f;
    static float hpPrevY = 0.0f;

    for (int i = 0; i < SAMPLES_COUNT; i++) {
      float x = (i < count) ? (float)(((double)(i2sBuffer[i] >> 8) - mean) / 8388608.0) : 0.0f;
      float y = x - hpPrevX + 0.96f * hpPrevY;
      hpPrevX = x;
      hpPrevY = y;

      vReal[i] = y * hannWin[i];
      vImag[i] = 0.0f;
    }

    computeFFT();

    static const float lowCutDb[4] = {-14.0f, -9.0f, -4.0f, -1.5f};

    for (int b = 0; b < SPEC_BANDS; b++) {
      float maxMag = 0.0f;
      for (int k = bandStart[b]; k <= bandEnd[b]; k++) {
        float mag = sqrtf(vReal[k] * vReal[k] + vImag[k] * vImag[k]);
        if (mag > maxMag) maxMag = mag;
      }

      float norm = maxMag / (SAMPLES_COUNT * 0.25f);
      if (norm < 1e-6f) norm = 1e-6f;

      float trimDb = (b < 4) ? lowCutDb[b] : 0.0f;
      float bandDb = 20.0f * log10f(norm) + MIC_GAIN_DB + SPEC_GAIN_OFFSET + trimDb + (b * 0.45f);
      float target = mapFloat(bandDb, SPEC_FLOOR_DB, SPEC_CEIL_DB, 0.0f, (float)SPEC_SEGMENTS);

      if (target > bandLevel[b]) {
        bandLevel[b] = bandLevel[b] + 0.65f * (target - bandLevel[b]);
      } else {
        bandLevel[b] = bandLevel[b] + 0.22f * (target - bandLevel[b]);
      }

      // Задержка и плавное падение серой плитки пика (как в Winamp)
      if (bandLevel[b] >= peakLevel[b]) {
        peakLevel[b] = bandLevel[b];
        peakHold[b]  = 12;
      } else if (peakHold[b] > 0) {
        peakHold[b]--;
      } else {
        peakLevel[b] -= 0.38f;
        if (peakLevel[b] < 0.0f) peakLevel[b] = 0.0f;
      }
    }
  }
}

// ===================== КОНТРОЛЬ ЭКРАНА СНА (ТАЙМЕР 1 МИНУТА) =====================
void updateSleepState() {
  if (currentDb > SLEEP_WAKE_DB) {
    lastSoundTime = millis();
    if (isSleeping) {
      isSleeping = false;
    }
  } else if (!isSleeping && (millis() - lastSoundTime >= SLEEP_TIMEOUT_MS)) {
    isSleeping = true;
  }
}

// ===================== ОТРИСОВКА КАРТИНКИ PIONEER С ЯРКОСТЬЮ =====================
void drawPioneerLogo(uint16_t scale256) {
  spr.fillSprite(COLOR_BG);

  const int startX = (SCREEN_W - PIONEER_LOGO_W) / 2;
  const int startY = (SCREEN_H - PIONEER_LOGO_H) / 2;

  for (int y = 0; y < PIONEER_LOGO_H; y++) {
    int rowOffset = y * PIONEER_LOGO_W;
    for (int x = 0; x < PIONEER_LOGO_W; x++) {
      uint16_t c = pgm_read_word(&pioneerLogo[rowOffset + x]);
      if (c == 0) continue;

      uint32_t r = ((uint32_t)((c >> 11) & 0x1F) * scale256) >> 8;
      uint32_t g = ((uint32_t)((c >> 5)  & 0x3F) * scale256) >> 8;
      uint32_t b = ((uint32_t)( c        & 0x1F) * scale256) >> 8;
      if (r > 31) r = 31;
      if (g > 63) g = 63;
      if (b > 31) b = 31;

      uint16_t outColor = (uint16_t)((r << 11) | (g << 5) | b);
      spr.drawPixel(startX + x, startY + y, outColor);
    }
  }

  spr.pushSprite(0, 0);
}

// ===================== ЭКРАН ЗАГРУЗКИ =====================
void drawBootScreen() {
  for (int p = 0; p <= 100; p += 5) {
    spr.fillSprite(COLOR_BG);
    spr.setTextDatum(lgfx::middle_center);
    spr.setFont(&fonts::Font2);
    spr.setTextColor(COLOR_ORANGE, COLOR_BG);
    spr.drawString("dev by Goosiok", SCREEN_W / 2, 42);

    int barW = 104, barH = 10;
    int barX = (SCREEN_W - barW) / 2;
    int barY = 66;
    spr.drawRect(barX, barY, barW, barH, COLOR_WHITE);
    spr.fillRect(barX + 2, barY + 2, (barW - 4) * p / 100, barH - 4, COLOR_RED);

    spr.setFont(&fonts::Font0);
    spr.setTextColor(COLOR_GRAY, COLOR_BG);
    spr.drawString("LOADING SYSTEM...", SCREEN_W / 2, 92);
    spr.pushSprite(0, 0);
    delay(25);
  }
}

// ===================== РЕЖИМ 0 (1-Й): РЕТРО VU-МЕТР =====================
void drawVuMeter() {
  spr.fillSprite(COLOR_BG);

  spr.setTextDatum(lgfx::top_center);
  spr.setFont(&fonts::Font0);
  spr.setTextColor(COLOR_LIGHT_PINK, COLOR_BG);
  spr.drawString("PIONEER", 80, 6);
  spr.setTextColor(COLOR_GRAY, COLOR_BG);
  spr.drawString("RETRO VU METER", 80, 16);

  bool isPlaying = (currentDb > NOISE_FLOOR_DB);
  spr.fillRect(10, 8, 16, 7, isPlaying ? COLOR_GREEN_BR : COLOR_GREEN_DARK);
  spr.setTextColor(isPlaying ? COLOR_GREEN_BR : COLOR_DARK_GRAY, COLOR_BG);
  spr.drawString("PLAY", 18, 18);

  bool isOver = (currentDb >= 0.0f);
  spr.fillRect(134, 8, 16, 7, isOver ? COLOR_RED : COLOR_RED_DARK);
  spr.setTextColor(isOver ? COLOR_RED : COLOR_DARK_GRAY, COLOR_BG);
  spr.drawString("PEAK", 142, 18);

  const int scaleY = 62;
  const int ticksX[8] = {14, 34, 54, 74, 94, 114, 130, 146};
  const char* labels[8] = {"-50", "-40", "-30", "-20", "-10", "0", "5", "10"};

  spr.drawFastHLine(14, scaleY, 100, COLOR_WHITE);
  spr.drawRect(114, scaleY - 3, 33, 7, COLOR_RED);

  for (int x = 14; x <= 114; x += 5) {
    spr.drawFastVLine(x, scaleY - 2, 5, COLOR_WHITE);
  }
  for (int x = 114; x <= 146; x += 4) {
    spr.drawFastVLine(x, scaleY - 3, 7, COLOR_RED);
  }

  spr.setTextDatum(lgfx::bottom_center);
  for (int i = 0; i < 8; i++) {
    uint16_t col = (i >= 5) ? COLOR_RED : COLOR_WHITE;
    spr.drawFastVLine(ticksX[i], scaleY - 6, 12, col);
    spr.setTextColor(col, COLOR_BG);
    spr.drawString(labels[i], ticksX[i], scaleY - 9);
  }

  spr.setTextDatum(lgfx::top_center);
  spr.setTextColor(COLOR_RED, COLOR_BG);
  spr.drawString("OVER LOAD", 128, scaleY + 9);

  float targetX = mapFloat(currentDb, -50.0f, 10.0f, 14.0f, 146.0f);
  float pivotX = 80.0f;
  float pivotY = 104.0f;
  float dx = targetX - pivotX;
  float dy = (float)scaleY - pivotY;
  int tipX = (int)(pivotX + dx * 1.14f);
  int tipY = (int)(pivotY + dy * 1.14f);

  spr.drawLine((int)pivotX, (int)pivotY, tipX, tipY, COLOR_RED);
  spr.drawLine((int)pivotX + 1, (int)pivotY, tipX + 1, tipY, COLOR_RED);

  spr.fillRect(62, 92, 36, 18, COLOR_BG);
  spr.setTextDatum(lgfx::middle_center);
  spr.setFont(&fonts::Font2);
  spr.setTextColor(COLOR_WHITE, COLOR_BG);
  spr.drawString("dB", 80, 101);

  spr.setTextDatum(lgfx::bottom_center);
  spr.setFont(&fonts::Font0);
  spr.setTextColor(COLOR_LIGHT_GRAY, COLOR_BG);
  spr.drawString("PEAK POWER LEVEL", 80, 124);

  spr.pushSprite(0, 0);
}

// ===================== РЕЖИМ 1 (2-Й): WINAMP АНАЛИЗАТОР СПЕКТРА =====================
void drawSpectrumMode() {
  spr.fillSprite(COLOR_BG);

  // 24 столбца (ширина плитки 4 px, зазор 1 px; высота плитки 3 px, зазор 1 px)
  const int startX = 36;
  const int barW   = 4;
  const int pitchX = 5;
  const int segH   = 3;
  const int pitchY = 4;
  const int baseY  = 107; // Нижний сегмент y=107..109, верхний y=7..9
  const int axisX  = 33;
  const int axisY  = 111;

  // 1. Шкала dB сбоку (под ваш диапазон -23 .. +4 dB) и линии сетки
  const char* dbLabels[6] = {"+4dB", "0dB", "-6dB", "-12dB", "-18dB", "-23dB"};
  const uint8_t dbSegs[6] = {25, 21, 16, 10, 5, 0};

  spr.setFont(&fonts::Font0);
  spr.setTextDatum(lgfx::middle_right);
  spr.setTextColor(COLOR_WINAMP_DB, COLOR_BG);

  for (int i = 0; i < 6; i++) {
    int yTick = baseY - dbSegs[i] * pitchY + 1;
    spr.drawString(dbLabels[i], axisX - 3, yTick);
    spr.drawFastHLine(axisX - 1, yTick, 2, COLOR_WINAMP_AXIS);
    spr.drawFastHLine(axisX + 1, yTick, 122, COLOR_WINAMP_GRID);
  }

  // Оси сбоку и снизу
  spr.drawFastVLine(axisX, 6, axisY - 5, COLOR_WINAMP_AXIS);
  spr.drawFastHLine(axisX, axisY, 124, COLOR_WINAMP_AXIS);

  // 2. Отрисовка 24 столбцов с градиентом Winamp и серыми падающими плитками пиков
  for (int b = 0; b < SPEC_BANDS; b++) {
    int x = startX + b * pitchX;

    int activeSegs = (int)(bandLevel[b] + 0.5f);
    if (activeSegs > SPEC_SEGMENTS) activeSegs = SPEC_SEGMENTS;

    int peakSeg = (int)(peakLevel[b] + 0.5f);
    if (peakSeg > SPEC_SEGMENTS) peakSeg = SPEC_SEGMENTS;

    for (int s = 0; s < SPEC_SEGMENTS; s++) {
      int y = baseY - s * pitchY;
      uint16_t segColor;

      if (SPEC_SHOW_PEAK && peakSeg > 0 && s == peakSeg - 1) {
        segColor = COLOR_WINAMP_PEAK; // Серая падающая плитка пика (как в Winamp)
      } else if (s < activeSegs) {
        segColor = winampPalette[s];  // Градиент Winamp (зелёный -> жёлтый -> оранжевый -> красный)
      } else {
        segColor = COLOR_WINAMP_OFF;  // Неактивная тёмная плитка
      }

      spr.fillRect(x, y, barW, segH, segColor);
    }
  }

  // 3. Нижняя шкала частот (соответствует реальным полосам БПФ при 16 кГц)
  const int labelY = 120;
  spr.setTextDatum(lgfx::middle_center);
  spr.setTextColor(COLOR_WINAMP_FREQ, COLOR_BG);

  spr.drawString("63",   42, labelY);
  spr.drawString("400",  68, labelY);
  spr.drawString("1K",   95, labelY);
  spr.drawString("2K2", 122, labelY);
  spr.drawString("7K",  149, labelY);

  spr.pushSprite(0, 0);
}

// ===================== РЕЖИМ 2 (3-Й): ЗАСТАВКА PIONEER В ТАКТ МУЗЫКЕ =====================
void drawPioneerMusicMode() {
  float targetGlow = mapFloat(currentDb, NOISE_FLOOR_DB, 2.0f, 0.0f, 1.0f);
  float alpha = (targetGlow > pioneerGlow) ? 0.60f : 0.18f;
  pioneerGlow = pioneerGlow + alpha * (targetGlow - pioneerGlow);

  uint16_t scale = (uint16_t)(PIONEER_MIN_BRIGHT + pioneerGlow * (PIONEER_MAX_BRIGHT - PIONEER_MIN_BRIGHT));
  drawPioneerLogo(scale);
}

// ===================== ЭКРАН СНА: ПРИГЛУШЁННОЕ «ДЫШАЩЕЕ» ЛОГО PIONEER =====================
void drawSleepMode() {
  float phase = (float)(millis() % SLEEP_BREATH_MS) * (2.0f * M_PI / (float)SLEEP_BREATH_MS);
  float wave  = 0.5f - 0.5f * cosf(phase);
  uint16_t scale = (uint16_t)(SLEEP_BRIGHT_MIN + wave * (SLEEP_BRIGHT_MAX - SLEEP_BRIGHT_MIN));
  drawPioneerLogo(scale);
}

// ===================== КНОПКА ПЕРЕКЛЮЧЕНИЯ РЕЖИМОВ (GPIO 9) =====================
void handleButton() {
  bool reading = digitalRead(BUTTON_PIN);
  if (reading == LOW && lastBtnState == HIGH && (millis() - lastBtnTime > 250)) {
    lastBtnTime = millis();
    lastSoundTime = millis(); // Нажатие кнопки всегда сбрасывает таймер сна

    if (isSleeping) {
      isSleeping = false;     // Первое нажатие во сне — пробуждает прошлый режим
    } else {
      mode = (mode + 1) % 3;
    }
  }
  lastBtnState = reading;
}

// ===================== SETUP & LOOP =====================
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== START ===");
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  tft.init();
  tft.setRotation(1); // Альбомная 160x128 (поставьте 3, если экран перевёрнут)
  tft.fillScreen(COLOR_BG);

  spr.setColorDepth(16);
  spr.createSprite(SCREEN_W, SCREEN_H);
  drawBootScreen();

  initFFT();
  setupI2S();

  lastSoundTime = millis();
  Serial.println("=== READY ===");
}

void loop() {
  handleButton();

  if (isSleeping) {
    readAudio(false);
    updateSleepState();
    if (isSleeping) {
      drawSleepMode();
    }
  } else if (mode == 0) {
    readAudio(false);
    updateSleepState();
    drawVuMeter();
  } else if (mode == 1) {
    readAudio(true);
    updateSleepState();
    drawSpectrumMode();
  } else {
    readAudio(false);
    updateSleepState();
    drawPioneerMusicMode();
  }
}