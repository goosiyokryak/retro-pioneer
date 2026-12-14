#pragma once
#include "../config.h"
#include "../assets.h"
#include "../display.h"

// =====================================================================
//   РЕЖИМ 4 (И ЭКРАН СНА): ЗАСТАВКА DVD VIDEO (modes/mode_dvd.h)
// =====================================================================

static uint16_t      dvdShadeBuf[256];
static float         dvdX           = 20.0f;
static float         dvdY           = 18.0f;
static float         dvdVx          = DVD_SPEED_PX_SEC;
static float         dvdVy          = DVD_SPEED_PX_SEC;
static uint8_t       dvdColorIdx    = 0;
static unsigned long lastDvdFrameMs = 0;

static void updateDvdShadeLut() {
  const uint8_t cr = dvdColors[dvdColorIdx][0];
  const uint8_t cg = dvdColors[dvdColorIdx][1];
  const uint8_t cb = dvdColors[dvdColorIdx][2];

  dvdShadeBuf[0] = 0;
  for (int a = 1; a < 256; a++) {
    uint8_t r = (uint8_t)(((uint16_t)cr * a) >> 8);
    uint8_t g = (uint8_t)(((uint16_t)cg * a) >> 8);
    uint8_t b = (uint8_t)(((uint16_t)cb * a) >> 8);
    dvdShadeBuf[a] = rgb888ToBuf565(r, g, b);
  }
}

static void nextDvdColor() {
  uint8_t next = (dvdColorIdx + 1 + (uint8_t)random(0, DVD_COLORS_COUNT - 1)) % DVD_COLORS_COUNT;
  if (next == dvdColorIdx) next = (dvdColorIdx + 1) % DVD_COLORS_COUNT;
  dvdColorIdx = next;
  updateDvdShadeLut();
}

static void modeDvdInit() {
  updateDvdShadeLut();
  lastDvdFrameMs = millis();
}

static void modeDvdEnter() {
  lastDvdFrameMs = millis();
}

static void modeDvdDraw() {
  unsigned long now = millis();
  float dt = (lastDvdFrameMs == 0) ? 0.016f : (float)(now - lastDvdFrameMs) * 0.001f;
  if (dt > 0.1f) dt = 0.016f;
  lastDvdFrameMs = now;

  dvdX += dvdVx * dt;
  dvdY += dvdVy * dt;

  const float maxX = (float)(SCREEN_W - DVD_LOGO_W);
  const float maxY = (float)(SCREEN_H - DVD_LOGO_H);
  bool bounced = false;

  if (dvdX <= 0.0f) {
    dvdX = 0.0f;
    dvdVx = fabsf(dvdVx);
    bounced = true;
  } else if (dvdX >= maxX) {
    dvdX = maxX;
    dvdVx = -fabsf(dvdVx);
    bounced = true;
  }

  if (dvdY <= 0.0f) {
    dvdY = 0.0f;
    dvdVy = fabsf(dvdVy);
    bounced = true;
  } else if (dvdY >= maxY) {
    dvdY = maxY;
    dvdVy = -fabsf(dvdVy);
    bounced = true;
  }

  if (bounced) nextDvdColor();

  uint16_t* buf = (uint16_t*)spr.getBuffer();
  memset(buf, 0, FRAME_BYTES);

  int ox = (int)(dvdX + 0.5f);
  int oy = (int)(dvdY + 0.5f);
  if (ox < 0) ox = 0;
  if (oy < 0) oy = 0;
  if (ox > SCREEN_W - DVD_LOGO_W) ox = SCREEN_W - DVD_LOGO_W;
  if (oy > SCREEN_H - DVD_LOGO_H) oy = SCREEN_H - DVD_LOGO_H;

  for (int y = 0; y < DVD_LOGO_H; y++) {
    int rowOffset = y * DVD_LOGO_W;
    uint16_t* dstRow = buf + (oy + y) * SCREEN_W + ox;

    for (int x = 0; x < DVD_LOGO_W; x++) {
      uint8_t a = pgm_read_byte(&dvdLogoMask[rowOffset + x]);
      if (a) dstRow[x] = dvdShadeBuf[a];
    }
  }
}
