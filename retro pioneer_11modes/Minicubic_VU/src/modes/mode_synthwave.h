#pragma once
#include "../config.h"
#include "../display.h"
#include "../audio.h"

// =====================================================================
//   РЕЖИМ 7: SYNTHWAVE-ГОРИЗОНТ (modes/mode_synthwave.h)
// =====================================================================

static const int BG_ID_SYNTH = 7;
static const int SYNTH_HORIZON_Y = 66;

static float         synthGlow        = 0.0f;
static float         synthScroll      = 0.0f;
static unsigned long lastSynthFrameMs = 0;

static void renderStaticSynthBg(LGFX_Sprite& dst) {
  dst.fillSprite(COLOR_BG);
  uint16_t* buf = (uint16_t*)dst.getBuffer();

  // 1. Ночное ретро-небо (тёмно-фиолетовый градиент к горизонту)
  for (int y = 0; y < SYNTH_HORIZON_Y; y++) {
    uint8_t r = (uint8_t)(10 + (y * 55) / SYNTH_HORIZON_Y);
    uint8_t g = (uint8_t)(4  + (y * 12) / SYNTH_HORIZON_Y);
    uint8_t b = (uint8_t)(28 + (y * 78) / SYNTH_HORIZON_Y);
    uint16_t col = rgb888ToBuf565(r, g, b);
    uint16_t* row = buf + y * SCREEN_W;
    for (int x = 0; x < SCREEN_W; x++) row[x] = col;
  }

  // Тёмная нижняя плоскость под сетку
  for (int y = SYNTH_HORIZON_Y; y < SCREEN_H; y++) {
    uint8_t b = (uint8_t)(30 - ((y - SYNTH_HORIZON_Y) * 24) / (SCREEN_H - SYNTH_HORIZON_Y));
    uint16_t col = rgb888ToBuf565(8, 2, b);
    uint16_t* row = buf + y * SCREEN_W;
    for (int x = 0; x < SCREEN_W; x++) row[x] = col;
  }

  // Звёзды в верхней части неба
  static const uint8_t starXY[18][2] = {
    {12,8},{28,18},{45,6},{115,10},{142,16},{150,7},{19,32},{135,29},
    {36,24},{124,22},{8,22},{152,26},{55,14},{105,15},{67,8},{95,9},{24,41},{140,39}
  };
  uint16_t starCol = rgb888ToBuf565(220, 210, 255);
  for (int i = 0; i < 18; i++) {
    putPixelFast(buf, starXY[i][0], starXY[i][1], starCol);
  }

  // 2. Классическое полосатое ретро-солнце (жёлтый верх -> оранжевый -> маджента низ)
  const int sunCx = 80;
  const int sunCy = 48;
  const int sunR  = 23;
  for (int dy = -sunR; dy <= sunR; dy++) {
    int y = sunCy + dy;
    if (y < 0 || y >= SYNTH_HORIZON_Y) continue;

    // Горизонтальные вырезы в нижней половине солнца (фирменный стиль outrun)
    if (dy > 2) {
      int stripe = (dy - 2) % 5;
      int gapW = (dy > 12) ? 2 : 1;
      if (stripe < gapW) continue;
    }

    int halfW = (int)sqrtf((float)(sunR * sunR - dy * dy));
    float t = (float)(dy + sunR) / (float)(sunR * 2);
    uint8_t r = 255;
    uint8_t g = (uint8_t)(235.0f * (1.0f - t) + 25.0f * t);
    uint8_t b = (uint8_t)(40.0f  * (1.0f - t) + 145.0f * t);
    uint16_t col = rgb888ToBuf565(r, g, b);

    uint16_t* row = buf + y * SCREEN_W;
    for (int x = sunCx - halfW; x <= sunCx + halfW; x++) {
      if ((unsigned)x < SCREEN_W) row[x] = col;
    }
  }

  // 3. Силуэт ретро-гор по бокам от солнца с неоновым циановым контуром
  static const int16_t mtnX[11] = {0, 14, 28, 44, 58, 80, 102, 118, 134, 148, 159};
  static const int16_t mtnY[11] = {60, 48, 56, 44, 62, 65, 62, 46, 55, 49, 61};
  const uint16_t mtnFill = rgb888ToBuf565(18, 8, 42);
  const uint16_t mtnEdge = rgb888ToBuf565(0, 220, 255);

  for (int seg = 0; seg < 10; seg++) {
    int x0 = mtnX[seg], y0 = mtnY[seg];
    int x1 = mtnX[seg + 1], y1 = mtnY[seg + 1];
    int dx = x1 - x0;
    for (int x = x0; x <= x1; x++) {
      int yTop = y0 + ((y1 - y0) * (x - x0)) / (dx ? dx : 1);
      for (int y = yTop; y < SYNTH_HORIZON_Y; y++) {
        putPixelFast(buf, x, y, mtnFill);
      }
      putPixelFast(buf, x, yTop, mtnEdge);
    }
  }
}

