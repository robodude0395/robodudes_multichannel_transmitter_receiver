// Bring-up test for the 1.8" ST7735 TFT (160x128 landscape) plus a live
// inputs screen. Throwaway; separate from the main firmware.
// Arduino STM32 core + Wire + Adafruit GFX/ST7735.
//
// Phase 1 (self-test): colour fills, border + corner markers, text in both rotations.
// Phase 2 (live)     : gimbal axes, pots, battery, 14 expander inputs.
//                      TRIG1 + TRIG2 pressed together flips rotation 0 <-> 180.
//
// TFT  : SPI2 SCK PB13, MISO PB14, MOSI PB15; CS PB12, DC PB10, RST PC13, BL PB8
// SD   : SD_CS PB9 is driven high so the SD module stays off the shared bus
// I2C  : I2C1 PB6 SCL, PB7 SDA, 400 kHz, TCA9555/PCA9555 at 0x20
// ADC  : PA0..PA5 axes, PA6/PA7 pots, PB0 battery sense (12-bit raw)
// Log  : optional USB CDC on the Black Pill USB-C; never required.
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

// ---- Config ----------------------------------------------------------------
#if defined(TFT_TAB_GREEN)
static const uint8_t TAB = INITR_GREENTAB;
#elif defined(TFT_TAB_RED)
static const uint8_t TAB = INITR_REDTAB;
#else
static const uint8_t TAB = INITR_BLACKTAB;  // default
#endif
// Backlight pin has a 10k pull-down; high = on [verify polarity on the bench].
#ifndef BL_ON_LEVEL
#define BL_ON_LEVEL HIGH
#endif
static const uint8_t ROT_A = 1;  // landscape, "0 degrees"
static const uint8_t ROT_B = 3;  // landscape, 180 degrees from ROT_A

static const uint8_t PIN_TFT_CS = PB12;
static const uint8_t PIN_TFT_DC = PB10;
static const uint8_t PIN_TFT_RST = PC13;  // also the board LED
static const uint8_t PIN_TFT_BL = PB8;
static const uint8_t PIN_SD_CS = PB9;

static SPIClass spi2(PB15, PB14, PB13);  // MOSI, MISO, SCLK = SPI2
static Adafruit_ST7735 tft(&spi2, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);

// ---- Inputs (adapted from input_test) ---------------------------------------
static const uint8_t TCA_ADDR = 0x20;
// Expander word = P0 (low byte) | P1 << 8. Active low: pressed = bit 0.
static const char* const NAMES[14] = {
  "STICK_BTN_L", "STICK_BTN_R", "TOG1", "TOG2", "TRIG1", "TRIG2",
  "DPAD_L_UP", "DPAD_L_DOWN", "DPAD_L_LEFT", "DPAD_L_RIGHT",
  "DPAD_R_UP", "DPAD_R_DOWN", "DPAD_R_LEFT", "DPAD_R_RIGHT"
};
// Short on-screen labels, same order as NAMES.
static const char* const SHORT[14] = {
  "SBL", "SBR", "TG1", "TG2", "TR1", "TR2", "LUP", "LDN", "LLF", "LRT", "RUP", "RDN", "RLF", "RRT"
};
static const uint32_t ANALOG_PINS[9] = {PA0, PA1, PA2, PA3, PA4, PA5, PA6, PA7, PB0};
static const uint32_t VREF_MV = 3300;  // assumed, no calibration
static const uint32_t DIV_NUM = 2;     // R113 = R114 = 100k
static const uint16_t USED_MASK = 0x3FFF;

static bool expanderOk = false;
static uint16_t ioWord = 0xFFFF;

static bool readExpander(uint16_t &word) {
  Wire.beginTransmission(TCA_ADDR);
  Wire.write((uint8_t)0x00);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)TCA_ADDR, 2) != 2) return false;
  uint8_t lo = Wire.read();
  uint8_t hi = Wire.read();
  word = (uint16_t)(hi << 8) | lo;
  return true;
}

// ---- Colours ---------------------------------------------------------------
static const uint16_t C_BG = ST77XX_BLACK;
static const uint16_t C_FG = ST77XX_WHITE;
static const uint16_t C_DIM = 0x4208;
static const uint16_t C_BAR = ST77XX_CYAN;
static const uint16_t C_ON = ST77XX_GREEN;
static const uint16_t C_ERR = ST77XX_RED;

