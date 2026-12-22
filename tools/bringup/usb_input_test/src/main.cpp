// USB HID host bring-up test (go/no-go for the USB-A host port J502). Not the main firmware.
// Everything is shown on the TFT. No serial, UART or USB CDC. See README.md.
#include <Arduino.h>
#include "diag_ui.h"
#include "hid_view.h"
#include "lcd.h"
#include "pins.h"
#include "usb_host.h"

namespace {
enum Screen : uint8_t { SCR_NONE, SCR_STATUS, SCR_LIVE };
Screen g_screen = SCR_NONE;
uint32_t g_lastUi = 0;
}  // namespace

void setup() {
  lcdBegin();
  diagSplash();
  usbHostInit();  // starts the host core; the splash stays for about 2 s while USB already runs
  g_lastUi = millis();
}

void loop() {
  usbHostPoll();  // always first, every iteration
  const uint32_t now = millis();
  if (now - g_lastUi < UI_PERIOD_MS) return;
  g_lastUi = now;
  if (now < 2000) return;  // splash time

  const Screen want = (g_usb.verdict == V_HID_OK) ? SCR_LIVE : SCR_STATUS;
  if (want != g_screen) {
    g_screen = want;
    if (want == SCR_LIVE) hidViewReset();
    else diagReset();
  }
  if (g_screen == SCR_LIVE) hidViewUpdate();
  else diagUpdate();
}
