#include "hid_view.h"
#include <stdio.h>
#include <string.h>
#include "hid_names.h"
#include "hid_report.h"
#include "lcd.h"
#include "ui_colors.h"
#include "usb_host.h"

namespace {

// ---- layout (pixels) -------------------------------------------------------
const int ROW_H = 8;
const int Y_HEADER = 0;
const int Y_SUMMARY = 8;
const int Y_ROWS = 16;          // up to 8 rows of 8 px: 16..79
const int MAX_ROWS = 8;
const int Y_HAT = 80;
const int Y_GRID = 88;          // two rows of 16 boxes, 10 px pitch (x), 9 px pitch (y): 88..104
const int GRID_DY = 9;
const int Y_DIAG1 = 105;        // static facts: speed, endpoint, SET_IDLE, mode
const int Y_DIAG2 = 113;        // counters: arms, polls, xfer result, HCINT flags
const int Y_LIST = 121;         // report counter and raw bytes
const int BOX = 8;
const int BAR_X = 20, BAR_W = 70, BAR_H = 7;
const int TXT_X = 92;
const int COLS = 26;
const uint32_t SLOT_ROTATE_MS = 3000;
const uint32_t BUDGET_US = 6000;  // LCD time per UI tick

enum Widget { W_HEADER, W_SUMMARY, W_ROW0, W_HAT = W_ROW0 + MAX_ROWS, W_GRID, W_DIAG1, W_DIAG2, W_LIST, W_COUNT };

struct Cache {
  char header[COLS + 1];
  char summary[COLS + 1];
  char hat[COLS + 1];
  char list[COLS + 1];
  char diag1[COLS + 1];
  char diag2[COLS + 1];
  char rowTxt[MAX_ROWS][COLS + 1];
  int rowFill[MAX_ROWS];
  uint32_t buttons;
  bool buttonsValid;
  uint8_t buttonsShown;
};

Cache c;
bool g_needClear = true;
int g_slot = -1;
uint32_t g_slotSince = 0;
int g_cursor = 0;
uint32_t g_rateMs = 0;
uint32_t g_rateLast = 0;
uint32_t g_rate = 0;
int g_rateSlot = -1;

// ---- per-update model --------------------------------------------------------
struct Model {
  const HidSlot* s;
  int nShown;                       // slots with something to show
  int nth;                          // position of the active slot among them
  int rowField[MAX_ROWS];           // field index per row, -1 none
  int rows;
  bool keyMode;
  char keyLines[MAX_ROWS][COLS + 1];
  uint32_t buttons;
  uint8_t nButtons;
  int hatDir[2];
  int nHats;
  bool rawMode;                     // no known fields: show raw bytes
};
Model m;

bool slotUsable(const HidSlot& s) { return s.active && s.parse == HP_OK && s.desc.nFields > 0; }

int pickSlot(uint32_t now) {
  int usable[USB_MAX_HID], n = 0;
  for (int i = 0; i < USB_MAX_HID; i++)
    if (slotUsable(g_usb.slots[i])) usable[n++] = i;
  m.nShown = n;
  if (n == 0) {
    for (int i = 0; i < USB_MAX_HID; i++)
      if (g_usb.slots[i].active) return i;  // raw mode on the first HID interface
    return -1;
  }
  // Rotate between usable interfaces every few seconds.
  int cur = -1;
  for (int k = 0; k < n; k++)
    if (usable[k] == g_slot) cur = k;
  if (cur < 0) { cur = 0; g_slotSince = now; }
  else if (n > 1 && now - g_slotSince >= SLOT_ROTATE_MS) { cur = (cur + 1) % n; g_slotSince = now; }
  m.nth = cur;
  return usable[cur];
}

void buildModel(uint32_t now) {
  const int slot = pickSlot(now);
  if (slot != g_slot) { g_slot = slot; g_needClear = true; }
  m.s = slot >= 0 ? &g_usb.slots[slot] : nullptr;
  m.rows = 0;
  m.keyMode = false;
  m.buttons = 0;
  m.nButtons = 0;
  m.nHats = 0;
  m.rawMode = (m.s == nullptr) || !slotUsable(*m.s);
  for (int i = 0; i < MAX_ROWS; i++) { m.rowField[i] = -1; m.keyLines[i][0] = 0; }
  if (m.rawMode) return;
  const HidDesc& d = m.s->desc;
  const HidLive& live = m.s->live;
  for (int i = 0; i < d.nFields; i++) {
    const HidField& f = d.fields[i];
    if (f.kind == HK_AXIS && m.rows < MAX_ROWS) m.rowField[m.rows++] = i;
  }
  for (int i = 0; i < d.nFields; i++) {
    const HidField& f = d.fields[i];
    if (f.kind == HK_REL && m.rows < MAX_ROWS) m.rowField[m.rows++] = i;
    if (f.kind == HK_HAT && m.nHats < 2) m.hatDir[m.nHats++] = hidHatDir(f, live.val[i]);
    if (f.kind == HK_BUTTON && f.idx < HID_MAX_BUTTONS_SHOWN && live.val[i] != 0) m.buttons |= 1UL << f.idx;
  }
  m.nButtons = d.nButtons > HID_MAX_BUTTONS_SHOWN ? HID_MAX_BUTTONS_SHOWN : d.nButtons;
  if (m.rows == 0 && d.nKeys > 0) {
    m.keyMode = true;
    uint16_t keys[16];
    const int n = hidPressedKeys(d, live, keys, 16);
    int line = 0, col = 0;
    for (int k = 0; k < n && line < MAX_ROWS; k++) {
      char nb[8];
      const char* name = hidKeyName(keys[k], nb);
      const int len = (int)strlen(name);
      if (col > 0 && col + 1 + len > COLS) { line++; col = 0; if (line >= MAX_ROWS) break; }
      if (col > 0) m.keyLines[line][col++] = ' ';
      for (int j = 0; j < len && col < COLS; j++) m.keyLines[line][col++] = name[j];
      m.keyLines[line][col] = 0;
    }
  }
}

// ---- drawing helpers -------------------------------------------------------
void drawText(int x, int y, uint16_t fg, const char* s, char* cache) {
  if (strcmp(s, cache) == 0) return;
  // Pad to the cached width so shorter text overwrites the old one.
  char buf[COLS + 1];
  int n = (int)strlen(s);
  int w = n > (int)strlen(cache) ? n : (int)strlen(cache);
  if (w > COLS) w = COLS;
  int i = 0;
  for (; i < n && i < w; i++) buf[i] = s[i];
  for (; i < w; i++) buf[i] = ' ';
  buf[w] = 0;
  lcdText(x, y, fg, cBlack(), buf);
  strncpy(cache, s, COLS);
  cache[COLS] = 0;
}

void drawHeader() {
  char buf[40];
  const char* p = g_usb.prod[0] ? g_usb.prod : "";
  snprintf(buf, sizeof buf, "%04X:%04X %s", (unsigned)g_usb.vid, (unsigned)g_usb.pid, p);
  drawText(0, Y_HEADER, cCyan(), buf, c.header);
}

void drawSummary() {
  char buf[40];
  if (m.rawMode) {
    snprintf(buf, sizeof buf, "HID OK, no known inputs");
  } else {
    const HidDesc& d = m.s->desc;
    snprintf(buf, sizeof buf, "HID OK i%d/%d %uax %ub %4lu/s", m.nth + 1, m.nShown, (unsigned)d.nAxes,
             (unsigned)d.nButtons, (unsigned long)g_rate);
  }
  drawText(0, Y_SUMMARY, cGreen(), buf, c.summary);
}

void drawRow(int r) {
  const int y = Y_ROWS + r * ROW_H;
  if (m.rawMode) {
    if (r == 0) drawText(0, y, cYellow(), "Raw report bytes:", c.rowTxt[0]);
    else if (r == 1 && m.s) {
      char buf[40] = "";
      int o = 0;
      for (int i = 0; i < m.s->rawLen && o < COLS - 2; i++) o += snprintf(buf + o, sizeof buf - o, "%02X ", m.s->raw[i]);
      drawText(0, y, cWhite(), buf, c.rowTxt[1]);
    } else if (r >= 2) c.rowTxt[r][0] = 0;
    return;
  }
  if (m.keyMode) {
    if (r == 0 && m.keyLines[0][0] == 0) drawText(0, y, cGrey(), "keys: (none pressed)", c.rowTxt[0]);
    else drawText(0, y, cWhite(), m.keyLines[r], c.rowTxt[r]);
    return;
  }
  if (r >= m.rows) { drawText(0, y, cWhite(), "", c.rowTxt[r]); return; }
  const HidDesc& d = m.s->desc;
  const HidField& f = d.fields[m.rowField[r]];
  const int fi = m.rowField[r];
  char lb[6];
  const char* label = hidAxisLabel(f.usagePage, f.usage, lb);
  if (f.kind == HK_REL) {
    // Relative axis: running sum and last delta, no bar.
    char buf[40];
    snprintf(buf, sizeof buf, "%-3s sum%7ld d%5ld", label, (long)m.s->live.relSum[fi],
             (long)m.s->live.relLast[fi]);
    drawText(0, y, cWhite(), buf, c.rowTxt[r]);
    return;
  }
  const int32_t v = m.s->live.val[fi];
  const int pct = hidPercent(v, f.logMin, f.logMax);
  int fill;  // encoded: bar state, so an unchanged bar is not redrawn
  const bool centred = f.logMin < 0;
  if (centred) fill = pct;                         // -100..100
  else fill = (pct + 100) / 2;                     // 0..100
  char txt[16];
  snprintf(txt, sizeof txt, "%6ld%4d%%", (long)v, pct);
  const bool first = c.rowFill[r] == -1000;
  if (first) {
    lcdText(0, y, cWhite(), cBlack(), label);
    c.rowTxt[r][0] = 0;
  }
  if (first || c.rowFill[r] != fill) {
    const int inner = BAR_W - 2;
    lcdFillRect(BAR_X, y, BAR_W, BAR_H, cDark());
    if (centred) {
      const int half = inner / 2;
      const int len = (pct < 0 ? -pct : pct) * half / 100;
      if (pct >= 0) lcdFillRect(BAR_X + 1 + half, y + 1, len, BAR_H - 2, cGreen());
      else lcdFillRect(BAR_X + 1 + half - len, y + 1, len, BAR_H - 2, cGreen());
      lcdFillRect(BAR_X + BAR_W / 2, y, 1, BAR_H, cGrey());
    } else {
      lcdFillRect(BAR_X + 1, y + 1, fill * inner / 100, BAR_H - 2, cGreen());
    }
    c.rowFill[r] = fill;
  }
  drawText(TXT_X, y, cWhite(), txt, c.rowTxt[r]);
}

void drawHat() {
  char buf[40] = "";
  if (!m.rawMode) {
    int o = 0;
    for (int i = 0; i < m.nHats; i++) o += snprintf(buf + o, sizeof buf - o, "Hat%d %-2s ", i + 1, hidHatName(m.hatDir[i]));
    const HidDesc& d = m.s->desc;
    if (d.axesTruncated) o += snprintf(buf + o, sizeof buf - o, "AX>8 ");
    if (d.buttonsTruncated) o += snprintf(buf + o, sizeof buf - o, "BTN>32 ");
    if (d.fieldsTruncated) o += snprintf(buf + o, sizeof buf - o, "FLD>64 ");
    if (d.reportsTruncated) o += snprintf(buf + o, sizeof buf - o, "RPT>8 ");
  }
  drawText(0, Y_HAT, cYellow(), buf, c.hat);
}

char glyph(int n) { return n < 9 ? (char)('1' + n) : (char)('A' + (n - 9)); }

void drawGrid() {
  const int n = m.rawMode ? 0 : m.nButtons;
  if (c.buttonsValid && c.buttons == m.buttons && c.buttonsShown == n) return;
  for (int i = 0; i < 32; i++) {
    const bool was = c.buttonsValid && (c.buttons >> i & 1) && i < c.buttonsShown;
    const bool now = i < n && (m.buttons >> i & 1);
    const bool wasShown = c.buttonsValid && i < c.buttonsShown;
    const bool nowShown = i < n;
    if (c.buttonsValid && was == now && wasShown == nowShown) continue;
    const int x = (i % 16) * 10, y = Y_GRID + (i / 16) * GRID_DY;
    if (!nowShown) {
      lcdFillRect(x, y, BOX, BOX, cBlack());
    } else if (now) {
      lcdFillRect(x, y, BOX, BOX, cGreen());
      char g[2] = {glyph(i), 0};
      lcdText(x + 2, y + 1, cBlack(), cGreen(), g);
    } else {
      lcdFillRect(x, y, BOX, BOX, cBlack());
      lcdRect(x, y, BOX, BOX, cDark());
      char g[2] = {glyph(i), 0};
      lcdText(x + 2, y + 1, cGrey(), cBlack(), g);
    }
  }
  c.buttons = m.buttons;
  c.buttonsShown = (uint8_t)n;
  c.buttonsValid = true;
}

// Diagnostics line (bottom row), 26 columns: "RRRRR LL A HHHHHHHHHHHHHHHH"
// reports received since attach (mod 100000), last report length in bytes, receive-arm result
// (+ OK, ! FAIL, ? never tried), first 8 bytes of the last raw report in hex.
void drawList() {
  char buf[40] = "";
  uint16_t col = cGrey();
  if (m.s) {
    const HidSlot& s = *m.s;
    char hex[17];
    for (int i = 0; i < 8; i++) snprintf(hex + i * 2, 3, "%02X", i < s.rawLen ? s.raw[i] : 0);
    const char arm = s.armState == 1 ? '+' : (s.armState == 2 ? '!' : '?');
    snprintf(buf, sizeof buf, "%5lu %2u%c %s", (unsigned long)(s.rxCount % 100000UL),
             (unsigned)(s.lastLen > 99 ? 99 : s.lastLen), arm, hex);
    col = s.armState == 2 ? cRed() : cGrey();
  }
  drawText(0, Y_LIST, col, buf, c.list);
}
// Diagnostics line 1 (static facts), 26 columns:
// "LS 81 M8 B10 0.0 SI+ POLL": port speed, interrupt IN endpoint address (hex), wMaxPacketSize,
// bInterval (ms), interface subclass.protocol, SET_IDLE result (+ OK, ! failed or stalled, ? not done),
// mode INT or POLL.
void drawDiag1() {
  char buf[COLS + 1] = "";
  uint16_t col = cGrey();
  if (m.s) {
    const HidSlot& s = *m.s;
    const char si = s.siState == 2 ? '+' : (s.siState == 3 ? '!' : '?');
    char ep[4];
    if (s.epIn) snprintf(ep, sizeof ep, "%02X", (unsigned)s.epIn);
    else strcpy(ep, "--");
    snprintf(buf, sizeof buf, "%s %s M%u B%u %u.%u SI%c %s", g_usb.speed == 1 ? "LS" : (g_usb.speed == 0 ? "FS" : "??"),
             ep, (unsigned)s.epMps, (unsigned)s.epInterval, (unsigned)s.itfSub, (unsigned)s.itfProto, si,
             (s.pollMode && !s.intEver) ? "POLL" : "INT");
    col = (s.pollMode && !s.intEver) ? cYellow() : cGrey();
  }
  drawText(0, Y_DIAG1, col, buf, c.diag1);
}
unsigned sat999(uint32_t v) { return v > 999 ? 999u : (unsigned)v; }
// Diagnostics line 2 (counters), 26 columns: "A12/0 r1 xS P4/0 XHNA"
// A = tuh_hid_receive_report calls / failures, r = its last return value (1 true, 0 false, - never),
// x = last non-control transfer result (S success, F failed, T stalled, O timeout, - none yet),
// P = polled GET_REPORT ok / failed, then sticky host channel flags seen on the interrupt channel:
// X transfer complete, H halted, S stall, N NAK, A ACK, Y NYET, T transaction error, B babble,
// F frame overrun, D data toggle error.
void drawDiag2() {
  char buf[COLS + 1] = "";
  uint16_t col = cGrey();
  if (m.s) {
    const HidSlot& s = *m.s;
    const char rv = s.recvRv == 1 ? '1' : (s.recvRv == 0 ? '0' : '-');
    const uint8_t xr = usbDbgXres();
    const char xc = xr == 0 ? 'S' : xr == 1 ? 'F' : xr == 2 ? 'T' : xr == 3 ? 'O' : '-';
    const uint32_t h = usbDbgHcint();
    static const struct { uint8_t bit; char ch; } flags[] = {{0, 'X'}, {1, 'H'}, {3, 'S'}, {4, 'N'}, {5, 'A'},
                                                             {6, 'Y'}, {7, 'T'}, {8, 'B'}, {9, 'F'}, {10, 'D'}};
    char hc[12];
    int n = 0;
    for (unsigned k = 0; k < sizeof flags / sizeof flags[0]; k++)
      if (h >> flags[k].bit & 1) hc[n++] = flags[k].ch;
    hc[n] = 0;
    snprintf(buf, sizeof buf, "A%u/%u r%c x%c P%u/%u %s", sat999(s.armTries), sat999(s.armFails), rv, xc,
             sat999(s.pollOk), sat999(s.pollFail), hc);
    col = (s.armFails > 0 || s.pollFail > 0 || xr == 1 || xr == 2) ? cRed() : cGrey();
  }
  drawText(0, Y_DIAG2, col, buf, c.diag2);
}
void resetCache() {
  memset(&c, 0, sizeof c);
  for (int i = 0; i < MAX_ROWS; i++) c.rowFill[i] = -1000;
}

void updateRate(uint32_t now) {
  if (g_rateSlot != g_slot) { g_rateSlot = g_slot; g_rateMs = now; g_rateLast = m.s ? m.s->live.reports : 0; g_rate = 0; }
  if (now - g_rateMs >= 1000 && m.s) {
    g_rate = (uint32_t)((uint64_t)(m.s->live.reports - g_rateLast) * 1000 / (now - g_rateMs));
    g_rateLast = m.s->live.reports;
    g_rateMs = now;
  }
}

}  // namespace

void hidViewReset() {
  g_needClear = true;
  g_slot = -2;  // force a slot change on the next update
}

void hidViewUpdate() {
  const uint32_t now = millis();
  buildModel(now);
  updateRate(now);
  if (g_needClear) {
    lcdFill(cBlack());
    resetCache();
    g_needClear = false;
    g_cursor = 0;
  }
  const uint32_t t0 = micros();
  for (int k = 0; k < W_COUNT; k++) {
    const int w = (g_cursor + k) % W_COUNT;
    if (w == W_HEADER) drawHeader();
    else if (w == W_SUMMARY) drawSummary();
    else if (w >= W_ROW0 && w < W_HAT) drawRow(w - W_ROW0);
    else if (w == W_HAT) drawHat();
    else if (w == W_GRID) drawGrid();
    else if (w == W_DIAG1) drawDiag1();
    else if (w == W_DIAG2) drawDiag2();
    else if (w == W_LIST) drawList();
    if (micros() - t0 > BUDGET_US) { g_cursor = (w + 1) % W_COUNT; return; }
  }
  g_cursor = 0;
}
