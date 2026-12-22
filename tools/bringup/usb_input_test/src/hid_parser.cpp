#include "hid_parser.h"
#include <string.h>

namespace {

const int MAX_USAGES = 16;
const int STACK_DEPTH = 4;

struct Globals {
  uint16_t usagePage;
  int32_t logMin, logMax;
  uint32_t rawMax;      // logical maximum as unsigned, for the "0..-1" quirk
  uint8_t sizeBits;
  uint8_t count;
  uint8_t reportId;
};

struct Locals {
  uint16_t usages[MAX_USAGES];
  uint16_t pages[MAX_USAGES];  // page carried by extended (32 bit) usages, 0 = use global
  uint8_t nUsages;
  bool hasRange;
  uint16_t usageMin, usageMax;
};

uint32_t readUnsigned(const uint8_t* p, int size) {
  uint32_t v = 0;
  for (int i = 0; i < size; i++) v |= (uint32_t)p[i] << (8 * i);
  return v;
}

int32_t readSigned(const uint8_t* p, int size) {
  uint32_t v = readUnsigned(p, size);
  if (size == 1) return (int8_t)v;
  if (size == 2) return (int16_t)v;
  return (int32_t)v;
}

int findReport(HidDesc& d, uint8_t id) {
  for (int i = 0; i < d.nReports; i++)
    if (d.reports[i].id == id) return i;
  if (d.nReports >= HID_MAX_REPORTS) { d.reportsTruncated = true; return -1; }
  d.reports[d.nReports].id = id;
  d.reports[d.nReports].bits = 0;
  return d.nReports++;
}

bool isAxisUsage(uint16_t page, uint16_t usage) {
  if (page == 0x01) return usage >= 0x30 && usage <= 0x38;  // X..Dial, Wheel
  if (page == 0x02) return true;                            // simulation controls
  return false;
}

// Decide the kind of one element. Returns 0 when the element is not shown.
uint8_t classify(uint16_t page, uint16_t usage, bool array, bool relative, uint8_t size) {
  if (page == 0x09) return (!array && size == 1) ? HK_BUTTON : 0;
  if (page == 0x07) {
    if (array) return HK_KEYARR;
    return size == 1 ? HK_KEY : 0;
  }
  if (array) return 0;
  if (page == 0x01 && usage == 0x39) return HK_HAT;
  if (isAxisUsage(page, usage) && size > 1) return relative ? HK_REL : HK_AXIS;
  if ((page == 0x01 || page == 0x0C) && size == 1) return HK_BUTTON;  // D-pad usages, consumer keys
  return 0;
}

void addInput(HidDesc& d, const Globals& g, const Locals& l, uint8_t flags, int ri) {
  const bool constant = flags & 0x01;
  const bool array = !(flags & 0x02);
  const bool relative = flags & 0x04;
  const bool nullState = flags & 0x40;
  const uint32_t totalBits = (uint32_t)g.sizeBits * g.count;
  if (ri < 0) return;
  const uint16_t base = d.reports[ri].bits;
  if (!constant) {
    for (int i = 0; i < g.count; i++) {
      uint16_t page = g.usagePage;
      uint16_t usage = 0;
      if (l.hasRange) {
        uint32_t u = (uint32_t)l.usageMin + (uint32_t)i;
        usage = (u > l.usageMax) ? l.usageMax : (uint16_t)u;
      } else if (l.nUsages > 0) {
        int k = i < l.nUsages ? i : l.nUsages - 1;
        usage = l.usages[k];
        if (l.pages[k]) page = l.pages[k];
      }
      const uint8_t kind = classify(page, usage, array, relative, g.sizeBits);
      if (!kind) continue;
      if (kind == HK_KEY && usage < 4) continue;  // not a key
      if (d.nFields >= HID_MAX_FIELDS) { d.fieldsTruncated = true; continue; }
      HidField& f = d.fields[d.nFields++];
      f.reportId = g.reportId;
      f.kind = kind;
      f.flags = (uint8_t)((g.logMin < 0 ? HF_SIGNED : 0) | (nullState ? HF_NULLSTATE : 0));
      f.bitSize = g.sizeBits;
      f.bitOffset = (uint16_t)(base + (uint32_t)i * g.sizeBits);
      f.usagePage = page;
      f.usage = usage;
      f.logMin = g.logMin;
      f.logMax = g.logMax;
      f.idx = 0;
      if (kind == HK_BUTTON) {
        if (page == 0x09) {
          const uint16_t n = usage ? (uint16_t)(usage - 1) : 0;
          f.idx = n > 254 ? 254 : (uint8_t)n;
        } else {
          f.idx = 255;  // extra button, numbered after the loop
        }
      }
    }
  }
  const uint32_t nb = (uint32_t)base + totalBits;
  d.reports[ri].bits = nb > 0xFFFF ? 0xFFFF : (uint16_t)nb;
}

}  // namespace

