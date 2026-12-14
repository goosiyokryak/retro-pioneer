#pragma once
#include <Arduino.h>
#include <LovyanGFX.hpp>
#include <string.h>
#include <math.h>
#include "config.h"
#include "assets.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

// ===================== ДРАЙВЕР ДИСПЛЕЯ ST7735S (LovyanGFX) =====================
class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7735S _panel_instance;
  lgfx::Bus_SPI       _bus_instance;

public:
  LGFX(void) {
    {
      auto cfg = _bus_instance.config();
      cfg.spi_host    = SPI2_HOST;
      cfg.spi_mode    = 0;
      cfg.freq_write  = SPI_FREQ_WRITE;
      cfg.freq_read   = SPI_FREQ_READ;
      cfg.spi_3wire   = true;
      cfg.use_lock    = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk    = TFT_PIN_SCLK;
      cfg.pin_mosi    = TFT_PIN_MOSI;
      cfg.pin_miso    = -1;
      cfg.pin_dc      = TFT_PIN_DC;
      _bus_instance.config(cfg);
      _panel_instance.setBus(&_bus_instance);
    }
    {
      auto cfg = _panel_instance.config();
      cfg.pin_cs           = TFT_PIN_CS;
      cfg.pin_rst          = TFT_PIN_RST;
      cfg.pin_busy         = -1;
      cfg.panel_width      = SCREEN_H; // Физическая ширина 128
      cfg.panel_height     = SCREEN_W; // Физическая высота 160
      cfg.offset_x         = TFT_OFFSET_X;
      cfg.offset_y         = TFT_OFFSET_Y;
      cfg.offset_rotation  = 0;
      cfg.dummy_read_pixel = 8;
      cfg.dummy_read_bits  = 1;
      cfg.readable         = false;
      cfg.invert           = TFT_INVERT;
      cfg.rgb_order        = TFT_RGB_ORDER;
      cfg.dlen_16bit       = false;
      cfg.bus_shared       = false;
      _panel_instance.config(cfg);
    }
    setPanel(&_panel_instance);
  }
};

// ===================== ОБЩИЕ СПРАЙТЫ И ХЕЛПЕРЫ РЕНДЕРА =====================
static LGFX tft;
static LGFX_Sprite spr(&tft);   // Активный кадровый буфер (40 КБ)
static LGFX_Sprite bgSpr(&tft); // Общий кэш статичного фона для всех режимов (40 КБ)

static const size_t FRAME_BYTES = (size_t)SCREEN_W * SCREEN_H * sizeof(uint16_t);
static bool spriteSwapped = true;
static int  cachedBgId    = -1;

static inline float mapFloat(float x, float inMin, float inMax, float outMin, float outMax) {
  if (x <= inMin) return outMin;
  if (x >= inMax) return outMax;
  return (x - inMin) * (outMax - outMin) / (inMax - inMin) + outMin;
}

static inline uint16_t packBuf565(uint16_t c) {
  return spriteSwapped ? (uint16_t)((c >> 8) | (c << 8)) : c;
}

static inline uint16_t unpackBuf565(uint16_t c) {
  return spriteSwapped ? (uint16_t)((c >> 8) | (c << 8)) : c;
}

static inline uint16_t rgb888To565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (b >> 3));
}

static inline uint16_t rgb888ToBuf565(uint8_t r, uint8_t g, uint8_t b) {
  return packBuf565(rgb888To565(r, g, b));
}

static inline void putPixelFast(uint16_t* buf, int x, int y, uint16_t bufCol) {
  if ((unsigned)x < SCREEN_W && (unsigned)y < SCREEN_H) {
    buf[y * SCREEN_W + x] = bufCol;
  }
}

// Сложение яркости пикселя с буфером (для неонового свечения без затирания ярких лучей)
static inline void putPixelAdd(uint16_t* buf, int x, int y, uint8_t ar, uint8_t ag, uint8_t ab) {
  if ((unsigned)x >= SCREEN_W || (unsigned)y >= SCREEN_H) return;
  uint16_t c = unpackBuf565(buf[y * SCREEN_W + x]);
  uint32_t r = (((c >> 11) & 0x1F) << 3) + ar;
  uint32_t g = (((c >> 5)  & 0x3F) << 2) + ag;
  uint32_t b = (( c        & 0x1F) << 3) + ab;
  if (r > 255) r = 255;
  if (g > 255) g = 255;
  if (b > 255) b = 255;
  buf[y * SCREEN_W + x] = rgb888ToBuf565((uint8_t)r, (uint8_t)g, (uint8_t)b);
}

