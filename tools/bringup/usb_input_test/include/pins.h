// All pin and board constants for the USB HID host bring-up test (one place).
// Authoritative: docs/design-hardware.md. Black Pill V3.0, STM32F411CEU6.
#pragma once
#include <Arduino.h>
// ---- SPI2 (LCD and SD share it): SCK PB13, MISO PB14, MOSI PB15 (AF5) ------
static const uint8_t PIN_SPI2_MOSI = PB15;
static const uint8_t PIN_SPI2_MISO = PB14;
static const uint8_t PIN_SPI2_SCK = PB13;
// ---- Chip selects and LCD control -----------------------------------------
static const uint8_t PIN_LCD_CS = PB12;
static const uint8_t PIN_LCD_DC = PB10;
static const uint8_t PIN_LCD_RST = PC13;  // also the board LED, low drive
static const uint8_t PIN_LCD_BL = PB8;    // 100 ohm series, 10k pull-down
static const uint8_t PIN_SD_CS = PB9;     // SD module on the same bus: keep CS high
static const uint8_t PIN_NRF_CSN = PA15;  // radio not wired yet: just keep it high
#ifndef BL_ON_LEVEL
#define BL_ON_LEVEL HIGH  // [verify polarity on the bench]
#endif
// ---- USB OTG FS (host, J502) ----------------------------------------------
// PA11 = D-, PA12 = D+, AF10. Shared with the Black Pill USB-C: never use both.
// PA9 (VBUS sense) and PA10 (ID) are NOT used: VBUS sensing is disabled and host
// mode is forced (FHMOD), so those pins stay free for the UART1 program port.
// VBUS for the device is HOST_VBUS: +5V rail via F501 (0.5 A PTC), always on.
// There is no enable GPIO and no over-current input [verify against the schematic].
// Pins are in the Arduino-STM32 names so they stay next to the others.
static const uint8_t PIN_USB_DM = PA11;
static const uint8_t PIN_USB_DP = PA12;
// ---- Screen ----------------------------------------------------------------
static const uint8_t LCD_ROTATION = 1;  // landscape, "0 degrees"
static const int16_t LCD_W = 160;
static const int16_t LCD_H = 128;
// Set to true if red and blue are swapped on the bench.
static const bool LCD_SWAP_RB = false;
static const uint32_t LCD_SPI_HZ = 8000000;  // same as tft_test and sd_image_test (proven)
// ---- Behaviour -------------------------------------------------------------
static const uint32_t ENUM_TIMEOUT_MS = 4000;  // attach without progress => ENUM FAIL <step>
static const uint32_t UI_PERIOD_MS = 33;       // about 30 fps LCD update