static void modeSynthwaveInit() {
  lastSynthFrameMs = millis();
}

static void modeSynthwaveEnter() {
  lastSynthFrameMs = millis();
  if (bgSpr.getBuffer() != nullptr && cachedBgId != BG_ID_SYNTH) {
    renderStaticSynthBg(bgSpr);
    cachedBgId = BG_ID_SYNTH;
  }
}

static void modeSynthwaveDraw() {
  unsigned long now = millis();
  float dt = (lastSynthFrameMs == 0) ? 0.016f : (float)(now - lastSynthFrameMs) * 0.001f;
  if (dt > 0.1f) dt = 0.016f;
  lastSynthFrameMs = now;

  float targetGlow = mapFloat(currentDb, NOISE_FLOOR_DB, 2.0f, 0.0f, 1.0f);
  synthGlow += ((targetGlow > synthGlow) ? 0.55f : 0.15f) * (targetGlow - synthGlow);

  synthScroll += SYNTH_GRID_SPEED * (0.65f + synthGlow * 1.45f) * dt;
  if (synthScroll >= 1.0f) synthScroll -= 1.0f;

  if (bgSpr.getBuffer() != nullptr) {
    if (cachedBgId != BG_ID_SYNTH) modeSynthwaveEnter();
    memcpy(spr.getBuffer(), bgSpr.getBuffer(), FRAME_BYTES);
  } else {
    renderStaticSynthBg(spr);
  }

  uint16_t* buf = (uint16_t*)spr.getBuffer();

  // 1. Пульсирующее свечение горизонта и ореол солнца в такт басам
  uint8_t glowR = (uint8_t)(40 + synthGlow * 165);
  uint8_t glowG = (uint8_t)(8  + synthGlow * 45);
  uint8_t glowB = (uint8_t)(60 + synthGlow * 130);
  for (int dy = -3; dy <= 2; dy++) {
    int y = SYNTH_HORIZON_Y + dy;
    if ((unsigned)y >= SCREEN_H) continue;
    uint8_t fade = (dy == 0) ? 255 : ((abs(dy) == 1) ? 140 : 65);
    uint8_t r = (uint8_t)(((uint16_t)glowR * fade) >> 8);
    uint8_t g = (uint8_t)(((uint16_t)glowG * fade) >> 8);
    uint8_t b = (uint8_t)(((uint16_t)glowB * fade) >> 8);
    for (int x = 0; x < SCREEN_W; x++) {
      putPixelAdd(buf, x, y, r, g, b);
    }
  }

  // 2. Перспективные вертикальные линии сетки (расходятся от точки схода)
  uint16_t vLineCol = rgb888ToBuf565(
    (uint8_t)(165 + synthGlow * 90),
    (uint8_t)(30  + synthGlow * 55),
    (uint8_t)(210 + synthGlow * 45)
  );
  for (int i = -6; i <= 6; i++) {
    int xTop = 80 + i * 11;
    int xBot = 80 + i * 38;
    drawLineFast(buf, xTop, SYNTH_HORIZON_Y, xBot, SCREEN_H - 1, vLineCol);
  }

  // 3. Бегущие горизонтальные линии перспективы (квадратичный шаг глубины)
  const int gridH = SCREEN_H - SYNTH_HORIZON_Y;
  for (int i = 0; i < 9; i++) {
    float zNorm = ((float)i + synthScroll) / 9.0f; // 0..1 от горизонта к низу
    int y = SYNTH_HORIZON_Y + (int)(zNorm * zNorm * (float)(gridH - 1));
    if (y >= SCREEN_H) continue;

    // Ближе к зрителю — ярче и чуть более бирюзовые
    uint8_t r = (uint8_t)((35  + zNorm * 95)  * (0.75f + synthGlow * 0.45f));
    uint8_t g = (uint8_t)((135 + zNorm * 110) * (0.75f + synthGlow * 0.45f));
    uint8_t b = (uint8_t)((195 + zNorm * 60)  * (0.75f + synthGlow * 0.45f));
    uint16_t hCol = rgb888ToBuf565(r, g, b);

    uint16_t* row = buf + y * SCREEN_W;
    for (int x = 0; x < SCREEN_W; x++) row[x] = hCol;
  }
}
