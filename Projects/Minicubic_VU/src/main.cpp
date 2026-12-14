#include <Arduino.h>
#include <LovyanGFX.hpp>
#include <math.h>
#include <driver/i2s.h>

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

// ===================== НАСТРОЙКИ МИКРОФОНА И СПЕКТРА =====================
#define SAMPLE_RATE       16000
#define SAMPLES_COUNT     256
#define MIC_GAIN_DB       15.0f
#define NOISE_FLOOR_DB   -23.0f

#define SPEC_BANDS        24      // Количество полос анализатора
#define SPEC_SEGMENTS     26      // Сегментов в высоту на каждой полосе
#define SPEC_GAIN_OFFSET  3.0f    // Чувствительность столбиков спектра (больше = выше)
#define SPEC_FLOOR_DB    -23.0f   // Порог тишины спектра (поднимайте к 0, если в тишине мигают низы)
#define SPEC_SHOW_PEAK    true   // Поставьте true, если захотите вернуть плавающий пик

// ===================== ЭКРАН 160x128 =====================
#define SCREEN_W 160
#define SCREEN_H 128

LGFX tft;
LGFX_Sprite spr(&tft);

// ===================== ЦВЕТА (RGB565, строго uint16_t) =====================
static const uint16_t COLOR_BG         = 0x0000;
static const uint16_t COLOR_WHITE      = 0xFFFF;
static const uint16_t COLOR_RED        = 0xF800;
static const uint16_t COLOR_RED_DARK   = 0x4000;
static const uint16_t COLOR_GREEN_DARK = 0x0260;
static const uint16_t COLOR_GREEN_BR   = 0x07E0;
static const uint16_t COLOR_GRAY       = 0x7BEF;
static const uint16_t COLOR_DARK_GRAY  = 0x528A;
static const uint16_t COLOR_LIGHT_GRAY = 0xBDF7;
static const uint16_t COLOR_LIGHT_PINK = 0xFB56; // Яркий розовый (Hot Pink)

// Цвета для LED-анализатора спектра
static const uint16_t COLOR_LED_GREEN  = 0x17EE; // Мятно-зелёный (основные сегменты и подписи)
static const uint16_t COLOR_LED_ORANGE = 0xFB40; // Оранжевый (верхняя зона)
static const uint16_t COLOR_LED_RED    = 0xF800; // Красный (максимальные пики)
static const uint16_t COLOR_LED_OFF    = 0x1122; // Тусклая сетка неактивных сегментов

// ===================== СОСТОЯНИЕ И РЕЖИМЫ =====================
int mode = 0; // 0 = VU-метр, 1 = 3D Куб, 2 = Анализатор спектра VFD
bool lastBtnState = HIGH;
unsigned long lastBtnTime = 0;

int32_t i2sBuffer[SAMPLES_COUNT];
float currentDb = -50.0f;

// ===================== БУФЕРЫ FFT И СПЕКТРА =====================
static float vReal[SAMPLES_COUNT];
static float vImag[SAMPLES_COUNT];
static float hannWin[SAMPLES_COUNT];
static float cosLut[SAMPLES_COUNT / 2];
static float sinLut[SAMPLES_COUNT / 2];

// Логарифмическое распределение 124 бинов FFT (62 Гц .. 7.75 кГц) по 24 полосам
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

// ===================== 3D КУБ И ЗВЁЗДЫ =====================
#define STAR_COUNT 55
#define STAR_DEPTH 250.0f
struct Star {
  float x, y, z;
};
Star stars[STAR_COUNT];

float cubeVerts[8][3] = {
  {-1, -1, -1}, { 1, -1, -1}, { 1,  1, -1}, {-1,  1, -1},
  {-1, -1,  1}, { 1, -1,  1}, { 1,  1,  1}, {-1,  1,  1}
};

const uint8_t cubeEdges[12][2] = {
  {0, 1}, {1, 2}, {2, 3}, {3, 0},
  {4, 5}, {5, 6}, {6, 7}, {7, 4},
  {0, 4}, {1, 5}, {2, 6}, {3, 7}
};

float angleX = 0, angleY = 0, angleZ = 0;
float hue = 0;

