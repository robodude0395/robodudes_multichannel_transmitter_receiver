#include "fat_image.h"
#include <string.h>
#include "ff.h"
#include "bmp.h"
#include "scaler.h"
#include "lcd.h"
#include "pins.h"

static FATFS fs;
static FIL file;
static ScaleScratch scratch;

// BMP bytes read from an open FatFs file.
class FatSource : public ByteSource {
 public:
  bool read(uint32_t offset, uint8_t* dst, uint32_t count) override {
    if (f_tell(&file) != offset && f_lseek(&file, offset) != FR_OK) return false;
    UINT got = 0;
    return f_read(&file, dst, count, &got) == FR_OK && got == count;
  }
  uint32_t size() const override { return f_size(&file); }
};

const char* fresultText(int res) {
  static const char* const T[] = {
    "FR_OK", "FR_DISK_ERR", "FR_INT_ERR", "FR_NOT_READY", "FR_NO_FILE", "FR_NO_PATH",
    "FR_INVALID_NAME", "FR_DENIED", "FR_EXIST", "FR_INVALID_OBJECT", "FR_WRITE_PROTECTED",
    "FR_INVALID_DRIVE", "FR_NOT_ENABLED", "FR_NO_FILESYSTEM", "FR_MKFS_ABORTED", "FR_TIMEOUT",
    "FR_LOCKED", "FR_NOT_ENOUGH_CORE", "FR_TOO_MANY_OPEN_FILES", "FR_INVALID_PARAMETER"};
  return (res >= 0 && res < (int)(sizeof T / sizeof T[0])) ? T[res] : "FR_?";
}

static bool hasBmpExt(const char* name) {
  const char* dot = strrchr(name, '.');
  return dot && (dot[1] | 0x20) == 'b' && (dot[2] | 0x20) == 'm' && (dot[3] | 0x20) == 'p' && !dot[4];
}

static bool wanted(const FILINFO& fno) { return !(fno.fattrib & (AM_DIR | AM_HID | AM_SYS)); }

static void addNote(Report& r, const char* name, const char* reason) {
  if (r.notesTotal < REPORT_NOTES) {
    FileNote& n = r.notes[r.notesTotal];
    strncpy(n.name, name, sizeof n.name - 1);
    strncpy(n.reason, reason, sizeof n.reason - 1);
  }
  r.notesTotal++;
}

static void readVolumeInfo(Report& r) {
  r.fatType = fs.fs_type;
  f_getlabel("", r.label, nullptr);
  r.volMb = (uint32_t)(((uint64_t)(fs.n_fatent - 2) * fs.csize) / 2048);
}

// Streams the scaled image to the LCD row by row. Returns a failure reason or nullptr.
static const char* drawImage(const char* name) {
  if (f_open(&file, name, FA_READ) != FR_OK) return "open failed";
  FatSource src;
  BmpInfo info;
  const BmpStatus st = bmpParse(src, IMAGE_MAX_DIM, info);
  if (st != BmpStatus::Ok) { f_close(&file); return bmpStatusText(st); }
  const ScalePlan plan = scalePlan(info.width, info.height, LCD_W, LCD_H, IMAGE_STRETCH_TO_FILL);
  BmpRowReader reader(src, info);
  uint16_t row[SCALER_MAX_W];
  lcdFill(lcdRgb(0, 0, 0));
  const char* err = nullptr;
  for (uint32_t dy = 0; dy < plan.dstH; dy++) {
    if (!scaleRow(reader, plan, dy, LCD_SWAP_RB, scratch, row)) { err = "read error"; break; }
    lcdPixelRow(plan.xOff, plan.yOff + dy, plan.dstW, row);
  }
  f_close(&file);
  return err;
}

static void tryFiles(Report& r, void (*progress)(const Report&)) {
  DIR dir;
  FILINFO fno;
  if (f_opendir(&dir, "/") != FR_OK) return;
  while (!r.shown && f_readdir(&dir, &fno) == FR_OK && fno.fname[0]) {
    if (!wanted(fno) || !hasBmpExt(fno.fname)) continue;
    const char* err = drawImage(fno.fname);
    if (!err) {
      r.shown = true;
      strncpy(r.shownName, fno.fname, sizeof r.shownName - 1);
    } else {
      addNote(r, fno.fname, err);
      progress(r);
    }
  }
  f_closedir(&dir);
}

static void scanRoot(Report& r) {
  DIR dir;
  FILINFO fno;
  r.dirTried = true;
  r.dirRes = f_opendir(&dir, "/");
  if (r.dirRes != FR_OK) return;
  while (f_readdir(&dir, &fno) == FR_OK && fno.fname[0]) {
    if (!wanted(fno)) continue;
    r.files++;
    if (hasBmpExt(fno.fname)) r.bmps++;
  }
  f_closedir(&dir);
}

void fatShowFirstImage(Report& r, void (*progress)(const Report&)) {
  f_mount(nullptr, "", 0);
  r.mountTried = true;
  r.mountRes = f_mount(&fs, "", 1);
  if (r.mountRes == FR_OK) readVolumeInfo(r);
  progress(r);
  if (r.mountRes != FR_OK) return;
  scanRoot(r);
  progress(r);
  if (r.dirRes != FR_OK || r.bmps == 0) return;
  tryFiles(r, progress);
}
