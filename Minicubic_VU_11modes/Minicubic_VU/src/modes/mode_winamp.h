#pragma once
#include "../config.h"
#include "../assets.h"
#include "../display.h"
#include "../audio.h"

// =====================================================================
//   РЕЖИМ 2: КЛАССИЧЕСКИЙ WINAMP-АНАЛИЗАТОР СПЕКТРА (modes/mode_winamp.h)
// =====================================================================

static const int BG_ID_WINAMP = 2;
static uint16_t winampGradBuf[SPEC_HEIGHT_PX];
static uint16_t winampPeakBuf = 0;

static void renderStaticWinampBg(LGFX_Sprite& dst) {
  dst.fillSprite(COLOR_BG);

  if (COLOR_WINAMP_DOT != 0) {
    for (int y = 7; y <= 107; y += 4) {
      for (int x = 29; x <= 155; x += 4) {
        dst.drawPixel(x, y, COLOR_WINAMP_DOT);
      }
    }
  }

  for (int y = 7; y <= 111; y += 4) {
    dst.fillRect(24, y, 2, 2, COLOR_WINAMP_BLUE);
  }
  for (int x = 24; x <= 154; x += 4) {
    dst.fillRect(x, 111, 2, 2, COLOR_WINAMP_BLUE);
  }

  dst.setFont(&fonts::Font0);
  dst.setTextDatum(lgfx::middle_right);

  dst.setTextColor(COLOR_WINAMP_DB10, COLOR_BG);
  dst.drawString("+10", 22, 8);
  dst.setTextColor(COLOR_WINAMP_DB0, COLOR_BG);
  dst.drawString("0",   22, 33);
  dst.setTextColor(COLOR_WINAMP_DB, COLOR_BG);
  dst.drawString("-10", 22, 58);
  dst.drawString("-20", 22, 83);
  dst.drawString("-30", 22, 107);

  const int labelY = 120;
  dst.setTextDatum(lgfx::middle_center);
  dst.setTextColor(COLOR_WINAMP_BLUE, COLOR_BG);
  dst.drawString("dB",  12, labelY);

  dst.setTextColor(COLOR_WINAMP_FREQ, COLOR_BG);
  dst.drawString("63",   36, labelY);
  dst.drawString("400",  62, labelY);
  dst.drawString("1K",   90, labelY);
  dst.drawString("2K2", 118, labelY);
  dst.drawString("7K",  146, labelY);
}

static void modeWinampInit() {
  for (int i = 0; i < SPEC_HEIGHT_PX; i++) {
    winampGradBuf[i] = packBuf565(pgm_read_word(&winampGrad[i]));
  }
  winampPeakBuf = packBuf565(COLOR_WINAMP_PEAK);
}

static void modeWinampEnter() {
  if (bgSpr.getBuffer() != nullptr && cachedBgId != BG_ID_WINAMP) {
    renderStaticWinampBg(bgSpr);
    cachedBgId = BG_ID_WINAMP;
  }
}

static void modeWinampDraw() {
  if (bgSpr.getBuffer() != nullptr) {
    if (cachedBgId != BG_ID_WINAMP) modeWinampEnter();
    memcpy(spr.getBuffer(), bgSpr.getBuffer(), FRAME_BYTES);
  } else {
    renderStaticWinampBg(spr);
  }

  uint16_t* buf = (uint16_t*)spr.getBuffer();
  const int startX = 30;
  const int pitchX = 5;
  const int botY   = 107;

  for (int b = 0; b < SPEC_BANDS; b++) {
    int x = startX + b * pitchX;

    int bh = (int)(bandPx[b] + 0.5f);
    if (bh > SPEC_HEIGHT_PX) bh = SPEC_HEIGHT_PX;

    for (int dy = 0; dy < bh; dy++) {
      uint16_t col = winampGradBuf[dy];
      uint16_t* row = buf + (botY - dy) * SCREEN_W + x;
      row[0] = col;
      row[1] = col;
      row[2] = col;
      row[3] = col;
    }

    if (SPEC_SHOW_PEAK) {
      int ph = (int)(peakPx[b] + 0.5f);
      if (ph > SPEC_HEIGHT_PX) ph = SPEC_HEIGHT_PX;
      if (ph > 0) {
        int py = botY - ph;
        if (py < 7) py = 7;
        uint16_t* rTop = buf + (py - 1) * SCREEN_W + x;
        uint16_t* rBot = buf + py * SCREEN_W + x;
        rTop[0] = rTop[1] = rTop[2] = rTop[3] = winampPeakBuf;
        rBot[0] = rBot[1] = rBot[2] = rBot[3] = winampPeakBuf;
      }
    }
  }
}
