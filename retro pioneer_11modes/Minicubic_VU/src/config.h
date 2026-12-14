#pragma once
#include <Arduino.h>

// =====================================================================
//   MINICUBIC X1 — ВСЕ НАСТРОЙКИ, КАЛИБРОВКА И ВЫБОР РЕЖИМОВ (config.h)
// =====================================================================

// --------------------- 1. ЭКРАН ST7735S (SPI) ------------------------
#define SCREEN_W          160
#define SCREEN_H          128
#define SCREEN_ROTATION   1         // 1 = альбомная, 3 = перевернуть на 180°

#define TFT_PIN_SCLK      4         // Экран пин 3 (SCK)
#define TFT_PIN_MOSI      6         // Экран пин 4 (SDA)
#define TFT_PIN_DC        10        // Экран пин 6 (RS)
#define TFT_PIN_CS        7         // Экран пин 7 (CS)
#define TFT_PIN_RST       3         // Экран пин 5 (RES)

// Частота SPI дисплея (27 МГц стабильно на проводах; при помехах снизьте до 20000000)
#define SPI_FREQ_WRITE    27000000
#define SPI_FREQ_READ     16000000

#define TFT_OFFSET_X      0         // Если по краю полоска шума — поставьте 2
#define TFT_OFFSET_Y      0         // Если по краю полоска шума — поставьте 1
#define TFT_INVERT        false     // true, если чёрный фон стал белым
#define TFT_RGB_ORDER     true      // Порядок RGB/BGR для вашей матрицы

// --------------------- 2. КНОПКА И МИКРОФОН I2S ----------------------
// Для сенсорной кнопки TTP223 без пайки перемычки A:
// поставьте BUTTON_PIN 20 (или 21) и BUTTON_ACTIVE_HIGH true
#define BUTTON_PIN          9       // Кнопка переключения режимов (совпадает с BOOT)
#define BUTTON_ACTIVE_HIGH  false   // false = тактовая к GND / TTP223 с перемычкой A
#define BTN_DEBOUNCE_MS     40      // Антидребезг (мс)
#define BTN_LONG_PRESS_MS   550     // Длинное нажатие (>= 550 мс) — шаг НАЗАД на прошлый режим

#define I2S_WS              0       // INMP441 WS
#define I2S_SCK             1       // INMP441 SCK
#define I2S_SD              5       // INMP441 SD
#define I2S_PORT            I2S_NUM_0

// --------------------- 3. ВКЛЮЧЕНИЕ / ОТКЛЮЧЕНИЕ РЕЖИМОВ -------------
// Поставьте 0 у любого режима, чтобы временно скрыть его из круговой ленты
#define ENABLE_MODE_VU          1   // 1. Ретро VU-метр PIONEER
#define ENABLE_MODE_WINAMP      1   // 2. Классический Winamp-анализатор спектра
#define ENABLE_MODE_PIONEER     1   // 3. Неоновый логотип Pioneer в такт музыке
#define ENABLE_MODE_DVD         1   // 4. Заставка DVD Video
#define ENABLE_MODE_SEA         1   // 5. Бирюзовое 3D-море волн
#define ENABLE_MODE_CRT         1   // 6. Люминофорный CRT-осциллограф
#define ENABLE_MODE_SYNTHWAVE   1   // 7. Synthwave-горизонт (ретро-сетка + солнце)
#define ENABLE_MODE_REEL        1   // 8. Катушечная дека Pioneer (вращающиеся бобины)
#define ENABLE_MODE_LISSAJOUS   1   // 9. Векторные фигуры Лиссажу с послесвечением
#define ENABLE_MODE_PULSAR      1   // 10. Неоновый пульсар (круговой 24-полосный спектр)
#define ENABLE_MODE_AURORA      1   // 11. Северное сияние

// --------------------- 4. ЕДИНАЯ КАЛИБРОВКА ЗВУКА --------------------
#define SAMPLE_RATE       16000
#define SAMPLES_COUNT     256

#define MIC_GAIN_DB       15.0f     // Общая чувствительность микрофона (дБ)
#define NOISE_FLOOR_DB   -23.0f     // Порог тишины (дБ) для PLAY, Pioneer, моря, бобин и т.д.

#define VU_ATTACK_ALPHA   0.45f     // Скорость броска стрелки VU вверх
#define VU_RELEASE_ALPHA  0.14f     // Плавность возврата стрелки VU вниз

