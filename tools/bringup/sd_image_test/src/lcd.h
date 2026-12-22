// ST7735 160x128 landscape on SPI2 (init and text reuse the Adafruit library, as in tft_test).
#pragma once
#include <Arduino.h>
#include <SPI.h>

void lcdBegin();                       // GPIO idle levels, SPI2, panel init, backlight
SPIClass& lcdBus();                    // SPI2, shared with the SD card
uint16_t lcdRgb(uint8_t r, uint8_t g, uint8_t b);  // RGB565, honours LCD_SWAP_RB
void lcdFill(uint16_t colour);
// Text row (8 px high, 26 columns), padded or cut to the full width.
void lcdLine(int row, uint16_t fg, const char* text);
void lcdPixelRow(int x, int y, int w, const uint16_t* px);  // one row of RGB565
