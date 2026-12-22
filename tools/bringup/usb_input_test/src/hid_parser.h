// HID report descriptor parser. Hardware independent: no Arduino, no TinyUSB, no heap, no floats.
// Collects Input items only. Fixed capacities; overflow sets a flag and parsing continues.
#pragma once
#include <stdint.h>

static const int HID_MAX_FIELDS = 64;
static const int HID_MAX_REPORTS = 8;
static const int HID_MAX_AXES_SHOWN = 8;
static const int HID_MAX_BUTTONS_SHOWN = 32;
static const int HID_MAX_DESC_BYTES = 1024;

enum HidKind : uint8_t {
  HK_AXIS = 1,    // absolute value (generic desktop axes, simulation controls)
  HK_HAT = 2,     // hat switch (0x39)
  HK_BUTTON = 3,  // 1 bit; idx = display index (0 based)
  HK_REL = 4,     // relative axis (mouse X, Y, wheel)
  HK_KEY = 5,     // keyboard page, variable 1 bit field; usage = key usage id
  HK_KEYARR = 6,  // keyboard page array element; the value is the key usage id
};

enum HidFlags : uint8_t {
  HF_SIGNED = 1,    // logical minimum is negative: extract as signed
  HF_NULLSTATE = 2  // out-of-range value means "no value" (hat released)
};

struct HidField {
  uint8_t reportId;  // 0 when the descriptor uses no report IDs
  uint8_t kind;      // HidKind
  uint8_t flags;     // HidFlags
  uint8_t bitSize;   // 1..32
  uint8_t idx;       // buttons: display index
  uint16_t bitOffset;  // from the first data bit (after the report ID byte, if any)
  uint16_t usagePage;
  uint16_t usage;
  int32_t logMin;
  int32_t logMax;
};

struct HidReport {
  uint8_t id;
  uint16_t bits;  // total input bits, excluding the report ID byte
};

enum HidParseResult : uint8_t {
  HP_OK = 0,
  HP_ERR_TRUNCATED_ITEM,  // an item runs past the end of the descriptor
  HP_ERR_EMPTY,           // zero-length descriptor
  HP_ERR_TOO_BIG,         // longer than HID_MAX_DESC_BYTES
};

struct HidDesc {
  HidField fields[HID_MAX_FIELDS];
  HidReport reports[HID_MAX_REPORTS];
  uint8_t nFields;
  uint8_t nReports;
  bool usesIds;
  bool fieldsTruncated;   // more than HID_MAX_FIELDS known fields
  bool reportsTruncated;  // more than HID_MAX_REPORTS report IDs
  bool axesTruncated;     // more axes than the live view shows
  bool buttonsTruncated;  // more buttons than the live view shows
  uint8_t nAxes, nHats, nRel, nKeys;
  uint8_t nButtons;  // highest button display index + 1 (may exceed the shown 32)
  uint16_t topPage;  // first application collection
  uint16_t topUsage;
};

HidParseResult hidParse(const uint8_t* desc, uint16_t len, HidDesc& out);
// Short text for a parse result.
const char* hidParseText(HidParseResult r);
