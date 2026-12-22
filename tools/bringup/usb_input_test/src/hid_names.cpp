#include "hid_names.h"
#include <stdio.h>

const char* hidAxisLabel(uint16_t page, uint16_t usage, char* buf) {
  if (page == 0x01) {
    static const char* const names[] = {"X", "Y", "Z", "Rx", "Ry", "Rz", "Sl", "Di", "Wh"};
    if (usage >= 0x30 && usage <= 0x38) return names[usage - 0x30];
  } else if (page == 0x02) {
    switch (usage) {
      case 0xC4: return "Acc";
      case 0xC5: return "Brk";
      case 0xBB: return "Thr";
      case 0xBA: return "Rud";
      case 0xC8: return "Str";
      default: break;
    }
    snprintf(buf, 5, "S%02X", (unsigned)(usage & 0xFF));
    return buf;
  }
  snprintf(buf, 5, "A%02X", (unsigned)(usage & 0xFF));
  return buf;
}

const char* hidKeyName(uint16_t usage, char* buf) {
  static const char* const k[] = {
      "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T",
      "U", "V", "W", "X", "Y", "Z", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0",
      "Enter", "Esc", "Bksp", "Tab", "Space", "-", "=", "[", "]", "\\", "#", ";", "'", "`", ",", ".", "/",
      "Caps", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
      "PrtSc", "ScrLk", "Pause", "Ins", "Home", "PgUp", "Del", "End", "PgDn", "Right", "Left", "Down", "Up",
      "NumLk", "KP/", "KP*", "KP-", "KP+", "KPEnt", "KP1", "KP2", "KP3", "KP4", "KP5", "KP6", "KP7",
      "KP8", "KP9", "KP0", "KP.", "\\", "App"};
  if (usage >= 0x04 && usage <= 0x04 + (sizeof k / sizeof k[0]) - 1) return k[usage - 0x04];
  static const char* const mod[] = {"LCtrl", "LShift", "LAlt", "LGui", "RCtrl", "RShift", "RAlt", "RGui"};
  if (usage >= 0xE0 && usage <= 0xE7) return mod[usage - 0xE0];
  snprintf(buf, 8, "K%02X", (unsigned)(usage & 0xFF));
  return buf;
}

const char* hidHatName(int dir) {
  static const char* const n[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  if (dir < 0 || dir > 7) return "-";
  return n[dir];
}
