#pragma once
#include "../config.h"
#include "../assets.h"
#include "../display.h"
#include "../audio.h"

// =====================================================================
//   РЕЖИМ 11: СЕВЕРНОЕ СИЯНИЕ (modes/mode_aurora.h)
// =====================================================================

static uint16_t      auroraGreenBuf[64];
static uint16_t      auroraVioletBuf[64];
static float         auroraGlow        = 0.0f;
static float         auroraT1          = 0.0f;
static float         auroraT2          = 0.0f;
static unsigned long lastAuroraFrameMs = 0;

// Координаты звёзд на ночном небе
static const uint8_t auroraStars[24][2] = {
  {8,10},{22,6},{38,16},{54,9},{71,14},{89,7},{106,18},{125,8},
  {142,14},{153,6},{15,28},{47,30},{82,25},{118,32},{148,27},{29,44},
  {64,39},{98,42},{133,45},{11,55},{150,52},{42,11},{112,12},{77,5}
};

static void modeAuroraInit() {
  for (int i = 0; i < 64; i++) {
    auroraGreenBuf[i]  = packBuf565(pgm_read_word(&auroraGreenPal[i]));
    auroraVioletBuf[i] = packBuf565(pgm_read_word(&auroraVioletPal[i]));
  }
  lastAuroraFrameMs = millis();
}

static void modeAuroraEnter() {
  lastAuroraFrameMs = millis();
}

static void modeAuroraDraw() {
  unsigned long now = millis();
  float dt = (lastAuroraFrameMs == 0) ? 0.016f : (float)(now - lastAuroraFrameMs) * 0.001f;
  if (dt > 0.1f) dt = 0.016f;
  lastAuroraFrameMs = now;

  float targetGlow = mapFloat(currentDb, NOISE_FLOOR_DB, 2.0f, 0.0f, 1.0f);
  auroraGlow += ((targetGlow > auroraGlow) ? 0.45f : 0.12f) * (targetGlow - auroraGlow);

  float spd = (0.75f + auroraGlow * 1.15f) * dt;
  auroraT1 += 24.0f * spd;
  auroraT2 += 17.0f * spd;
  if (auroraT1 >= 256.0f) auroraT1 -= 256.0f;
  if (auroraT2 >= 256.0f) auroraT2 -= 256.0f;

  uint8_t t1 = (uint8_t)auroraT1;
  uint8_t t2 = (uint8_t)auroraT2;

  uint16_t brightQ8 = (uint16_t)((AURORA_MIN_BRIGHT + auroraGlow * (AURORA_MAX_BRIGHT - AURORA_MIN_BRIGHT)) * 256.0f);
  uint16_t* buf = (uint16_t*)spr.getBuffer();

  // Расчёт мягких «штор» авроры на полуразрешении 80x64 (блоки 2x2 пикселя -> 50+ FPS на ESP32-C3)
  const int W2 = SCREEN_W / 2; // 80
  const int H2 = SCREEN_H / 2; // 64
  const int horizonY2 = 57;    // Силуэт тёмных сопок внизу (y = 114..127)

  for (int gx = 0; gx < W2; gx++) {
    // Форма двух наложенных волн «шторы» по горизонтали
    int w1 = (int8_t)pgm_read_byte(&sinLut256[(uint8_t)(gx * 3 + t1)]);
    int w2 = (int8_t)pgm_read_byte(&sinLut256[(uint8_t)(gx * 5 - t2)]);
    int w3 = (int8_t)pgm_read_byte(&sinLut256[(uint8_t)(gx * 2 + (t2 << 1))]);

    // Нижняя яркая кромка шторы (плавно волнится в средней части экрана)
    int baseH = 34 + ((w1 * 10 + w2 * 6) >> 7);
    // Яркость данного вертикального столба шторы (0..255)
    int colIntensity = 128 + ((w1 * 62 + w3 * 65) >> 7);
    if (colIntensity < 0) colIntensity = 0;
    // Доля фиолетового оттенка на верхних сполохах
    int violetShift = (w2 > 10) ? 1 : 0;

    int x0 = gx << 1;

    for (int gy = 0; gy < H2; gy++) {
      uint16_t col = 0;

      if (gy < horizonY2) {
        int dy = baseH - gy; // > 0 выше нижней кромки (вверх тянутся лучи авроры)
        int vEnv = 0;
        if (dy >= 0 && dy < 34) {
          // Резкий яркий низ шторы и мягкое затухание вверх
          vEnv = 255 - (dy * 255) / 34;
          vEnv = (vEnv * vEnv) >> 8;
        } else if (dy < 0 && dy > -7) {
          // Мягкий нижний край
          vEnv = 255 + (dy * 255) / 7;
        }

        if (vEnv > 4) {
          // Вертикальная рябь-мерцание лучей
          int ray = 215 + (((int8_t)pgm_read_byte(&sinLut256[(uint8_t)(gx * 9 + gy * 2 - t1)]) * 40) >> 7);
          int val = (((colIntensity * vEnv) >> 8) * ray) >> 8;
          int idx = (val * brightQ8) >> 10;
          if (idx > 63) idx = 63;

          if (idx > 2) {
            // Верхние кончики лучей переходят в фиолетовый, основа — изумрудно-бирюзовая
            bool useViolet = (dy > 14 && (violetShift || dy > 20));
            col = useViolet ? auroraVioletBuf[idx] : auroraGreenBuf[idx];
          }
        }
      } else {
        // Тёмный силуэт холмов и мягкое отражение внизу
        int ridge = horizonY2 + (((int8_t)pgm_read_byte(&sinLut256[(uint8_t)(gx * 4)])) >> 6);
        col = (gy >= ridge) ? 0 : rgb888ToBuf565(0, 8, 12);
      }

      uint16_t* row0 = buf + (gy << 1) * SCREEN_W + x0;
      uint16_t* row1 = row0 + SCREEN_W;
      row0[0] = col; row0[1] = col;
      row1[0] = col; row1[1] = col;
    }
  }

  // Тонкие мерцающие звёзды в тёмных участках неба
  for (int i = 0; i < 24; i++) {
    int sx = auroraStars[i][0];
    int sy = auroraStars[i][1];
    uint8_t tw = (uint8_t)(120 + (((int8_t)pgm_read_byte(&sinLut256[(uint8_t)(t2 * 2 + i * 29)])) >> 1));
    putPixelAdd(buf, sx, sy, tw >> 1, tw >> 1, tw);
  }
}
