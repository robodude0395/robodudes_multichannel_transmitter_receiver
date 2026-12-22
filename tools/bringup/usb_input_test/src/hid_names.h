// Short names for HID usages (hardware independent).
#pragma once
#include <stdint.h>
// 2 to 3 character axis label (X, Y, Z, Rx, Ry, Rz, Sl, Di, Wh, Acc, Brk, ...). buf >= 5 bytes.
const char* hidAxisLabel(uint16_t page, uint16_t usage, char* buf);
// Keyboard usage name (A, 1, Enter, F5, LShift ...). buf >= 8 bytes for unknown codes.
const char* hidKeyName(uint16_t usage, char* buf);
// "N", "NE", ... or "-" for centred.
const char* hidHatName(int dir);
