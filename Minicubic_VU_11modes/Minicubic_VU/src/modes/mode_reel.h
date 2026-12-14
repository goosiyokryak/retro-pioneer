#pragma once
#include "../config.h"
#include "../display.h"
#include "../audio.h"

// =====================================================================
//   РЕЖИМ 8: КАТУШЕЧНАЯ ДЕКА PIONEER (modes/mode_reel.h)
// =====================================================================

static const int BG_ID_REEL = 8;
static float         reelAngle       = 0.0f;
static float         reelSpeed       = 0.0f;
static unsigned long lastReelFrameMs = 0;

static void renderStaticReelBg(LGFX_Sprite& dst) {
  dst.fillSprite(COLOR_BG);

  // Тёмный металлический корпус магнитофона с тонкой рамкой
  dst.fillRect(2, 2, SCREEN_W - 4, SCREEN_H - 4, rgb888To565(18, 20, 26));
  dst.drawRect(2, 2, SCREEN_W - 4, SCREEN_H - 4, rgb888To565(75, 82, 95));

  // Верхняя ниша под бобины
  dst.fillRect(6, 6, SCREEN_W - 12, 82, rgb888To565(8, 10, 14));
  dst.drawRect(6, 6, SCREEN_W - 12, 82, rgb888To565(50, 56, 66));

  // Нижняя панель блока головок и логотип PIONEER
  dst.fillRect(54, 92, 52, 16, rgb888To565(160, 168, 178));
  dst.drawRect(54, 92, 52, 16, COLOR_WHITE);
  dst.setTextDatum(lgfx::middle_center);
  dst.setFont(&fonts::Font0);
  dst.setTextColor(COLOR_BG, rgb888To565(160, 168, 178));
  dst.drawString("PIONEER", 80, 100);

  // Направляющие ролики ленты слева и справа
  dst.fillCircle(24, 98, 5, rgb888To565(145, 152, 162));
  dst.fillCircle(24, 98, 2, rgb888To565(40, 44, 52));
  dst.fillCircle(136, 98, 5, rgb888To565(145, 152, 162));
  dst.fillCircle(136, 98, 2, rgb888To565(40, 44, 52));

  // Магнитная лента через ролики и блок головок
  uint16_t tapeCol = rgb888To565(70, 52, 42);
  dst.drawLine(14, 62, 21, 98, tapeCol);
  dst.drawLine(24, 103, 54, 107, tapeCol);
  dst.drawLine(54, 107, 106, 107, tapeCol);
  dst.drawLine(106, 107, 136, 103, tapeCol);
  dst.drawLine(139, 98, 146, 62, tapeCol);

  // Нижняя подпись
  dst.setTextDatum(lgfx::bottom_center);
  dst.setTextColor(COLOR_GRAY, rgb888To565(18, 20, 26));
  dst.drawString("REEL TO REEL", 80, 123);
}

