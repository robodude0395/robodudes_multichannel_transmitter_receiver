// HID input report decoder. Hardware independent: no Arduino, no TinyUSB, no heap, no floats.
#pragma once
#include <stdint.h>
#include "hid_parser.h"

struct HidLive {
  int32_t val[HID_MAX_FIELDS];       // last decoded value per field (absolute fields, buttons, keys)
  int32_t relSum[HID_MAX_FIELDS];    // relative fields: running sum of deltas
  int32_t relLast[HID_MAX_FIELDS];   // relative fields: last delta
  uint32_t reports;                  // reports decoded since mount
  bool any;                          // at least one report decoded
};

void hidLiveClear(HidLive& live);

// Raw bit extraction (little endian bit order). Returns false when the field lies outside the data.
bool hidExtract(const uint8_t* data, uint16_t len, uint16_t bitOffset, uint8_t bitSize,
                bool isSigned, int32_t& out);

// Decode one report as delivered by the host stack (first byte is the report ID when the
// descriptor uses report IDs). Returns false when the report does not belong to any known report.
bool hidDecode(const HidDesc& d, HidLive& live, const uint8_t* report, uint16_t len);

// Normalise an absolute value to -100..+100 using integer maths. Clamps to the logical range.
int hidPercent(int32_t value, int32_t logMin, int32_t logMax);

// Hat switch: 0 = N, 1 = NE, ... 7 = NW, -1 = centred or out of range (null state).
int hidHatDir(const HidField& f, int32_t value);

// Pressed keys (usage ids) from keyboard fields, rollover error codes 1..3 ignored.
int hidPressedKeys(const HidDesc& d, const HidLive& live, uint16_t* out, int maxOut);