// Плавное затухание люминофора (keep256: 0..255, например 190 = оставить ~74% яркости)
static void fadeFrameBuffer(uint16_t* buf, uint8_t keep256) {
  const int total = SCREEN_W * SCREEN_H;
  for (int i = 0; i < total; i++) {
    uint16_t raw = buf[i];
    if (raw == 0) continue;
    uint16_t c = unpackBuf565(raw);
    uint32_t r = (((c >> 11) & 0x1F) * keep256) >> 8;
    uint32_t g = (((c >> 5)  & 0x3F) * keep256) >> 8;
    uint32_t b = (( c        & 0x1F) * keep256) >> 8;
    buf[i] = packBuf565((uint16_t)((r << 11) | (g << 5) | b));
  }
}

// Быстрая линия Брезенхэма напрямую в буфер спрайта
static void drawLineFast(uint16_t* buf, int x0, int y0, int x1, int y1, uint16_t bufCol) {
  int dx = abs(x1 - x0), sx = (x0 < x1) ? 1 : -1;
  int dy = -abs(y1 - y0), sy = (y0 < y1) ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    putPixelFast(buf, x0, y0, bufCol);
    if (x0 == x1 && y0 == y1) break;
    int e2 = err << 1;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

// Линия с аддитивным свечением (для векторскопа и осциллографа)
static void drawLineAdd(uint16_t* buf, int x0, int y0, int x1, int y1, uint8_t r, uint8_t g, uint8_t b) {
  int dx = abs(x1 - x0), sx = (x0 < x1) ? 1 : -1;
  int dy = -abs(y1 - y0), sy = (y0 < y1) ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    putPixelAdd(buf, x0, y0, r, g, b);
    if (x0 == x1 && y0 == y1) break;
    int e2 = err << 1;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

// HSV -> RGB888 (h: 0..255)
static void hsv256ToRgb(uint8_t h, uint8_t s, uint8_t v, uint8_t& outR, uint8_t& outG, uint8_t& outB) {
  uint8_t region = h / 43;
  uint8_t rem    = (h - (region * 43)) * 6;
  uint8_t p = (uint8_t)(((uint16_t)v * (255 - s)) >> 8);
  uint8_t q = (uint8_t)(((uint16_t)v * (255 - (((uint16_t)s * rem) >> 8))) >> 8);
  uint8_t t = (uint8_t)(((uint16_t)v * (255 - (((uint16_t)s * (255 - rem)) >> 8))) >> 8);
  switch (region) {
    case 0:  outR = v; outG = t; outB = p; break;
    case 1:  outR = q; outG = v; outB = p; break;
    case 2:  outR = p; outG = v; outB = t; break;
    case 3:  outR = p; outG = q; outB = v; break;
    case 4:  outR = t; outG = p; outB = v; break;
    default: outR = v; outG = p; outB = q; break;
  }
}

static void initDisplay() {
  tft.init();
  tft.setRotation(SCREEN_ROTATION);
  tft.fillScreen(COLOR_BG);

  spr.setColorDepth(16);
  spr.createSprite(SCREEN_W, SCREEN_H);
  spr.drawPixel(0, 0, 0x1234);
  spriteSwapped = (((uint16_t*)spr.getBuffer())[0] != 0x1234);
  memset(spr.getBuffer(), 0, FRAME_BYTES);

  bgSpr.setColorDepth(16);
  bgSpr.createSprite(SCREEN_W, SCREEN_H);
}

static void drawBootScreen() {
  for (int p = 0; p <= 100; p += 5) {
    spr.fillSprite(COLOR_BG);
    spr.setTextDatum(lgfx::middle_center);
    spr.setFont(&fonts::Font2);
    spr.setTextColor(COLOR_ORANGE, COLOR_BG);
    spr.drawString("dev by Goosiok", SCREEN_W / 2, 42);

    const int barW = 104, barH = 10;
    const int barX = (SCREEN_W - barW) / 2;
    const int barY = 66;
    spr.drawRect(barX, barY, barW, barH, COLOR_WHITE);
    spr.fillRect(barX + 2, barY + 2, (barW - 4) * p / 100, barH - 4, COLOR_RED);

    spr.setFont(&fonts::Font0);
    spr.setTextColor(COLOR_GRAY, COLOR_BG);
    spr.drawString("LOADING SYSTEM...", SCREEN_W / 2, 92);
    spr.pushSprite(0, 0);
    delay(25);
  }
}
