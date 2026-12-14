#include <Arduino.h>
#include "config.h"
#include "assets.h"
#include "display.h"
#include "audio.h"

// ===================== ПОДКЛЮЧЕНИЕ ОТДЕЛЬНЫХ ФАЙЛОВ РЕЖИМОВ =====================
#include "modes/mode_dvd.h" // Всегда подключён для автоматического экрана сна
#if ENABLE_MODE_VU
  #include "modes/mode_vu.h"
#endif
#if ENABLE_MODE_WINAMP
  #include "modes/mode_winamp.h"
#endif
#if ENABLE_MODE_PIONEER
  #include "modes/mode_pioneer.h"
#endif
#if ENABLE_MODE_SEA
  #include "modes/mode_sea.h"
#endif
#if ENABLE_MODE_CRT
  #include "modes/mode_crt.h"
#endif
#if ENABLE_MODE_SYNTHWAVE
  #include "modes/mode_synthwave.h"
#endif
#if ENABLE_MODE_REEL
  #include "modes/mode_reel.h"
#endif
#if ENABLE_MODE_LISSAJOUS
  #include "modes/mode_lissajous.h"
#endif
#if ENABLE_MODE_PULSAR
  #include "modes/mode_pulsar.h"
#endif
#if ENABLE_MODE_AURORA
  #include "modes/mode_aurora.h"
#endif

// ===================== РЕЕСТР АКТИВНЫХ РЕЖИМОВ =====================
struct ModeEntry {
  const char* name;
  void (*init)();
  void (*enter)();
  void (*draw)();
  bool needAudio;     // false только для ручного режима DVD (~60 FPS без I2S)
  bool needSpectrum;  // true для Winamp и Неонового пульсара (расчёт 24 полос БПФ)
  bool needWave;      // true для CRT-осциллографа (захват живой волны)
};

static const ModeEntry activeModes[] = {
#if ENABLE_MODE_VU
  { "VU METER",   modeVuInit,        modeVuEnter,        modeVuDraw,        true,  false, false },
#endif
#if ENABLE_MODE_WINAMP
  { "WINAMP",     modeWinampInit,    modeWinampEnter,    modeWinampDraw,    true,  true,  false },
#endif
#if ENABLE_MODE_PIONEER
  { "PIONEER",    modePioneerInit,   modePioneerEnter,   modePioneerDraw,   true,  false, false },
#endif
#if ENABLE_MODE_DVD
  { "DVD",        modeDvdInit,       modeDvdEnter,       modeDvdDraw,       false, false, false },
#endif
#if ENABLE_MODE_SEA
  { "AUDIO SEA",  modeSeaInit,       modeSeaEnter,       modeSeaDraw,       true,  false, false },
#endif
#if ENABLE_MODE_CRT
  { "CRT SCOPE",  modeCrtInit,       modeCrtEnter,       modeCrtDraw,       true,  false, true  },
#endif
#if ENABLE_MODE_SYNTHWAVE
  { "SYNTHWAVE",  modeSynthwaveInit, modeSynthwaveEnter, modeSynthwaveDraw, true,  false, false },
#endif
#if ENABLE_MODE_REEL
  { "REEL DECK",  modeReelInit,      modeReelEnter,      modeReelDraw,      true,  false, false },
#endif
#if ENABLE_MODE_LISSAJOUS
  { "LISSAJOUS",  modeLissajousInit, modeLissajousEnter, modeLissajousDraw, true,  false, false },
#endif
#if ENABLE_MODE_PULSAR
  { "PULSAR",     modePulsarInit,    modePulsarEnter,    modePulsarDraw,    true,  true,  false },
#endif
#if ENABLE_MODE_AURORA
  { "AURORA",     modeAuroraInit,    modeAuroraEnter,    modeAuroraDraw,    true,  false, false },
#endif
};

static const int ACTIVE_MODES_COUNT = sizeof(activeModes) / sizeof(activeModes[0]);

// ===================== СОСТОЯНИЕ СИСТЕМЫ И КНОПКИ =====================
static int           modeIdx        = 0;
static bool          isSleeping     = false;
static unsigned long lastSoundTime  = 0;
static unsigned long lastDvdPushMs  = 0;

