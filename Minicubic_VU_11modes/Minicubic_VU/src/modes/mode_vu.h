#pragma once
#include "../config.h"
#include "../display.h"
#include "../audio.h"

// =====================================================================
//   РЕЖИМ 1: РЕТРО VU-МЕТР PIONEER (modes/mode_vu.h)
// =====================================================================

static const int BG_ID_VU = 1;

static void renderStaticVuBg(LGFX_Sprite& dst) {
  dst.fillSprite(COLOR_BG);

  dst.setTextDatum(lgfx::top_center);
  dst.setFont(&fonts::Font0);
  dst.setTextColor(COLOR_LIGHT_PINK, COLOR_BG);
  dst.drawString("PIONEER", 80, 6);
  dst.setTextColor(COLOR_GRAY, COLOR_BG);
  dst.drawString("RETRO VU METER", 80, 16);

  const int scaleY = 62;
  const int ticksX[8] = {14, 34, 54, 74, 94, 114, 130, 146};
  const char* labels[8] = {"-50", "-40", "-30", "-20", "-10", "0", "5", "10"};

  dst.drawFastHLine(14, scaleY, 100, COLOR_WHITE);
  dst.drawRect(114, scaleY - 3, 33, 7, COLOR_RED);

  for (int x = 14; x <= 114; x += 5) {
    dst.drawFastVLine(x, scaleY - 2, 5, COLOR_WHITE);
  }
  for (int x = 114; x <= 146; x += 4) {
    dst.drawFastVLine(x, scaleY - 3, 7, COLOR_RED);
  }

  dst.setTextDatum(lgfx::bottom_center);
  for (int i = 0; i < 8; i++) {
    uint16_t col = (i >= 5) ? COLOR_RED : COLOR_WHITE;
    dst.drawFastVLine(ticksX[i], scaleY - 6, 12, col);
    dst.setTextColor(col, COLOR_BG);
    dst.drawString(labels[i], ticksX[i], scaleY - 9);
  }

  dst.setTextDatum(lgfx::top_center);
  dst.setTextColor(COLOR_RED, COLOR_BG);
  dst.drawString("OVER LOAD", 128, scaleY + 9);

  dst.setTextDatum(lgfx::bottom_center);
  dst.setFont(&fonts::Font0);
  dst.setTextColor(COLOR_LIGHT_GRAY, COLOR_BG);
  dst.drawString("PEAK POWER LEVEL", 80, 124);
}

static void modeVuInit() {}

static void modeVuEnter() {
  if (bgSpr.getBuffer() != nullptr && cachedBgId != BG_ID_VU) {
    renderStaticVuBg(bgSpr);
    cachedBgId = BG_ID_VU;
  }
}

static void modeVuDraw() {
  if (bgSpr.getBuffer() != nullptr) {
    if (cachedBgId != BG_ID_VU) modeVuEnter();
    memcpy(spr.getBuffer(), bgSpr.getBuffer(), FRAME_BYTES);
  } else {
    renderStaticVuBg(spr);
  }

  spr.setTextDatum(lgfx::top_center);
  spr.setFont(&fonts::Font0);

  bool isPlaying = (currentDb > NOISE_FLOOR_DB);
  spr.fillRect(10, 8, 16, 7, isPlaying ? COLOR_GREEN_BR : COLOR_GREEN_DARK);
  spr.setTextColor(isPlaying ? COLOR_GREEN_BR : COLOR_DARK_GRAY, COLOR_BG);
  spr.drawString("PLAY", 18, 18);

  bool isOver = (currentDb >= 0.0f);
  spr.fillRect(134, 8, 16, 7, isOver ? COLOR_RED : COLOR_RED_DARK);
  spr.setTextColor(isOver ? COLOR_RED : COLOR_DARK_GRAY, COLOR_BG);
  spr.drawString("PEAK", 142, 18);

  const float scaleY = 62.0f;
  const float pivotX = 80.0f;
  const float pivotY = 104.0f;
  float targetX = mapFloat(currentDb, -50.0f, 10.0f, 14.0f, 146.0f);
  int tipX = (int)(pivotX + (targetX - pivotX) * 1.14f);
  int tipY = (int)(pivotY + (scaleY  - pivotY) * 1.14f);

  spr.drawLine((int)pivotX, (int)pivotY, tipX, tipY, COLOR_RED);
  spr.drawLine((int)pivotX + 1, (int)pivotY, tipX + 1, tipY, COLOR_RED);

  spr.fillRect(62, 92, 36, 18, COLOR_BG);
  spr.setTextDatum(lgfx::middle_center);
  spr.setFont(&fonts::Font2);
  spr.setTextColor(COLOR_WHITE, COLOR_BG);
  spr.drawString("dB", 80, 101);
}