// ---- Self-test -------------------------------------------------------------
static void textScreen(uint8_t rot) {
  tft.setRotation(rot);
  tft.fillScreen(C_BG);
  tft.drawRect(0, 0, tft.width(), tft.height(), C_FG);
  // Corner markers: TL red, TR green, BL blue, BR yellow.
  tft.fillRect(1, 1, 10, 10, ST77XX_RED);
  tft.fillRect(tft.width() - 11, 1, 10, 10, ST77XX_GREEN);
  tft.fillRect(1, tft.height() - 11, 10, 10, ST77XX_BLUE);
  tft.fillRect(tft.width() - 11, tft.height() - 11, 10, 10, ST77XX_YELLOW);
  tft.setTextWrap(false);
  tft.setTextColor(C_FG);
  tft.setTextSize(2);
  tft.setCursor(16, 16);
  tft.print(rot == ROT_A ? "ROT 1 (0 deg)" : "ROT 3 (180)");
  tft.setTextSize(1);
  tft.setCursor(16, 40);
  tft.printf("%dx%d  setRotation(%d)", tft.width(), tft.height(), rot);
  tft.setCursor(16, 52);
  tft.print("ABCDEFGHIJKLMNOPQRST");
  tft.setCursor(16, 62);
  tft.print("abcdefghijklmnopqrst");
  tft.setCursor(16, 72);
  tft.print("0123456789 !@#$%^&*()");
  tft.setCursor(16, 90);
  tft.print("TL red  TR green");
  tft.setCursor(16, 100);
  tft.print("BL blue BR yellow");
}

static void selfTest() {
  const uint16_t fills[] = {ST77XX_RED, ST77XX_GREEN, ST77XX_BLUE, ST77XX_WHITE, ST77XX_BLACK};
  tft.setRotation(ROT_A);
  for (uint16_t c : fills) {
    tft.fillScreen(c);
    delay(400);
  }
  textScreen(ROT_A);
  delay(2500);
  textScreen(ROT_B);
  delay(2500);
}

// ---- Live screen -----------------------------------------------------------
static uint8_t rotation = ROT_A;
static const int BAR_W = 38;
// Axis/pot rows: 2 columns x 3 rows. Column 0 x=0, column 1 x=80.
static const int ROW_Y0 = 12;
static const int ROW_H = 10;

static uint16_t lastRaw[9];
static uint16_t lastMv;
static int8_t lastBtn[14];
static int8_t lastExp;  // -1 unknown, 0 error, 1 ok
static bool needFull = true;

static void rowPos(int idx, int &x, int &y) {  // idx 0..5 axes, 6..7 pots
  if (idx < 6) {
    x = (idx / 3) * 80;
    y = ROW_Y0 + (idx % 3) * ROW_H;
  } else {
    x = (idx - 6) * 80;
    y = ROW_Y0 + 3 * ROW_H + 4;
  }
}

static void drawStatic() {
  tft.setRotation(rotation);
  tft.fillScreen(C_BG);
  tft.setTextSize(1);
  tft.setTextWrap(false);
  tft.setTextColor(C_FG, C_BG);
  tft.setCursor(0, 0);
  tft.print("INPUTS");
  for (int i = 0; i < 8; i++) {
    int x, y;
    rowPos(i, x, y);
    tft.setTextColor(C_FG, C_BG);
    tft.setCursor(x, y);
    if (i < 6) tft.printf("A%d", i + 1); else tft.printf("P%d", i - 5);
    tft.drawRect(x + 13, y, BAR_W + 2, 9, C_DIM);
  }
  tft.setCursor(0, ROW_Y0 + 3 * ROW_H + 18);
  tft.print("VBAT");
  tft.setCursor(0, 106);
  tft.print("TR1+TR2: flip rot");
  memset(lastRaw, 0xFF, sizeof lastRaw);
  lastMv = 0xFFFF;
  memset(lastBtn, -1, sizeof lastBtn);
  lastExp = -1;
  needFull = false;
}

static void drawBar(int idx, uint16_t raw) {
  int x, y;
  rowPos(idx, x, y);
  int fill = (int)((uint32_t)raw * BAR_W / 4095);
  tft.fillRect(x + 14, y + 1, fill, 7, C_BAR);
  tft.fillRect(x + 14 + fill, y + 1, BAR_W - fill, 7, C_BG);
  tft.setTextColor(C_FG, C_BG);
  tft.setCursor(x + 54, y);
  tft.printf("%4u", raw);
}