// --------------------- 5. WINAMP-АНАЛИЗАТОР СПЕКТРА ------------------
#define SPEC_BANDS        24        // Количество столбцов
#define SPEC_HEIGHT_PX    100       // Высота шкалы в пикселях (-30 .. +10 dB)
#define SPEC_FLOOR_DB    -30.0f     // Нижняя граница шкалы дБ
#define SPEC_CEIL_DB      10.0f     // Верхняя граница шкалы дБ
#define SPEC_GAIN_OFFSET  0.0f      // Тонкий сдвиг спектра относительно VU-метра (0.0f = 1 в 1)
#define SPEC_SHOW_PEAK    true      // Серые падающие «шапки» пиков

#define SPEC_HPF_COEFF    0.96f     // ВЧ-фильтр (~95 Гц) против постоянного смещения и 50 Гц
#define SPEC_TREBLE_TILT  0.25f     // Лёгкий подъём ВЧ на каждую полосу (дБ)
#define SPEC_ATTACK       0.58f     // Скорость подъёма столбиков
#define SPEC_RELEASE      0.20f     // Скорость спада столбиков
#define SPEC_PEAK_HOLD    14        // Задержка серой шапки на пике (в кадрах)
#define SPEC_PEAK_FALL    1.35f     // Скорость падения пика (пикселей за кадр)

static const float SPEC_LOW_CUT_DB[4] = {-12.0f, -8.0f, -3.5f, -1.0f};

// --------------------- 6. ЭКРАН СНА И ЭСТЕТИЧЕСКИЕ РЕЖИМЫ ------------
// Экран сна (автозапуск заставки DVD после 1 минуты тишины)
#define SLEEP_TIMEOUT_MS    60000UL // 60000 = 1 минута (для теста можно поставить 10000UL)
#define SLEEP_WAKE_DB      -23.0f   // Выше этого порога устройство автоматически просыпается

// Неоновый логотип Pioneer (256 = 100% яркости оригинала)
#define PIONEER_MIN_BRIGHT  65
#define PIONEER_MAX_BRIGHT  420

// Заставка DVD Video
#define DVD_SPEED_PX_SEC    38.0f
#define DVD_FRAME_MS        16UL    // ~60 FPS в ручном режиме DVD

// Бирюзовое 3D-море
#define SEA_ROWS            30
#define SEA_COLS            64
#define SEA_MIN_BRIGHT      0.34f
#define SEA_MAX_BRIGHT      1.45f
#define SEA_SPEED_BASE      1.0f

// CRT-осциллограф
#define CRT_GAIN            2.6f    // Размах волны на экране (увеличьте, если волна мелкая)
#define CRT_DECAY           182     // Послесвечение 0..240 (больше = длиннее шлейф)

// Synthwave-горизонт
#define SYNTH_GRID_SPEED    1.35f   // Базовая скорость бега ретро-сетки

// Катушечная дека Pioneer
#define REEL_MAX_SPEED      3.2f    // Максимальная скорость вращения бобин (рад/сек)

// Фигуры Лиссажу
#define LISS_DECAY          208     // Длина затухающего следа (0..240)

// Северное сияние
#define AURORA_MIN_BRIGHT   0.35f
#define AURORA_MAX_BRIGHT   1.35f

// --------------------- 7. ЦВЕТА ИНТЕРФЕЙСА (RGB565) ------------------
static const uint16_t COLOR_BG          = 0x0000;
static const uint16_t COLOR_WHITE       = 0xFFFF;
static const uint16_t COLOR_RED         = 0xF800;
static const uint16_t COLOR_RED_DARK    = 0x4000;
static const uint16_t COLOR_ORANGE      = 0xFB40;
static const uint16_t COLOR_GREEN_DARK  = 0x0260;
static const uint16_t COLOR_GREEN_BR    = 0x07E0;
static const uint16_t COLOR_GRAY        = 0x7BEF;
static const uint16_t COLOR_DARK_GRAY   = 0x528A;
static const uint16_t COLOR_LIGHT_GRAY  = 0xBDF7;
static const uint16_t COLOR_LIGHT_PINK  = 0xFB56;

static const uint16_t COLOR_WINAMP_DOT  = 0x18E5;
static const uint16_t COLOR_WINAMP_BLUE = 0x5CB7;
static const uint16_t COLOR_WINAMP_PEAK = 0xBDF7;
static const uint16_t COLOR_WINAMP_DB   = 0x9D37;
static const uint16_t COLOR_WINAMP_DB0  = 0xEC65;
static const uint16_t COLOR_WINAMP_DB10 = 0xF1E6;
static const uint16_t COLOR_WINAMP_FREQ = 0xADB9;
