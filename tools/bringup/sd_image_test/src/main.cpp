// Phase 0 bring-up: show the first valid BMP from the SD card on the ST7735 and
// report on the screen whether the SD module and the screen work.
// No serial, UART or USB output. Flash over SWD. See README.md.
#include <Arduino.h>
#include <string.h>
#include "diag_ui.h"
#include "fat_image.h"
#include "lcd.h"
#include "pins.h"
#include "sd_card.h"

static Report rep;

static void progress(const Report& r) { uiDraw(r); }

static void runOnce(uint32_t attempt) {
  memset(&rep, 0, sizeof rep);
  rep.attempt = attempt;
  uiDraw(rep);
  rep.sdTried = true;
  rep.sdOk = sdInit(rep.sd);
  uiDraw(rep);
  if (rep.sdOk) fatShowFirstImage(rep, progress);
  if (!rep.shown) uiDraw(rep);
}

void setup() {
  lcdBegin();
  sdAttach(lcdBus());
  uiSplash();
  delay(2000);
  lcdFill(lcdRgb(0, 0, 0));
}

void loop() {
  static uint32_t attempt = 0;
  if (rep.shown) { delay(1000); return; }  // image stays on screen
  runOnce(++attempt);
  if (!rep.shown) delay(RETRY_PERIOD_MS);
}
