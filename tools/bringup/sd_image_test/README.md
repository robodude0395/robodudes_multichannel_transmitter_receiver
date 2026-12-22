# SD image bring-up test (throwaway, not the main firmware)
Shows the first valid BMP found in the root of the SD card on the 1.8" ST7735 (160x128 landscape).
Everything is reported on the TFT: no serial, UART or USB CDC output. Flash over SWD (ST-Link).
Phase 0 exit items covered: "SD mounts" and "ST7735 text" (also exercises SPI2 shared by LCD and SD).
Only BMP is supported (no PNG or JPEG).

## Wiring (docs/design-hardware.md)
| Signal | Pin |
|---|---|
| SPI2 SCK / MISO / MOSI (LCD and SD shared) | PB13 / PB14 / PB15 (AF5) |
| LCD_CS | PB12 |
| LCD_DC | PB10 |
| LCD_RST | PC13 (also the board LED, low drive) |
| LCD_BL | PB8 (100 ohm, 10k pull-down; driven high = on) |
| SD_CS | PB9 (no card-detect pin; the card is found by init and mount attempts) |
| NRF_CSN | PA15, driven high (radio not wired yet) |
All pin and speed constants are in `include/pins.h`. The SD module needs 3.3 V logic; do not use
the Black Pill USB-C together with the USB-A host port J502.

## Build and flash
```
cd tools/bringup/sd_image_test
pio run                 # build
pio run -t upload       # flash with ST-Link
```
Libraries are pinned (Adafruit GFX 1.11.9, ST7735 1.10.4) like `../tft_test`. FatFs R0.13c is vendored in
`lib/FatFs` (read-only, FAT12/16/32, 8.3 names, no exFAT). Panel tab variant and backlight polarity:
see `../tft_test/README.md` (`-D TFT_TAB_GREEN`, `-D BL_ON_LEVEL=LOW`).

## What you see
1. Splash with red, green and blue boxes (2 s). If they show as blue, green, red, set `LCD_SWAP_RB` to
   `true` in `include/pins.h`. Seeing this screen means SPI2, the LCD wiring and the init work.
2. Diagnostics screen, one row per step, green = pass, yellow = warning, red = fail, grey = not reached:

| Row | Meaning |
|---|---|
| `MISO idle=FF` | Byte read with SD_CS high and 0xFF clocked out. `00` means MISO stuck low (short, unpowered module). `FF` is normal, but a floating line looks the same as no card. |
| `CMD0 =01` | Reset command reply, up to 5 tries. `01` is correct. `FF no reply`: no card, or MISO, MOSI, SCK, SD_CS or power wiring. |
| `CMD8 =01 echo 1AA` | `01` and echo `1AA`: SD v2 card. `05`: older v1 card. |
| `ACMD41=00 120ms` | Card start-up. `TIMEOUT` after 1 s means the card never became ready. |
| `SDHC/XC 7580MB OCR=...` | Card type, capacity from CSD, OCR register. `size? CSD=xx` means CSD could not be read. |
| `FAT32 'LABEL' 7580MB` | FatFs mounted the volume. Otherwise `MOUNT FR_NO_FILESYSTEM` etc. |
| `DIR 12 files, 3 BMP` | Root directory scan: files seen and files with a `.bmp` extension (any case). |
| `NAME.BMP reason` | Each BMP that was tried and rejected, in directory order. |

3. Verdict row at the bottom:

| Verdict | Meaning |
|---|---|
| `SD BUS DEAD (no CMD0 reply)` | The card did not answer. Check wiring, 3.3 V, card seating, then SD_CS. |
| `SD BAD CMD0 REPLY` / `SD INIT FAILED` | The card answers but the start-up sequence failed (see the raw values). |
| `SD OK, NO FAT` | SD protocol works, FatFs could not mount (not FAT, exFAT card, or no partition). Reformat as FAT32. |
| `FAT OK, DIR ERROR` | Mounted, but the root directory could not be read. |
| `FAT OK, NO IMAGE FILES` | Mounted, but no `.bmp` in the root directory. |
| `FAT OK, IMAGE BAD` | `.bmp` files exist but none decoded; the reasons are listed. |
| `IMAGE SHOWN` | Image is on screen (the diagnostics are not drawn over it). |

Until an image is shown the whole sequence repeats every 2 s (`try N` in the header), so you can insert a
card or fix wiring without resetting. After an image is shown the test stops and keeps it on screen.

## Image formats
- BMP only, root directory, first file in directory order that decodes. 8.3 names (no long file names).
- Uncompressed `BI_RGB` 8-bit (palette), 16-bit (555), 24-bit, 32-bit; `BI_BITFIELDS` 16-bit (565 or 555)
  and 32-bit (standard BGRA masks). Bottom-up and top-down rows, rows padded to 4 bytes.
- Rejected with a reason: RLE/compressed, 1/4-bit, OS/2 headers, other masks, width or height above 8192, truncated files.
- Images that are not 160x128 are scaled with integer maths while streaming rows from the card (box average
  when shrinking, nearest when enlarging). The aspect ratio is kept with black bars. Set
  `IMAGE_STRETCH_TO_FILL = true` in `include/pins.h` to fill the screen instead.

## [verify] on the bench
- Colour order on the panel (splash boxes), panel tab variant, backlight polarity.
- SD clock after init is 12 MHz (`SD_FAST_HZ`) and LCD clock 8 MHz; lower SD_FAST_HZ if reads fail on jumper wires.
- PC13 as LCD_RST while it is also the LED.
- Not run on hardware by the author of this change; host check of the BMP loader and scaler only.