HidParseResult hidParse(const uint8_t* desc, uint16_t len, HidDesc& out) {
  memset(&out, 0, sizeof out);
  if (len == 0) return HP_ERR_EMPTY;
  if (len > HID_MAX_DESC_BYTES) return HP_ERR_TOO_BIG;

  Globals g;
  memset(&g, 0, sizeof g);
  Locals l;
  memset(&l, 0, sizeof l);
  Globals stack[STACK_DEPTH];
  int sp = 0;
  bool topSeen = false;

  uint16_t pos = 0;
  while (pos < len) {
    const uint8_t prefix = desc[pos++];
    int size;
    uint8_t type, tag;
    if (prefix == 0xFE) {  // long item: skip
      if (pos + 2 > len) return HP_ERR_TRUNCATED_ITEM;
      const uint8_t dl = desc[pos];
      pos = (uint16_t)(pos + 2 + dl);
      if (pos > len) return HP_ERR_TRUNCATED_ITEM;
      continue;
    }
    size = prefix & 3;
    if (size == 3) size = 4;
    type = (prefix >> 2) & 3;
    tag = prefix >> 4;
    if (pos + size > len) return HP_ERR_TRUNCATED_ITEM;
    const uint8_t* data = desc + pos;
    pos = (uint16_t)(pos + size);
    const uint32_t uval = readUnsigned(data, size);

    if (type == 1) {  // global
      switch (tag) {
        case 0x0: g.usagePage = (uint16_t)uval; break;
        case 0x1: g.logMin = readSigned(data, size); break;
        case 0x2:
          g.logMax = readSigned(data, size);
          g.rawMax = uval;
          // Unsigned maximum written with a signed item (for example 0..255 as 0..-1).
          if (g.logMax < g.logMin && g.logMin >= 0) g.logMax = (int32_t)g.rawMax;
          break;
        case 0x7: g.sizeBits = (uint8_t)(uval > 32 ? 32 : uval); break;
        case 0x8:
          g.reportId = (uint8_t)uval;
          out.usesIds = true;
          break;
        case 0x9: g.count = (uint8_t)(uval > 255 ? 255 : uval); break;
        case 0xA:
          if (sp < STACK_DEPTH) stack[sp++] = g;
          break;
        case 0xB:
          if (sp > 0) {
            g = stack[--sp];
          }
          break;
        default: break;  // physical min/max, unit: not needed
      }
    } else if (type == 2) {  // local
      switch (tag) {
        case 0x0:
          if (l.nUsages < MAX_USAGES) {
            if (size == 4) {
              l.pages[l.nUsages] = (uint16_t)(uval >> 16);
              l.usages[l.nUsages] = (uint16_t)(uval & 0xFFFF);
            } else {
              l.pages[l.nUsages] = 0;
              l.usages[l.nUsages] = (uint16_t)uval;
            }
            l.nUsages++;
          }
          break;
        case 0x1: l.usageMin = (uint16_t)uval; l.hasRange = true; break;
        case 0x2: l.usageMax = (uint16_t)uval; l.hasRange = true; break;
        default: break;
      }
    } else if (type == 0) {  // main
      if (tag == 0x8) {  // Input
        addInput(out, g, l, (uint8_t)uval, findReport(out, g.reportId));
      } else if (tag == 0xA) {  // Collection
        if (!topSeen && (uval & 0xFF) == 0x01) {  // application
          topSeen = true;
          out.topPage = g.usagePage;
          out.topUsage = l.nUsages ? l.usages[0] : 0;
        }
      }
      // Output, Feature and End Collection need no work. Locals are cleared after every main item.
      memset(&l, 0, sizeof l);
    }
  }

  // Number the extra (non button page) buttons after the real ones, then count things.
  int maxButton = -1;
  for (int i = 0; i < out.nFields; i++)
    if (out.fields[i].kind == HK_BUTTON && out.fields[i].idx != 255 && out.fields[i].idx > maxButton)
      maxButton = out.fields[i].idx;
  int next = maxButton + 1;
  for (int i = 0; i < out.nFields; i++) {
    HidField& f = out.fields[i];
    if (f.kind == HK_BUTTON && f.idx == 255) f.idx = (uint8_t)(next > 254 ? 254 : next++);
  }
  int maxIdx = -1;
  for (int i = 0; i < out.nFields; i++) {
    const HidField& f = out.fields[i];
    switch (f.kind) {
      case HK_AXIS: out.nAxes++; break;
      case HK_HAT: out.nHats++; break;
      case HK_REL: out.nRel++; break;
      case HK_KEY:
      case HK_KEYARR: out.nKeys++; break;
      case HK_BUTTON:
        if (f.idx > maxIdx) maxIdx = f.idx;
        break;
      default: break;
    }
  }
  out.nButtons = (uint8_t)(maxIdx + 1);
  out.axesTruncated = out.nAxes > HID_MAX_AXES_SHOWN;
  out.buttonsTruncated = out.nButtons > HID_MAX_BUTTONS_SHOWN;
  return HP_OK;
}

const char* hidParseText(HidParseResult r) {
  switch (r) {
    case HP_OK: return "ok";
    case HP_ERR_TRUNCATED_ITEM: return "item cut off";
    case HP_ERR_EMPTY: return "empty";
    case HP_ERR_TOO_BIG: return "too big";
  }
  return "?";
}
