// ST7735 160x128 landscape on SPI2 (init and text reuse the Adafruit library, as in sd_image_test).
#pragma once
#include <Arduino.h>
void lcdBegin();  // GPIO idle levels (SD and radio CS high), SPI2, panel init, backlight
uint16_t lcdRgb(uint8_t r, uint8_t g, uint8_t b);  // RGB565, honours LCD_SWAP_RB
void lcdFill(uint16_t colour);
// Text row (8 px high, 26 columns), padded or cut to the full width.
void lcdLine(int row, uint16_t fg, const char* text);
// Text at pixel position (6x8 font), background filled behind the text only.
void lcdText(int x, int y, uint16_t fg, uint16_t bg, const char* text);
void lcdFillRect(int x, int y, int w, int h, uint16_t colour);
void lcdRect(int x, int y, int w, int h, uint16_t colour);  // 1 px outline
