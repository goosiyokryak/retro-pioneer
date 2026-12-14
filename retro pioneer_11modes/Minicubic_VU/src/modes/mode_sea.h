#pragma once
#include "../config.h"
#include "../assets.h"
#include "../display.h"
#include "../audio.h"

// =====================================================================
//   РЕЖИМ 5: БИРЮЗОВОЕ 3D-МОРЕ ВОЛН В ТАКТ МУЗЫКЕ (modes/mode_sea.h)
// =====================================================================

struct SeaRowCache {
  int16_t  baseY;
  float    invZ;
  uint16_t depthFadeQ8;
  int32_t  stepXQ8;
  int32_t  startSxQ8;
  int16_t  wz;
};

static SeaRowCache   seaRows[SEA_ROWS];
static uint16_t      seaPaletteBuf[64];
static float         seaGlow        = 0.0f;
static float         seaPhase1      = 0.0f;
static float         seaPhase2      = 0.0f;
static float         seaPhase3      = 0.0f;
static unsigned long lastSeaFrameMs = 0;

static void modeSeaInit() {
  for (int i = 0; i < 64; i++) {
    seaPaletteBuf[i] = packBuf565(pgm_read_word(&seaPalette[i]));
  }
  for (int r = 0; r < SEA_ROWS; r++) {
    float t    = (float)r / (float)(SEA_ROWS - 1);
    float z    = 2.85f - t * 1.80f;
    float invZ = 1.0f / z;

    seaRows[r].invZ        = invZ;
    seaRows[r].baseY       = (int16_t)(20.0f + 106.0f * invZ);
    seaRows[r].depthFadeQ8 = (uint16_t)((0.35f + 0.65f * (0.25f + 0.75f * t)) * 256.0f);
    seaRows[r].stepXQ8     = (int32_t)((2.0f * 1.65f * 92.0f * invZ * 256.0f) / (float)(SEA_COLS - 1));
    seaRows[r].startSxQ8   = (80 << 8) - ((seaRows[r].stepXQ8 * (SEA_COLS - 1)) >> 1);
    seaRows[r].wz          = (int16_t)(r * 9);
  }
  lastSeaFrameMs = millis();
}

static void modeSeaEnter() {
  lastSeaFrameMs = millis();
}

static void modeSeaDraw() {
  unsigned long now = millis();
  float dt = (lastSeaFrameMs == 0) ? 0.016f : (float)(now - lastSeaFrameMs) * 0.001f;
  if (dt > 0.1f) dt = 0.016f;
  lastSeaFrameMs = now;

  float targetGlow = mapFloat(currentDb, NOISE_FLOOR_DB, 2.0f, 0.0f, 1.0f);
  float alpha = (targetGlow > seaGlow) ? 0.50f : 0.14f;
  seaGlow += alpha * (targetGlow - seaGlow);

  float flow = SEA_SPEED_BASE * (1.0f + seaGlow * 0.85f) * dt;
  seaPhase1 += 34.0f * flow;
  seaPhase2 += 23.0f * flow;
  seaPhase3 += 46.0f * flow;
  if (seaPhase1 >= 256.0f) seaPhase1 -= 256.0f;
  if (seaPhase2 >= 256.0f) seaPhase2 -= 256.0f;
  if (seaPhase3 >= 256.0f) seaPhase3 -= 256.0f;

  uint8_t p1  = (uint8_t)seaPhase1;
  uint8_t p2  = (uint8_t)seaPhase2;
  uint8_t p2x = (uint8_t)(p2 << 1);
  uint8_t p3  = (uint8_t)seaPhase3;

  float ampK        = (22.0f * (0.65f + seaGlow * 0.75f) * 4096.0f) / 1270.0f;
  uint16_t brightQ8 = (uint16_t)((SEA_MIN_BRIGHT + seaGlow * (SEA_MAX_BRIGHT - SEA_MIN_BRIGHT)) * 256.0f);

  uint16_t* buf = (uint16_t*)spr.getBuffer();
  memset(buf, 0, FRAME_BYTES);

  for (int r = 0; r < SEA_ROWS; r++) {
    const SeaRowCache& row = seaRows[r];
    int32_t rowAmp      = (int32_t)(ampK * row.invZ);
    int32_t rowBrightQ8 = ((int32_t)row.depthFadeQ8 * (int32_t)brightQ8) >> 8;
    int32_t sxQ8        = row.startSxQ8;
    int32_t stepXQ8     = row.stepXQ8;
    int     baseY       = row.baseY;
    int     wz          = row.wz;
    int     wz2         = wz << 1;
    int     wzHalf      = wz >> 1;

    for (int c = 0; c < SEA_COLS; c++) {
      int sx = sxQ8 >> 8;
      sxQ8 += stepXQ8;
      if ((unsigned)sx >= SCREEN_W) continue;

      int wx = (c - (SEA_COLS >> 1)) * 7;

      int w1 = (int8_t)pgm_read_byte(&sinLut256[(uint8_t)(wx + wz - p1)]);
      int w2 = (int8_t)pgm_read_byte(&sinLut256[(uint8_t)((wx >> 1) - wz2 + p2)]);
      int w3 = (int8_t)pgm_read_byte(&sinLut256[(uint8_t)((wx << 1) + wzHalf - p3)]);

      int hRaw = w1 * 5 + w2 * 3 + w3 * 2;
      int sy   = baseY - ((hRaw * rowAmp) >> 12);
      if ((unsigned)sy >= SCREEN_H) continue;

      int crest = ((hRaw + 1270) * 205) >> 11;
      if (crest < 0)   crest = 0;
      if (crest > 255) crest = 255;
      int crest2 = (crest * crest) >> 8;

      int shim   = (int8_t)pgm_read_byte(&sinLut256[(uint8_t)((wx >> 1) + wz + p2x)]);
      int shimQ8 = 256 + ((shim * 68) >> 7);

      int palIdx = (((crest2 * shimQ8) >> 8) * rowBrightQ8) >> 10;
      if (palIdx < 3) continue;
      if (palIdx > 63) palIdx = 63;

      int idx = sy * SCREEN_W + sx;
      buf[idx] = seaPaletteBuf[palIdx];

      if (r >= 20 && palIdx >= 44 && sx + 1 < SCREEN_W) {
        buf[idx + 1] = seaPaletteBuf[palIdx - 12];
      }
    }
  }
}