// Умная кнопка: короткое нажатие = следующий режим, длинное (>= 550 мс) = предыдущий режим
static bool          btnIsDown      = false;
static bool          btnLongFired   = false;
static unsigned long btnDownMs      = 0;
static unsigned long btnLastEdgeMs  = 0;

static void switchMode(int delta) {
  modeIdx = (modeIdx + delta + ACTIVE_MODES_COUNT) % ACTIVE_MODES_COUNT;
  activeModes[modeIdx].enter();
  Serial.printf("Mode -> %d: %s\n", modeIdx + 1, activeModes[modeIdx].name);
}

static void handleButton() {
  bool raw = digitalRead(BUTTON_PIN);
  bool pressedNow = BUTTON_ACTIVE_HIGH ? (raw == HIGH) : (raw == LOW);
  unsigned long now = millis();

  if (pressedNow && !btnIsDown && (now - btnLastEdgeMs > BTN_DEBOUNCE_MS)) {
    btnIsDown     = true;
    btnLongFired  = false;
    btnDownMs     = now;
    btnLastEdgeMs = now;
    lastSoundTime = now;
  } else if (pressedNow && btnIsDown && !btnLongFired && (now - btnDownMs >= BTN_LONG_PRESS_MS)) {
    // Длинное удержание -> шаг назад на предыдущий режим (или выход из сна)
    btnLongFired  = true;
    lastSoundTime = now;
    if (isSleeping) {
      isSleeping = false;
      activeModes[modeIdx].enter();
    } else {
      switchMode(-1);
    }
  } else if (!pressedNow && btnIsDown && (now - btnLastEdgeMs > BTN_DEBOUNCE_MS)) {
    btnIsDown     = false;
    btnLastEdgeMs = now;
    lastSoundTime = now;

    if (!btnLongFired) {
      // Короткое нажатие -> выход из сна или шаг вперёд на следующий режим
      if (isSleeping) {
        isSleeping = false;
        activeModes[modeIdx].enter();
      } else {
        switchMode(+1);
      }
    }
  }
}

static void updateSleepState() {
  if (currentDb > SLEEP_WAKE_DB) {
    lastSoundTime = millis();
    if (isSleeping) {
      isSleeping = false;
      activeModes[modeIdx].enter();
    }
  } else if (!isSleeping && (millis() - lastSoundTime >= SLEEP_TIMEOUT_MS)) {
    isSleeping = true;
    modeDvdEnter();
  }
}

// ===================== SETUP & LOOP =====================
void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\n=== MINICUBIC X1 MODULAR START ===");

  pinMode(BUTTON_PIN, BUTTON_ACTIVE_HIGH ? INPUT_PULLDOWN : INPUT_PULLUP);
  randomSeed(micros());

  initDisplay();
  drawBootScreen();

  // Инициализация общих таблиц и всех активных режимов (+ DVD для экрана сна)
  modeDvdInit();
  for (int i = 0; i < ACTIVE_MODES_COUNT; i++) {
    activeModes[i].init();
  }

  initFFT();
  setupI2S();

  activeModes[modeIdx].enter();
  lastSoundTime = millis();

  // Удерживаем шину SPI открытой для асинхронного DMA параллельно с I2S
  tft.startWrite();
  Serial.printf("=== READY (%d modes) ===\n", ACTIVE_MODES_COUNT);
}

void loop() {
  handleButton();

  const ModeEntry& cur = activeModes[modeIdx];

  // Ручной режим DVD (без опроса микрофона -> плавные ~60 FPS)
  if (!isSleeping && !cur.needAudio) {
    unsigned long now = millis();
    if (now - lastDvdPushMs >= DVD_FRAME_MS) {
      lastDvdPushMs = now;
      tft.waitDMA();
      cur.draw();
      spr.pushSprite(0, 0);
    }
    return;
  }

  // Чтение звука и расчёт БПФ/волны параллельно с отправкой предыдущего кадра по DMA
  bool doSpec = (!isSleeping && cur.needSpectrum);
  bool doWave = (!isSleeping && cur.needWave);
  readAudio(doSpec, doWave);
  updateSleepState();

  tft.waitDMA();

  if (isSleeping) {
    modeDvdDraw();
  } else {
    cur.draw();
  }

  spr.pushSprite(0, 0);
}