// ===================== ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ =====================
float mapFloat(float x, float in_min, float in_max, float out_min, float out_max) {
  if (x < in_min) x = in_min;
  if (x > in_max) x = in_max;
  return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

uint16_t hsvToRgb565(float h, float s, float v) {
  float c = v * s;
  float x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f));
  float m = v - c;
  float r = 0, g = 0, b = 0;

  if (h < 60)       { r = c; g = x; b = 0; }
  else if (h < 120) { r = x; g = c; b = 0; }
  else if (h < 180) { r = 0; g = c; b = x; }
  else if (h < 240) { r = 0; g = x; b = c; }
  else if (h < 300) { r = x; g = 0; b = c; }
  else              { r = c; g = 0; b = x; }

  uint8_t R = (uint8_t)((r + m) * 255.0f);
  uint8_t G = (uint8_t)((g + m) * 255.0f);
  uint8_t B = (uint8_t)((b + m) * 255.0f);
  return tft.color565(R, G, B);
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

  if (!computeSpectrum) {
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
} else {
    // Состояние программного ВЧ-фильтра (DC-blocker) сохраняется между кадрами
    static float hpPrevX = 0.0f;
    static float hpPrevY = 0.0f;

    for (int i = 0; i < SAMPLES_COUNT; i++) {
      float x = (i < count) ? (float)(((double)(i2sBuffer[i] >> 8) - mean) / 8388608.0) : 0.0f;
      // ВЧ-фильтр (~100 Гц): полностью убирает постоянное смещение и режет фон 50 Гц
      float y = x - hpPrevX + 0.96f * hpPrevY;
      hpPrevX = x;
      hpPrevY = y;

      vReal[i] = y * hannWin[i];
      vImag[i] = 0.0f;
    }

    computeFFT();

    // Индивидуальное ослабление первых 4 полос (дБ) против НЧ-гула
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
      float target = mapFloat(bandDb, SPEC_FLOOR_DB, 4.0f, 0.0f, (float)SPEC_SEGMENTS);

      if (target > bandLevel[b]) {
        bandLevel[b] = bandLevel[b] + 0.65f * (target - bandLevel[b]);
      } else {
        bandLevel[b] = bandLevel[b] + 0.22f * (target - bandLevel[b]);
      }

      if (bandLevel[b] >= peakLevel[b]) {
        peakLevel[b] = bandLevel[b];
        peakHold[b]  = 10;
      } else if (peakHold[b] > 0) {
        peakHold[b]--;
      } else {
        peakLevel[b] -= 0.45f;
        if (peakLevel[b] < 0.0f) peakLevel[b] = 0.0f;
      }
    }
  }
}

