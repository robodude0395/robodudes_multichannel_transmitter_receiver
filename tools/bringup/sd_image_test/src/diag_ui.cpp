#include "diag_ui.h"
#include <stdarg.h>
#include <stdio.h>
#include "fat_image.h"
#include "lcd.h"
#include "pins.h"

namespace {
uint16_t cGreen() { return lcdRgb(0, 255, 0); }
uint16_t cRed() { return lcdRgb(255, 64, 64); }
uint16_t cYellow() { return lcdRgb(255, 255, 0); }
uint16_t cWhite() { return lcdRgb(255, 255, 255); }
uint16_t cCyan() { return lcdRgb(0, 255, 255); }
uint16_t cGrey() { return lcdRgb(128, 128, 128); }

const int ROW_NOTES = 9;
const int ROW_VERDICT = 14;

void line(int row, uint16_t colour, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
void line(int row, uint16_t colour, const char* fmt, ...) {
  char buf[40];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof buf, fmt, ap);
  va_end(ap);
  lcdLine(row, colour, buf);
}

void drawSd(const Report& r) {
  const SdDiag& d = r.sd;
  if (!r.sdTried) {
    for (int i = 2; i <= 6; i++) line(i, cGrey(), "--");
    return;
  }
  line(2, d.misoIdle == 0xFF ? cGreen() : (d.misoIdle == 0x00 ? cRed() : cYellow()),
       "MISO idle=%02X %s", d.misoIdle,
       d.misoIdle == 0xFF ? "ok" : (d.misoIdle == 0x00 ? "STUCK LOW" : "noisy"));
  line(3, d.cmd0Done ? cGreen() : cRed(), "CMD0  =%02X try %u %s", d.cmd0, (unsigned)d.cmd0Tries,
       d.cmd0Done ? "ok" : (d.cmd0 == 0xFF ? "no reply" : "bad"));
  if (!d.cmd0Done) { for (int i = 4; i <= 6; i++) line(i, cGrey(), "--"); return; }
  line(4, (d.cmd8 == 1 || d.cmd8 == 5) ? cGreen() : cRed(), "CMD8  =%02X echo %03lX %s", d.cmd8,
       (unsigned long)(d.cmd8Echo & 0xFFF), d.cmd8 == 1 ? "v2" : (d.cmd8 == 5 ? "v1/MMC" : "bad"));
  line(5, d.ready ? cGreen() : cRed(), "ACMD41=%02X %lums %s", d.acmd41, (unsigned long)d.acmd41Ms,
       d.ready ? "ready" : "TIMEOUT");
  if (!d.ready) { line(6, cGrey(), "--"); return; }
  if (d.csdOk) {
    line(6, cGreen(), "%s %luMB OCR=%lX", sdTypeText(d.type), (unsigned long)(d.sectors / 2048),
         (unsigned long)d.ocr);
  } else {
    line(6, cYellow(), "%s size? CSD=%02X", sdTypeText(d.type), d.csdToken);
  }
}

void drawFat(const Report& r) {
  if (!r.mountTried) { line(7, cGrey(), "--"); line(8, cGrey(), "--"); return; }
  if (r.mountRes != 0) {
    line(7, cRed(), "MOUNT %s", fresultText(r.mountRes));
    line(8, cGrey(), "--");
    return;
  }
  static const char* const T[] = {"?", "FAT12", "FAT16", "FAT32"};
  line(7, cGreen(), "%s '%s' %luMB", T[r.fatType < 4 ? r.fatType : 0], r.label, (unsigned long)r.volMb);
  if (!r.dirTried) { line(8, cGrey(), "--"); return; }
  if (r.dirRes != 0) { line(8, cRed(), "DIR %s", fresultText(r.dirRes)); return; }
  line(8, r.bmps ? cGreen() : cYellow(), "DIR %lu files, %lu BMP", (unsigned long)r.files,
       (unsigned long)r.bmps);
}

void drawNotes(const Report& r) {
  for (int i = 0; i < REPORT_NOTES; i++) {
    if ((uint32_t)i < r.notesTotal) line(ROW_NOTES + i, cRed(), "%s %s", r.notes[i].name, r.notes[i].reason);
    else lcdLine(ROW_NOTES + i, cGrey(), "");
  }
  if (r.notesTotal > REPORT_NOTES)
    line(ROW_NOTES + REPORT_NOTES - 1, cRed(), "+%lu more failed", (unsigned long)(r.notesTotal - REPORT_NOTES + 1));
}
}  // namespace

const char* uiVerdict(const Report& r, bool& good) {
  good = false;
  if (!r.sdTried) return "STARTING";
  if (!r.sd.cmd0Done) return r.sd.cmd0 == 0xFF ? "SD BUS DEAD (no CMD0 reply)" : "SD BUS BAD CMD0 REPLY";
  if (!r.sdOk) return r.sd.ready ? "SD INIT FAILED (block len)" : "SD INIT FAILED (ACMD41)";
  if (!r.mountTried) return "MOUNTING";
  if (r.mountRes != 0) return "SD OK, NO FAT";
  if (r.dirRes != 0) return "FAT OK, DIR ERROR";
  if (r.shown) { good = true; return "IMAGE SHOWN"; }
  if (r.bmps == 0) return "FAT OK, NO IMAGE FILES";
  return "FAT OK, IMAGE BAD";
}

void uiSplash() {
  lcdFill(lcdRgb(0, 0, 0));
  lcdLine(0, cCyan(), "SD IMAGE TEST");
  lcdLine(2, cWhite(), "LCD SPI2 init done");
  lcdLine(3, cWhite(), "Boxes must read R, G, B:");
  const int w = 40, y = 40, h = 40;
  const uint16_t cols[3] = {lcdRgb(255, 0, 0), lcdRgb(0, 255, 0), lcdRgb(0, 0, 255)};
  uint16_t px[40];
  for (int c = 0; c < 3; c++) {
    for (int i = 0; i < w; i++) px[i] = cols[c];
    for (int j = 0; j < h; j++) lcdPixelRow(10 + c * 50, y + j, w, px);
  }
  lcdLine(11, cYellow(), "Swapped? set LCD_SWAP_RB");
  lcdLine(12, cYellow(), "in include/pins.h");
}

void uiDraw(const Report& r) {
  line(0, cCyan(), "SD IMAGE TEST  try %lu", (unsigned long)r.attempt);
  line(1, cGreen(), "LCD   ok %dx%d rot %d", LCD_W, LCD_H, LCD_ROTATION);
  drawSd(r);
  drawFat(r);
  drawNotes(r);
  lcdLine(13, cGrey(), "");
  bool good;
  const char* v = uiVerdict(r, good);
  line(ROW_VERDICT, good ? cGreen() : (r.sdTried && r.mountTried && r.mountRes == 0 ? cYellow() : cRed()), "%s", v);
}
