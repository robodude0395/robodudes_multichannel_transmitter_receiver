#include "lcd.h"
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include "pins.h"
#if defined(TFT_TAB_GREEN)
static const uint8_t TAB = INITR_GREENTAB;
#elif defined(TFT_TAB_RED)
static const uint8_t TAB = INITR_REDTAB;
#else
static const uint8_t TAB = INITR_BLACKTAB;  // same as tft_test
#endif
static const int TEXT_COLS = 26;
static SPIClass spi2(PIN_SPI2_MOSI, PIN_SPI2_MISO, PIN_SPI2_SCK);
static Adafruit_ST7735 tft(&spi2, PIN_LCD_CS, PIN_LCD_DC, PIN_LCD_RST);
void lcdBegin() {
  // All chip selects high before anything touches the shared bus.
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);
  pinMode(PIN_LCD_CS, OUTPUT);
  digitalWrite(PIN_LCD_CS, HIGH);
  pinMode(PIN_NRF_CSN, OUTPUT);  // radio not wired yet, keep it deselected
  digitalWrite(PIN_NRF_CSN, HIGH);
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, BL_ON_LEVEL);
  tft.setSPISpeed(LCD_SPI_HZ);
  tft.initR(TAB);
  tft.setRotation(LCD_ROTATION);
  tft.setTextWrap(false);
  tft.setTextSize(1);
}
uint16_t lcdRgb(uint8_t r, uint8_t g, uint8_t b) {
  if (LCD_SWAP_RB) { uint8_t t = r; r = b; b = t; }
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
void lcdFill(uint16_t colour) { tft.fillScreen(colour); }
void lcdLine(int row, uint16_t fg, const char* text) {
  char buf[TEXT_COLS + 1];
  int i = 0;
  for (; i < TEXT_COLS && text[i]; i++) buf[i] = text[i];
  for (; i < TEXT_COLS; i++) buf[i] = ' ';
  buf[TEXT_COLS] = 0;
  tft.setTextColor(fg, 0x0000);
  tft.setCursor(0, row * 8);
  tft.print(buf);
}
void lcdText(int x, int y, uint16_t fg, uint16_t bg, const char* text) {
  tft.setTextColor(fg, bg);
  tft.setCursor(x, y);
  tft.print(text);
}
void lcdFillRect(int x, int y, int w, int h, uint16_t colour) { tft.fillRect(x, y, w, h, colour); }
void lcdRect(int x, int y, int w, int h, uint16_t colour) { tft.drawRect(x, y, w, h, colour); }