static void drawSingleReel(int cx, int cy, int rOuter, int rTape, float angle) {
  // Тёмная намотка магнитной ленты + светлый металлический фланец
  spr.fillCircle(cx, cy, rOuter, rgb888To565(155, 164, 176));
  spr.drawCircle(cx, cy, rOuter, rgb888To565(220, 228, 238));
  spr.drawCircle(cx, cy, rOuter - 2, rgb888To565(95, 102, 114));

  // Внутренний контур намотанной ленты (просвечивает через 3 выреза)
  uint16_t tapeCol = rgb888To565(34, 24, 20);
  uint16_t bgHole  = rgb888To565(10, 12, 16);

  // 3 фирменных трапециевидных окна в диске катушки
  for (int i = 0; i < 3; i++) {
    float a0 = angle + i * (2.0f * M_PI / 3.0f);
    float a1 = a0 + 0.68f;
    float aMid = a0 + 0.34f;

    int x1 = cx + (int)(cosf(a0) * 11.0f);
    int y1 = cy + (int)(sinf(a0) * 11.0f);
    int x2 = cx + (int)(cosf(a1) * 11.0f);
    int y2 = cy + (int)(sinf(a1) * 11.0f);
    int x3 = cx + (int)(cosf(a0) * (float)(rOuter - 4));
    int y3 = cy + (int)(sinf(a0) * (float)(rOuter - 4));
    int x4 = cx + (int)(cosf(a1) * (float)(rOuter - 4));
    int y4 = cy + (int)(sinf(a1) * (float)(rOuter - 4));

    spr.fillTriangle(x1, y1, x2, y2, x3, y3, bgHole);
    spr.fillTriangle(x2, y2, x3, y3, x4, y4, bgHole);

    // Видимый слой магнитной ленты внутри окна
    int xt3 = cx + (int)(cosf(a0) * (float)rTape);
    int yt3 = cy + (int)(sinf(a0) * (float)rTape);
    int xt4 = cx + (int)(cosf(a1) * (float)rTape);
    int yt4 = cy + (int)(sinf(a1) * (float)rTape);
    spr.fillTriangle(x1, y1, x2, y2, xt3, yt3, tapeCol);
    spr.fillTriangle(x2, y2, xt3, yt3, xt4, yt4, tapeCol);

    // Световая риска на спице (подчёркивает вращение)
    int xs = cx + (int)(cosf(aMid + 1.05f) * (float)(rOuter - 5));
    int ys = cy + (int)(sinf(aMid + 1.05f) * (float)(rOuter - 5));
    spr.drawLine(cx, cy, xs, ys, rgb888To565(205, 214, 224));
  }

  // Центральный замок NAB-адаптера (3 лепестка)
  spr.fillCircle(cx, cy, 8, rgb888To565(52, 58, 68));
  spr.drawCircle(cx, cy, 8, COLOR_WHITE);
  spr.fillCircle(cx, cy, 3, rgb888To565(200, 208, 218));
  for (int i = 0; i < 3; i++) {
    float a = angle + i * (2.0f * M_PI / 3.0f);
    int px = cx + (int)(cosf(a) * 6.0f);
    int py = cy + (int)(sinf(a) * 6.0f);
    spr.drawPixel(px, py, COLOR_LIGHT_PINK);
  }
}

static void modeReelInit() {
  lastReelFrameMs = millis();
}

static void modeReelEnter() {
  lastReelFrameMs = millis();
  if (bgSpr.getBuffer() != nullptr && cachedBgId != BG_ID_REEL) {
    renderStaticReelBg(bgSpr);
    cachedBgId = BG_ID_REEL;
  }
}

static void modeReelDraw() {
  unsigned long now = millis();
  float dt = (lastReelFrameMs == 0) ? 0.016f : (float)(now - lastReelFrameMs) * 0.001f;
  if (dt > 0.1f) dt = 0.016f;
  lastReelFrameMs = now;

  bool isPlaying = (currentDb > NOISE_FLOOR_DB);
  float level = mapFloat(currentDb, NOISE_FLOOR_DB, 4.0f, 0.0f, 1.0f);

  // Плавный разгон при появлении музыки и инерционное торможение в паузе
  float targetSpeed = isPlaying ? (REEL_MAX_SPEED * (0.55f + 0.45f * level)) : 0.0f;
  reelSpeed += (targetSpeed - reelSpeed) * (isPlaying ? 0.12f : 0.05f);
  reelAngle += reelSpeed * dt;
  if (reelAngle >= 2.0f * M_PI) reelAngle -= 2.0f * M_PI;

  if (bgSpr.getBuffer() != nullptr) {
    if (cachedBgId != BG_ID_REEL) modeReelEnter();
    memcpy(spr.getBuffer(), bgSpr.getBuffer(), FRAME_BYTES);
  } else {
    renderStaticReelBg(spr);
  }

  // Левая (чуть больше ленты) и правая катушки
  drawSingleReel(44,  47, 33, 27, -reelAngle);
  drawSingleReel(116, 47, 33, 22, -reelAngle * 1.12f);

  // Индикатор PLAY по центру и мини-шкалы уровня по бокам
  spr.fillCircle(80, 82, 2, isPlaying ? COLOR_GREEN_BR : COLOR_GREEN_DARK);

  int segs = (int)(level * 8.0f + 0.5f);
  for (int s = 0; s < 8; s++) {
    uint16_t col = (s < segs)
      ? ((s >= 6) ? COLOR_RED : ((s >= 4) ? COLOR_ORANGE : COLOR_GREEN_BR))
      : rgb888To565(32, 36, 42);
    spr.fillRect(10 + s * 5, 114, 3, 5, col);
    spr.fillRect(112 + s * 5, 114, 3, 5, col);
  }
}
