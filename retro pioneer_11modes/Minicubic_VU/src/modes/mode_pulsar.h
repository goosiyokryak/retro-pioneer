#pragma once
#include "../config.h"
#include "../assets.h"
#include "../display.h"
#include "../audio.h"

// =====================================================================
//   РЕЖИМ 10: НЕОНОВЫЙ ПУЛЬСАР / КРУГОВОЙ СПЕКТР (modes/mode_pulsar.h)
// =====================================================================

static const int PULSAR_RAYS   = 48; // 24 полосы зеркально по полному кругу 360°
static const int PULSAR_SPARKS = 26;

struct PulsarSpark {
  float x, y;
  float vx, vy;
  uint8_t life;
  uint8_t palIdx;
};

static int16_t      pulsarCosQ8[PULSAR_RAYS];
static int16_t      pulsarSinQ8[PULSAR_RAYS];
static uint16_t     pulsarPalBuf[32];
static PulsarSpark  pulsarSparks[PULSAR_SPARKS];
static float        pulsarGlow = 0.0f;
static float        pulsarPrevGlow = 0.0f;

static void modePulsarInit() {
  for (int i = 0; i < PULSAR_RAYS; i++) {
    float a = (2.0f * M_PI * (float)i) / (float)PULSAR_RAYS - (M_PI * 0.5f);
    pulsarCosQ8[i] = (int16_t)roundf(cosf(a) * 256.0f);
    pulsarSinQ8[i] = (int16_t)roundf(sinf(a) * 256.0f);
  }
  for (int i = 0; i < 32; i++) {
    pulsarPalBuf[i] = packBuf565(pgm_read_word(&pulsarPalette[i]));
  }
  for (int i = 0; i < PULSAR_SPARKS; i++) {
    pulsarSparks[i].life = 0;
  }
}

static void modePulsarEnter() {
  for (int i = 0; i < PULSAR_SPARKS; i++) pulsarSparks[i].life = 0;
}

static void modePulsarDraw() {
  float targetGlow = mapFloat(currentDb, NOISE_FLOOR_DB, 3.0f, 0.0f, 1.0f);
  pulsarGlow += ((targetGlow > pulsarGlow) ? 0.55f : 0.16f) * (targetGlow - pulsarGlow);

  uint16_t* buf = (uint16_t*)spr.getBuffer();
  memset(buf, 0, FRAME_BYTES);

  const int cx = SCREEN_W / 2;
  const int cy = SCREEN_H / 2;
  const int rInner = 16 + (int)(pulsarGlow * 7.0f);

  // 1. Всплеск искр при резком ударе бита
  if (pulsarGlow - pulsarPrevGlow > 0.12f || (pulsarGlow > 0.55f && random(0, 3) == 0)) {
    int spawned = 0;
    for (int i = 0; i < PULSAR_SPARKS && spawned < 3; i++) {
      if (pulsarSparks[i].life == 0) {
        int ray = random(0, PULSAR_RAYS);
        float vx = (float)pulsarCosQ8[ray] / 256.0f;
        float vy = (float)pulsarSinQ8[ray] / 256.0f;
        float spd = 1.2f + (float)random(0, 18) * 0.12f + pulsarGlow * 1.4f;
        pulsarSparks[i].x = (float)cx + vx * (float)(rInner + 4);
        pulsarSparks[i].y = (float)cy + vy * (float)(rInner + 4);
        pulsarSparks[i].vx = vx * spd;
        pulsarSparks[i].vy = vy * spd;
        pulsarSparks[i].life = 26 + (uint8_t)random(0, 18);
        pulsarSparks[i].palIdx = (uint8_t)random(0, 32);
        spawned++;
      }
    }
  }
  pulsarPrevGlow = pulsarGlow;

  // 2. 48 радиальных лучей по 24 полосам БПФ (зеркальная симметрия слева и справа)
  for (int i = 0; i < PULSAR_RAYS; i++) {
    int band = (i < SPEC_BANDS) ? i : (PULSAR_RAYS - 1 - i);
    int rayLen = 4 + (int)(bandPx[band] * 0.38f);
    if (rayLen > 42) rayLen = 42;

    int32_t cQ8 = pulsarCosQ8[i];
    int32_t sQ8 = pulsarSinQ8[i];

    for (int r = 0; r < rayLen; r++) {
      int dist = rInner + r;
      int px = cx + ((cQ8 * dist) >> 8);
      int py = cy + ((sQ8 * dist) >> 8);
      if ((unsigned)px >= SCREEN_W || (unsigned)py >= SCREEN_H) break;

      int palIdx = (r * 31) / (rayLen > 1 ? rayLen - 1 : 1);
      buf[py * SCREEN_W + px] = pulsarPalBuf[palIdx];
    }

    // Белая точка пика на конце луча
    int pkLen = 4 + (int)(peakPx[band] * 0.38f);
    if (pkLen > 44) pkLen = 44;
    int px = cx + ((cQ8 * (rInner + pkLen)) >> 8);
    int py = cy + ((sQ8 * (rInner + pkLen)) >> 8);
    putPixelFast(buf, px, py, packBuf565(COLOR_WHITE));
  }

  // 3. Обновление и отрисовка разлетающихся искр
  for (int i = 0; i < PULSAR_SPARKS; i++) {
    if (pulsarSparks[i].life == 0) continue;
    pulsarSparks[i].x += pulsarSparks[i].vx;
    pulsarSparks[i].y += pulsarSparks[i].vy;
    pulsarSparks[i].life--;

    int sx = (int)pulsarSparks[i].x;
    int sy = (int)pulsarSparks[i].y;
    if ((unsigned)sx < SCREEN_W && (unsigned)sy < SCREEN_H) {
      buf[sy * SCREEN_W + sx] = pulsarPalBuf[pulsarSparks[i].palIdx];
    } else {
      pulsarSparks[i].life = 0;
    }
  }

  // 4. Неоновое центральное ядро (концентрические светящиеся кольца)
  spr.drawCircle(cx, cy, rInner,     rgb888To565(120, 250, 255));
  spr.drawCircle(cx, cy, rInner - 1, rgb888To565(0,   210, 255));
  spr.drawCircle(cx, cy, rInner - 4, rgb888To565(165,  60, 240));
  spr.drawCircle(cx, cy, 5 + (int)(pulsarGlow * 3.0f), COLOR_WHITE);
}
