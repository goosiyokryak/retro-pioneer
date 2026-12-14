#pragma once
#include "../config.h"
#include "../display.h"
#include "../audio.h"
#include "../pioneer_logo.h"

// =====================================================================
//   РЕЖИМ 3: НЕОНОВЫЙ ЛОГОТИП PIONEER В ТАКТ МУЗЫКЕ (modes/mode_pioneer.h)
// =====================================================================

static float pioneerGlow = 0.0f;

static void modePioneerInit() {}
static void modePioneerEnter() {}

static void modePioneerDraw() {
  float targetGlow = mapFloat(currentDb, NOISE_FLOOR_DB, 2.0f, 0.0f, 1.0f);
  float alpha = (targetGlow > pioneerGlow) ? 0.60f : 0.18f;
  pioneerGlow += alpha * (targetGlow - pioneerGlow);

  uint16_t scale256 = (uint16_t)(PIONEER_MIN_BRIGHT + pioneerGlow * (PIONEER_MAX_BRIGHT - PIONEER_MIN_BRIGHT));

  uint16_t* buf = (uint16_t*)spr.getBuffer();
  memset(buf, 0, FRAME_BYTES);

  const int startX = (SCREEN_W - PIONEER_LOGO_W) / 2;
  const int startY = (SCREEN_H - PIONEER_LOGO_H) / 2;

  for (int y = 0; y < PIONEER_LOGO_H; y++) {
    int rowOffset = y * PIONEER_LOGO_W;
    uint16_t* dstRow = buf + (startY + y) * SCREEN_W + startX;

    for (int x = 0; x < PIONEER_LOGO_W; x++) {
      uint16_t c = pgm_read_word(&pioneerLogo[rowOffset + x]);
      if (c == 0) continue;

      uint32_t r = ((uint32_t)((c >> 11) & 0x1F) * scale256) >> 8;
      uint32_t g = ((uint32_t)((c >> 5)  & 0x3F) * scale256) >> 8;
      uint32_t b = ((uint32_t)( c        & 0x1F) * scale256) >> 8;
      if (r > 31) r = 31;
      if (g > 63) g = 63;
      if (b > 31) b = 31;

      dstRow[x] = packBuf565((uint16_t)((r << 11) | (g << 5) | b));
    }
  }
}
