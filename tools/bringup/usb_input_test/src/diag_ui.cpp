#include "diag_ui.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "hid_parser.h"
#include "lcd.h"
#include "ui_colors.h"
#include "usb_host.h"

namespace {

const int ROWS = 16;
const int COLS = 26;

char g_text[ROWS][COLS + 1];
uint16_t g_col[ROWS];
char g_drawn[ROWS][COLS + 1];
uint16_t g_drawnCol[ROWS];
bool g_valid = false;
int g_next = 0;

void put(int row, uint16_t colour, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
void put(int row, uint16_t colour, const char* fmt, ...) {
  char buf[48];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof buf, fmt, ap);
  va_end(ap);
  strncpy(g_text[row], buf, COLS);
  g_text[row][COLS] = 0;
  g_col[row] = colour;
}

const char* failStep(uint8_t stage) {
  switch (stage) {
    case STAGE_ATTACHED: return "DEVICE DESC";
    case STAGE_DEVDESC: return "CONFIG DESC";
    case STAGE_CFGDESC: return "SET CONFIG";
    case STAGE_MOUNTED: return "HID MOUNT";
  }
  return "ATTACH";
}

// Interface classes, e.g. "HID HID VEND 5D/01".
void classList(char* out, size_t n) {
  out[0] = 0;
  size_t o = 0;
  for (int i = 0; i < g_usb.cls.n && o + 6 < n; i++) {
    char nb[4];
    const UsbIface& f = g_usb.cls.ifs[i];
    o += snprintf(out + o, n - o, "%s ", usbClassName(f.cls, nb));
  }
  if (g_usb.cls.truncated && o + 2 < n) snprintf(out + o, n - o, "+");
}

void compose() {
  for (int i = 0; i < ROWS; i++) { g_text[i][0] = 0; g_col[i] = cGrey(); }
  put(0, cCyan(), "USB HID HOST TEST (J502)");
  put(1, g_usb.coreInit ? cGreen() : cRed(), "USB core: %s", g_usb.coreInit ? "init ok" : "INIT FAILED");
  put(2, cYellow(), "VBUS: always-on 5V (assumed)");
  if (g_usb.stage == STAGE_NO_DEVICE) {
    put(3, cYellow(), "Attach: none");
    put(14, cYellow(), "NO DEVICE");
    put(15, cGrey(), "Plug a pad into J502");
    return;
  }
  put(3, cGreen(), "Attach: yes");
  const bool failed = g_usb.verdict == V_ENUM_FAIL;
  put(4, g_usb.stage >= STAGE_DEVDESC ? cGreen() : (failed ? cRed() : cYellow()), "Enum: %s%s",
      usbStageText(g_usb.stage), g_usb.stage < STAGE_MOUNTED && !failed ? " ..." : "");
  if (g_usb.stage >= STAGE_MOUNTED)
    put(5, cGreen(), "Addr %u  %s", (unsigned)g_usb.addr, usbSpeedText(g_usb.speed));
  if (g_usb.haveDev) {
    put(6, cWhite(), "VID:PID %04X:%04X", (unsigned)g_usb.vid, (unsigned)g_usb.pid);
    if (g_usb.vid == 0x054C) put(7, cCyan(), "SONY (generic HID path)");
  }
  if (g_usb.stage >= STAGE_MOUNTED) {
    put(8, cWhite(), "Mfr: %s", g_usb.mfr);
    put(9, cWhite(), "Prod: %s", g_usb.prod);
  }
  if (g_usb.haveCls) {
    char cl[40];
    classList(cl, sizeof cl);
    if (g_usb.clsBad) put(10, cRed(), "Config desc malformed");
    else put(10, cWhite(), "Class: %s", cl);
    if (g_usb.cls.xbox360) put(11, cYellow(), "XBOX360 (needs 5b driver)");
    else if (g_usb.cls.xboxOne) put(11, cYellow(), "XBOX ONE GIP (needs 5b drv)");
    else if (g_usb.cls.hub) put(11, cYellow(), "HUB (not supported)");
  }
  switch (g_usb.verdict) {
    case V_ENUMERATING:
      put(14, cYellow(), "ENUMERATING...");
      break;
    case V_ENUM_FAIL:
      put(14, cRed(), "ENUM FAIL %s", failStep(g_usb.failStage));
      put(15, cGrey(), "Replug the device");
      break;
    case V_NOT_HID:
      put(14, cYellow(), "DEVICE OK, NOT HID");
      put(15, cYellow(), "unsupported");
      break;
    case V_PARSE_FAIL: {
      put(14, cRed(), "HID REPORT DESC PARSE FAIL");
      for (int i = 0; i < USB_MAX_HID; i++) {
        if (!g_usb.slots[i].active) continue;
        if (g_usb.slots[i].tooBig) put(12, cRed(), "HID DESC TOO BIG (>%d B)", HID_MAX_DESC_BYTES);
        else put(12, cRed(), "i%d: %s (%u B)", i, hidParseText(g_usb.slots[i].parse), (unsigned)g_usb.slots[i].descLen);
        break;
      }
      break;
    }
    default:
      break;
  }
}

}  // namespace

void diagSplash() {
  lcdFill(cBlack());
  lcdLine(0, cCyan(), "USB HID HOST TEST");
  lcdLine(1, cGrey(), "Go/no-go for USB-A port J502");
  lcdLine(3, cRed(), "Do NOT plug the Black Pill");
  lcdLine(4, cRed(), "USB-C while testing.");
  lcdLine(5, cGrey(), "Flash with ST-Link (SWD).");
  lcdLine(7, cYellow(), "VBUS assumed always on (5V)");
  lcdLine(8, cGrey(), "No VBUS sense, forced host");
  lcdLine(10, cGrey(), "Plug a pad or keyboard...");
}

void diagReset() {
  g_valid = false;
  g_next = 0;
}

void diagUpdate() {
  if (!g_valid) {
    lcdFill(cBlack());
    memset(g_drawn, 0, sizeof g_drawn);
    for (int i = 0; i < ROWS; i++) g_drawnCol[i] = 0;
    g_valid = true;
  }
  compose();
  // Draw at most one changed row per call: a row costs a few ms of SPI time.
  for (int k = 0; k < ROWS; k++) {
    const int r = (g_next + k) % ROWS;
    if (strcmp(g_text[r], g_drawn[r]) != 0 || g_col[r] != g_drawnCol[r]) {
      lcdLine(r, g_col[r], g_text[r]);
      strcpy(g_drawn[r], g_text[r]);
      g_drawnCol[r] = g_col[r];
      g_next = (r + 1) % ROWS;
      return;
    }
  }
}
