#include "hid_report.h"
#include <string.h>

void hidLiveClear(HidLive& live) { memset(&live, 0, sizeof live); }

bool hidExtract(const uint8_t* data, uint16_t len, uint16_t bitOffset, uint8_t bitSize,
                bool isSigned, int32_t& out) {
  if (bitSize == 0 || bitSize > 32) return false;
  if ((uint32_t)bitOffset + bitSize > (uint32_t)len * 8) return false;
  uint32_t v = 0;
  for (uint8_t b = 0; b < bitSize; b++) {
    const uint32_t bit = (uint32_t)bitOffset + b;
    v |= (uint32_t)((data[bit >> 3] >> (bit & 7)) & 1) << b;
  }
  if (isSigned && bitSize < 32 && (v & (1UL << (bitSize - 1)))) v |= ~0UL << bitSize;
  out = (int32_t)v;
  return true;
}

bool hidDecode(const HidDesc& d, HidLive& live, const uint8_t* report, uint16_t len) {
  if (len == 0) return false;
  uint8_t id = 0;
  const uint8_t* data = report;
  uint16_t dlen = len;
  if (d.usesIds) {
    // Normally the first byte is the report ID. One tolerated exception: a descriptor with a
    // single report ID whose reports arrive exactly as long as the data without the ID byte
    // (a device that leaves the ID out). The length decides, not the first byte.
    const bool bare = d.nReports == 1 && len == (uint16_t)((d.reports[0].bits + 7) / 8);
    if (bare) {
      id = d.reports[0].id;
    } else {
      id = report[0];
      data = report + 1;
      dlen = (uint16_t)(len - 1);
    }
  }
  bool known = false;
  for (int r = 0; r < d.nReports; r++)
    if (d.reports[r].id == id) known = true;
  if (!known) return false;
  for (int i = 0; i < d.nFields; i++) {
    const HidField& f = d.fields[i];
    if (f.reportId != id) continue;
    int32_t v;
    if (!hidExtract(data, dlen, f.bitOffset, f.bitSize, (f.flags & HF_SIGNED) != 0, v)) continue;
    if (f.kind == HK_REL) {
      live.relLast[i] = v;
      live.relSum[i] += v;
    } else {
      live.val[i] = v;
    }
  }
  live.reports++;
  live.any = true;
  return true;
}

int hidPercent(int32_t value, int32_t logMin, int32_t logMax) {
  if (logMax <= logMin) return 0;
  if (value < logMin) value = logMin;
  if (value > logMax) value = logMax;
  const int64_t num = ((int64_t)value - logMin) * 200;
  const int64_t den = (int64_t)logMax - logMin;
  return (int)(num / den) - 100;
}

int hidHatDir(const HidField& f, int32_t value) {
  if (value < f.logMin || value > f.logMax) return -1;
  const int32_t n = f.logMax - f.logMin + 1;
  const int32_t v = value - f.logMin;
  if (n == 8) return (int)v;
  if (n == 4) return (int)(v * 2);
  if (n > 8) return (int)(v * 8 / n);
  return -1;
}

int hidPressedKeys(const HidDesc& d, const HidLive& live, uint16_t* out, int maxOut) {
  int n = 0;
  for (int i = 0; i < d.nFields && n < maxOut; i++) {
    const HidField& f = d.fields[i];
    if (f.kind == HK_KEY) {
      if (live.val[i] != 0) out[n++] = f.usage;
    } else if (f.kind == HK_KEYARR) {
      const int32_t v = live.val[i];
      if (v > 3 && v < 0x10000) out[n++] = (uint16_t)v;
    }
  }
  return n;
}
