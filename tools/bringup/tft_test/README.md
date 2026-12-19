# TFT bring-up test (throwaway, not the main firmware)

Tests the 1.8" ST7735 160x128 landscape TFT, then shows the live inputs on it
like `../input_test/visualizer.py`. Phase 0 exit item: "ST7735 text in both rotations".

## Wiring (docs/design-hardware.md, schematic nets)
| Signal | Pin |
|---|---|
| SPI2 SCK / MISO / MOSI | PB13 / PB14 / PB15 |
| LCD_CS | PB12 |
| LCD_DC | PB10 |
| LCD_RST | PC13 (also the board LED, low drive) |
| LCD_BL | PB8 (100 ohm, 10k pull-down; driven high = on) |
| SD_CS | PB9, driven high so the SD module stays off the shared bus |
| Expander (TCA9555/PCA9555, 0x20) | I2C1 PB6 SCL, PB7 SDA, 400 kHz |
| Analog | PA0..PA5 axes, PA6/PA7 pots, PB0 VBAT |

Do not use the Black Pill USB-C together with the USB-A host port J502.

## Build and flash
```
cd tools/bringup/tft_test
pio run                 # build
pio run -t upload       # flash with ST-Link
```
Libraries are pinned (Adafruit GFX 1.11.9, ST7735 1.10.4). `include/wiring_private.h`
is an empty shim; the library includes that header and the STM32 core lacks it.

## Panel tab variant
Set in `platformio.ini` build_flags: `-D TFT_TAB_BLACK` (default), `TFT_TAB_GREEN`
or `TFT_TAB_RED`. Use the colour of the protective film tab. If the image is shifted
by 1 to 2 pixels, or has noise on one edge, try another variant. Backlight polarity
can be flipped with `-D BL_ON_LEVEL=LOW`.

## Expected behavior
1. Self-test: full-screen red, green, blue, white, black (0.4 s each).
2. Text screen with a white border and corner markers (TL red, TR green,
   BL blue, BR yellow), size line and the label `ROT 1 (0 deg)`, 2.5 s.
3. Same screen rotated 180 degrees, label `ROT 3 (180)`, 2.5 s.
4. Live screen (about 25 Hz, only changed items are redrawn):
   - A1..A6: gimbal axes as bars with raw 12-bit values (A1..A3 left column, A4..A6 right).
   - P1, P2: pots.
   - VBAT: raw value and approximate volts (3.3 V reference, divider x2, uncalibrated).
   - 14 boxes, green when pressed: SBL SBR TG1 TG2 TR1 TR2 (stick buttons, toggles,
     triggers), LUP LDN LLF LRT (left d-pad), RUP RDN RLF RRT (right d-pad).
   - `IO OK` / `IO ERR (0x20)` expander status at top.
   - Press TRIG1 + TRIG2 together to flip the rotation between 0 and 180.
5. Optional USB CDC log every 500 ms in the same format as input_test (not required).

## [verify] on the bench
- Panel tab variant (black/green/red) and resulting offsets.
- Backlight polarity (assumed high = on).
- PC13 as LCD_RST while it is also the LED: confirm the display resets and the LED does not disturb it.
- Axis side (which gimbal is left) is the same guess as in visualizer.py.
- SPI speed 8 MHz is conservative; higher was not tried.