static void drawButton(int i, bool pressed) {
  int col = i % 7, row = i / 7;
  int x = col * 22 + 3, y = 70 + row * 16;
  tft.fillRect(x, y, 21, 14, pressed ? C_ON : C_BG);
  tft.drawRect(x, y, 21, 14, pressed ? C_ON : C_DIM);
  tft.setTextColor(pressed ? C_BG : C_FG, pressed ? C_ON : C_BG);
  tft.setCursor(x + 2, y + 3);
  tft.print(SHORT[i]);
}

static void drawExpStatus(bool ok) {
  tft.setTextColor(ok ? C_ON : C_ERR, C_BG);
  tft.setCursor(60, 0);
  tft.print(ok ? "IO OK       " : "IO ERR (0x20)");
}

static void drawBattery(uint16_t raw, uint16_t mv) {
  tft.setTextColor(C_FG, C_BG);
  tft.setCursor(30, ROW_Y0 + 3 * ROW_H + 18);
  tft.printf("%4u  %u.%02uV", raw, mv / 1000, (mv % 1000) / 10);
}

static void liveStep() {
  uint16_t w = ioWord;
  bool ok = readExpander(w);
  expanderOk = ok;
  if (ok) {
    // Rotation toggle: TRIG1 + TRIG2 pressed together (rising edge only).
    static bool comboHeld = false;
    bool combo = !(w & (1u << 4)) && !(w & (1u << 5));
    if (combo && !comboHeld) {
      rotation = (rotation == ROT_A) ? ROT_B : ROT_A;
      needFull = true;
    }
    comboHeld = combo;
    ioWord = w;
  }
  if (needFull) drawStatic();

  int8_t e = ok ? 1 : 0;
  if (e != lastExp) { drawExpStatus(ok); lastExp = e; }

  uint16_t raw[9];
  for (int i = 0; i < 9; i++) raw[i] = analogRead(ANALOG_PINS[i]);
  for (int i = 0; i < 8; i++) {
    if (raw[i] != lastRaw[i]) { drawBar(i, raw[i]); lastRaw[i] = raw[i]; }
  }
  uint16_t mv = (uint32_t)raw[8] * VREF_MV * DIV_NUM / 4095;
  if (raw[8] != lastRaw[8] || mv != lastMv) {
    drawBattery(raw[8], mv);
    lastRaw[8] = raw[8];
    lastMv = mv;
  }
  for (int i = 0; i < 14; i++) {
    int8_t p = ok ? !(ioWord & (1u << i)) : 0;
    if (p != lastBtn[i]) { drawButton(i, p); lastBtn[i] = p; }
  }

  static uint32_t nextLog = 0;
  uint32_t now = millis();
  if ((int32_t)(now - nextLog) >= 0) {
    nextLog = now + 500;
    if (Serial) {
      Serial.printf("AX: %u %u %u %u %u %u POT: %u %u VBAT: %u (%u mV approx) IO:0x%04X %s\n",
                    raw[0], raw[1], raw[2], raw[3], raw[4], raw[5], raw[6], raw[7],
                    raw[8], mv, ioWord, ok ? "ok" : "err");
    }
  }
}

void setup() {
  Serial.begin(115200);  // optional log, never waited on
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);  // keep the SD card deselected
  pinMode(PIN_TFT_CS, OUTPUT);
  digitalWrite(PIN_TFT_CS, HIGH);
  pinMode(PIN_TFT_BL, OUTPUT);
  digitalWrite(PIN_TFT_BL, BL_ON_LEVEL);

  analogReadResolution(12);
  Wire.setSDA(PB7);
  Wire.setSCL(PB6);
  Wire.begin();
  Wire.setClock(400000);
  Wire.setTimeout(10);
  uint16_t w;
  expanderOk = readExpander(w);
  if (expanderOk) ioWord = w;

  tft.setSPISpeed(8000000);  // modest speed for jumper wiring
  tft.initR(TAB);
  selfTest();
  rotation = ROT_A;
  needFull = true;
}

void loop() {
  static uint32_t next = 0;
  uint32_t now = millis();
  if ((int32_t)(now - next) < 0) return;
  next = now + 40;  // about 25 Hz
  liveStep();
}
