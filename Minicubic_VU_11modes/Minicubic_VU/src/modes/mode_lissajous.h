#pragma once
#include "../config.h"
#include "../assets.h"
#include "../display.h"
#include "../audio.h"

// =====================================================================
//   РЕЖИМ 9: ВЕКТОРНЫЕ ФИГУРЫ ЛИССАЖУ (modes/mode_lissajous.h)
// =====================================================================

static float         lissGlow        = 0.0f;
static float         lissPhase       = 0.0f;
static float         lissHue         = 135.0f; // Старт в бирюзово-зелёной зоне
static uint8_t       lissPreset      = 0;
static unsigned long lastLissFrameMs = 0;
static unsigned long lastLissMorphMs = 0;

// Гармонические соотношения частот (a : b) для классических фигур векторскопа
static const uint8_t lissFreqA[5] = { 3, 2, 3, 4, 5 };
static const uint8_t lissFreqB[5] = { 2, 3, 4, 3, 4 };

static void modeLissajousInit() {
  lastLissFrameMs = millis();
  lastLissMorphMs = lastLissFrameMs;
}

static void modeLissajousEnter() {
  memset(spr.getBuffer(), 0, FRAME_BYTES);
  lastLissFrameMs = millis();
}

static void modeLissajousDraw() {
  unsigned long now = millis();
  float dt = (lastLissFrameMs == 0) ? 0.016f : (float)(now - lastLissFrameMs) * 0.001f;
  if (dt > 0.1f) dt = 0.016f;
  lastLissFrameMs = now;

  // Плавная смена фигуры раз в 12 секунд
  if (now - lastLissMorphMs >= 12000UL) {
    lastLissMorphMs = now;
    lissPreset = (lissPreset + 1) % 5;
  }

  float targetGlow = mapFloat(currentDb, NOISE_FLOOR_DB, 2.0f, 0.0f, 1.0f);
  lissGlow += ((targetGlow > lissGlow) ? 0.50f : 0.14f) * (targetGlow - lissGlow);

  lissPhase += (26.0f + lissGlow * 68.0f) * dt;
  if (lissPhase >= 256.0f) lissPhase -= 256.0f;

  // Плавное перетекание оттенка между изумрудным, бирюзовым и неоново-синим (hue 95..185)
  lissHue += (14.0f + lissGlow * 28.0f) * dt;
  if (lissHue >= 256.0f) lissHue -= 256.0f;

  uint16_t* buf = (uint16_t*)spr.getBuffer();
  fadeFrameBuffer(buf, LISS_DECAY);

  uint8_t r, g, b;
  uint8_t hueByte = (uint8_t)(105 + ((int8_t)pgm_read_byte(&sinLut256[(uint8_t)lissHue]) * 45) / 127);
  uint8_t val = (uint8_t)(115 + lissGlow * 140);
  hsv256ToRgb(hueByte, 235, val, r, g, b);

  // Мягкий ореол + яркое ядро
  uint8_t ar = r >> 2;
  uint8_t ag = g >> 2;
  uint8_t ab = b >> 2;
  int cr = (int)r + 45; if (cr > 255) cr = 255;
  int cg = (int)g + 45; if (cg > 255) cg = 255;
  int cb = (int)b + 45; if (cb > 255) cb = 255;
  uint16_t coreCol = rgb888ToBuf565((uint8_t)cr, (uint8_t)cg, (uint8_t)cb);

  const int cx = SCREEN_W / 2;
  const int cy = SCREEN_H / 2;
  const int rx = (int)(36.0f + lissGlow * 32.0f);
  const int ry = (int)(28.0f + lissGlow * 26.0f);
  const uint8_t fa = lissFreqA[lissPreset];
  const uint8_t fb = lissFreqB[lissPreset];
  const uint8_t delta = (uint8_t)lissPhase;

  // Отрисовка замкнутой кривой Лиссажу за 128 шагов через sinLut256 (0 вызовов sinf)
  const int STEPS = 128;
  int prevX = cx + (((int8_t)pgm_read_byte(&sinLut256[delta]) * rx) >> 7);
  int prevY = cy + (((int8_t)pgm_read_byte(&sinLut256[0])     * ry) >> 7);

  for (int i = 1; i <= STEPS; i++) {
    uint8_t t = (uint8_t)(i << 1);
    int x = cx + (((int8_t)pgm_read_byte(&sinLut256[(uint8_t)(t * fa + delta)]) * rx) >> 7);
    int y = cy + (((int8_t)pgm_read_byte(&sinLut256[(uint8_t)(t * fb)])         * ry) >> 7);

    drawLineAdd(buf, prevX, prevY + 1, x, y + 1, ar, ag, ab);
    drawLineFast(buf, prevX, prevY, x, y, coreCol);
    prevX = x;
    prevY = y;
  }
}
