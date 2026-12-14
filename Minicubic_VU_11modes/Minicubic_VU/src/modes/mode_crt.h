#pragma once
#include "../config.h"
#include "../display.h"
#include "../audio.h"

// =====================================================================
//   РЕЖИМ 6: ЛЮМИНОФОРНЫЙ CRT-ОСЦИЛЛОГРАФ (modes/mode_crt.h)
// =====================================================================

static float crtGlow = 0.0f;

static void modeCrtInit() {}

static void modeCrtEnter() {
  memset(spr.getBuffer(), 0, FRAME_BYTES);
}

static void modeCrtDraw() {
  uint16_t* buf = (uint16_t*)spr.getBuffer();

  // 1. Эффект послесвечения ЭЛТ-люминофора (предыдущие кадры плавно гаснут)
  fadeFrameBuffer(buf, CRT_DECAY);

  // 2. Тонкая изумрудная сетка осциллографа (только поверх чёрного/тёмного фона)
  const uint16_t gridCol   = rgb888ToBuf565(0, 26, 22);
  const uint16_t centerCol = rgb888ToBuf565(0, 48, 38);

  for (int x = 20; x < SCREEN_W; x += 20) {
    uint16_t col = (x == 80) ? centerCol : gridCol;
    for (int y = 0; y < SCREEN_H; y += 2) {
      if (buf[y * SCREEN_W + x] == 0) buf[y * SCREEN_W + x] = col;
    }
  }
  for (int y = 16; y < SCREEN_H; y += 16) {
    uint16_t col = (y == 64) ? centerCol : gridCol;
    uint16_t* row = buf + y * SCREEN_W;
    for (int x = 0; x < SCREEN_W; x += 2) {
      if (row[x] == 0) row[x] = col;
    }
  }
  // Деления на центральной оси
  for (int x = 4; x < SCREEN_W; x += 4) {
    if (buf[63 * SCREEN_W + x] == 0) buf[63 * SCREEN_W + x] = centerCol;
    if (buf[65 * SCREEN_W + x] == 0) buf[65 * SCREEN_W + x] = centerCol;
  }

  // 3. Поиск синхроимпульса (восходящий переход через 0) для устойчивой картинки
  int trig = 0;
  for (int i = 1; i < SAMPLES_COUNT - SCREEN_W; i++) {
    if (waveSamples[i - 1] <= 0 && waveSamples[i] > 0) {
      trig = i;
      break;
    }
  }

  // Яркость и толщина луча реагируют на громкость
  float targetGlow = mapFloat(currentDb, NOISE_FLOOR_DB, 2.0f, 0.0f, 1.0f);
  crtGlow += ((targetGlow > crtGlow) ? 0.55f : 0.18f) * (targetGlow - crtGlow);

  // Мягкий ореол и яркое бело-бирюзовое ядро луча
  uint8_t haloR = (uint8_t)(10 + crtGlow * 30);
  uint8_t haloG = (uint8_t)(75 + crtGlow * 120);
  uint8_t haloB = (uint8_t)(60 + crtGlow * 110);
  uint16_t coreCol = rgb888ToBuf565(
    (uint8_t)(60  + crtGlow * 185),
    (uint8_t)(180 + crtGlow * 75),
    (uint8_t)(155 + crtGlow * 95)
  );

  const float scaleY = (54.0f / 32768.0f) * CRT_GAIN;
  int prevY = 64 - (int)(waveSamples[trig] * scaleY);
  if (prevY < 4) prevY = 4;
  if (prevY > SCREEN_H - 5) prevY = SCREEN_H - 5;

  for (int x = 1; x < SCREEN_W; x++) {
    int y = 64 - (int)(waveSamples[trig + x] * scaleY);
    if (y < 4) y = 4;
    if (y > SCREEN_H - 5) y = SCREEN_H - 5;

    // Свечение сверху и снизу от луча
    drawLineAdd(buf, x - 1, prevY - 1, x, y - 1, haloR, haloG, haloB);
    drawLineAdd(buf, x - 1, prevY + 1, x, y + 1, haloR, haloG, haloB);
    // Яркая центральная линия
    drawLineFast(buf, x - 1, prevY, x, y, coreCol);
    prevY = y;
  }
}
