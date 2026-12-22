// Colours shared by the status screen and the live view.
#pragma once
#include "lcd.h"
inline uint16_t cGreen() { return lcdRgb(0, 255, 0); }
inline uint16_t cRed() { return lcdRgb(255, 64, 64); }
inline uint16_t cYellow() { return lcdRgb(255, 255, 0); }
inline uint16_t cWhite() { return lcdRgb(255, 255, 255); }
inline uint16_t cCyan() { return lcdRgb(0, 255, 255); }
inline uint16_t cGrey() { return lcdRgb(128, 128, 128); }
inline uint16_t cDark() { return lcdRgb(40, 40, 40); }
inline uint16_t cBlack() { return 0x0000; }