// ===================== ЭКРАН ЗАГРУЗКИ =====================
void drawBootScreen() {
  for (int p = 0; p <= 100; p += 5) {
    spr.fillSprite(COLOR_BG);
    spr.setTextDatum(lgfx::middle_center);
    spr.setFont(&fonts::Font2);
    spr.setTextColor(COLOR_LED_ORANGE, COLOR_BG);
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

// ===================== РЕЖИМ 0: РЕТРО VU-МЕТР =====================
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

// ===================== РЕЖИМ 1: 3D КУБ + ЗВЁЗДЫ =====================
void initStars() {
  for (int i = 0; i < STAR_COUNT; i++) {
    stars[i].x = random(-100, 100);
    stars[i].y = random(-80, 80);
    stars[i].z = random(10, (int)STAR_DEPTH);
  }
}

void drawCubeMode() {
  spr.fillSprite(COLOR_BG);

  float level = mapFloat(currentDb, NOISE_FLOOR_DB, 5.0f, 0.0f, 1.0f);
  float speed = 2.5f + level * 9.0f;

  int cx = SCREEN_W / 2;
  int cy = 54;
  for (int i = 0; i < STAR_COUNT; i++) {
    stars[i].z -= speed;
    if (stars[i].z <= 2.0f) {
      stars[i].x = random(-100, 100);
      stars[i].y = random(-80, 80);
      stars[i].z = STAR_DEPTH;
    }
    int sx = (int)(stars[i].x * 90.0f / stars[i].z) + cx;
    int sy = (int)(stars[i].y * 90.0f / stars[i].z) + cy;
    if (sx >= 0 && sx < SCREEN_W && sy >= 0 && sy < SCREEN_H) {
      uint8_t br = (uint8_t)mapFloat(stars[i].z, 2.0f, STAR_DEPTH, 255.0f, 40.0f);
      spr.drawPixel(sx, sy, tft.color565(br, br, br));
    }
  }

  angleX += 0.025f + level * 0.06f;
  angleY += 0.035f + level * 0.07f;
  angleZ += 0.015f;
  hue = fmodf(hue + 1.2f + level * 2.5f, 360.0f);
  uint16_t cubeColor = hsvToRgb565(hue, 1.0f, 1.0f);

  float cubeScale = 20.0f + level * 16.0f;
  float dist = 160.0f;
  int projX[8], projY[8];

  float sinX = sinf(angleX), cosX = cosf(angleX);
  float sinY = sinf(angleY), cosY = cosf(angleY);
  float sinZ = sinf(angleZ), cosZ = cosf(angleZ);

  for (int i = 0; i < 8; i++) {
    float x = cubeVerts[i][0] * cubeScale;
    float y = cubeVerts[i][1] * cubeScale;
    float z = cubeVerts[i][2] * cubeScale;

    float y1 = y * cosX - z * sinX;
    float z1 = y * sinX + z * cosX;

    float x2 = x * cosY + z1 * sinY;
    float z2 = -x * sinY + z1 * cosY;

    float x3 = x2 * cosZ - y1 * sinZ;
    float y3 = x2 * sinZ + y1 * cosZ;

    float factor = dist / (dist + z2);
    projX[i] = (int)(x3 * factor) + cx;
    projY[i] = (int)(y3 * factor) + cy;
  }

  for (int i = 0; i < 12; i++) {
    spr.drawLine(projX[cubeEdges[i][0]], projY[cubeEdges[i][0]],
                 projX[cubeEdges[i][1]], projY[cubeEdges[i][1]], cubeColor);
  }

  spr.setTextDatum(lgfx::top_center);
  spr.setFont(&fonts::Font0);
  spr.setTextColor(cubeColor, COLOR_BG);
  spr.drawString("FUCK STUDIO", 80, 102);
  spr.setTextColor(COLOR_WHITE, COLOR_BG);
  spr.drawString("audiocub", 80, 114);

  spr.pushSprite(0, 0);
}

// ===================== РЕЖИМ 2: ЛИНЕЙНЫЙ VFD-АНАЛИЗАТОР СПЕКТРА =====================
// ===================== РЕЖИМ 2: LED-АНАЛИЗАТОР СПЕКТРА =====================
void drawSpectrumMode() {
  spr.fillSprite(COLOR_BG);

  // 24 широких столбца (ширина 5 px, зазор 1 px) — без рамок и заголовка
  const int startX = 8;
  const int barW   = 5;
  const int pitchX = 6;
  const int segH   = 3;
  const int pitchY = 4;   // 3 px сегмент + 1 px просвет
  const int baseY  = 107; // Нижний сегмент на y = 107..109, верхний на y = 7..9

  for (int b = 0; b < SPEC_BANDS; b++) {
    int x = startX + b * pitchX;

    int activeSegs = (int)(bandLevel[b] + 0.5f);
    if (activeSegs > SPEC_SEGMENTS) activeSegs = SPEC_SEGMENTS;

    int peakSeg = (int)(peakLevel[b] + 0.5f);
    if (peakSeg > SPEC_SEGMENTS) peakSeg = SPEC_SEGMENTS;

    for (int s = 0; s < SPEC_SEGMENTS; s++) {
      int y = baseY - s * pitchY;
      uint16_t segColor;

      if (s < activeSegs || (SPEC_SHOW_PEAK && peakSeg > 0 && s == peakSeg - 1)) {
        if (s >= 23)      segColor = COLOR_LED_RED;    // 3 верхних сегмента — красные
        else if (s >= 19) segColor = COLOR_LED_ORANGE; // 4 сегмента ниже — оранжевые
        else              segColor = COLOR_LED_GREEN;  // 19 нижних — мятно-зелёные
      } else {
        segColor = COLOR_LED_OFF;                      // Фон неактивной LED-матрицы
      }

      spr.fillRect(x, y, barW, segH, segColor);
    }
  }

  // Нижняя частотная шкала в цвет матрицы: — 63 — 400 — 1K — 2K2 — 7K —
  const int labelY = 119;
  spr.setTextDatum(lgfx::middle_center);
  spr.setFont(&fonts::Font0);
  spr.setTextColor(COLOR_LED_GREEN, COLOR_BG);

  spr.drawFastHLine(8,   labelY, 5,  COLOR_LED_GREEN);
  spr.drawString("63",   21, labelY);
  spr.drawFastHLine(29,  labelY, 10, COLOR_LED_GREEN);
  spr.drawString("400",  50, labelY);
  spr.drawFastHLine(61,  labelY, 10, COLOR_LED_GREEN);
  spr.drawString("1K",   79, labelY);
  spr.drawFastHLine(87,  labelY, 10, COLOR_LED_GREEN);
  spr.drawString("2K2", 108, labelY);
  spr.drawFastHLine(119, labelY, 10, COLOR_LED_GREEN);
  spr.drawString("7K",  137, labelY);
  spr.drawFastHLine(146, labelY, 5,  COLOR_LED_GREEN);

  spr.pushSprite(0, 0);
}

// ===================== КНОПКА ПЕРЕКЛЮЧЕНИЯ РЕЖИМОВ =====================
void handleButton() {
  bool reading = digitalRead(BUTTON_PIN);
  if (reading == LOW && lastBtnState == HIGH && (millis() - lastBtnTime > 250)) {
    mode = (mode + 1) % 3;
    lastBtnTime = millis();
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

  initStars();
  initFFT();
  setupI2S();
  Serial.println("=== READY ===");
}

void loop() {
  handleButton();

  if (mode == 0) {
    readAudio(false);
    drawVuMeter();
  } else if (mode == 1) {
    readAudio(false);
    drawCubeMode();
  } else {
    readAudio(true);
    drawSpectrumMode();
  }
}