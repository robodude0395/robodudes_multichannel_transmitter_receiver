// All pin and board constants for the SD image bring-up test (one place).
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
static const uint8_t PIN_SD_CS = PB9;     // no card-detect pin: detect by mount attempt
static const uint8_t PIN_NRF_CSN = PA15;  // radio not wired yet: just keep it high

#ifndef BL_ON_LEVEL
#define BL_ON_LEVEL HIGH  // [verify polarity on the bench]
#endif

// ---- Screen ----------------------------------------------------------------
static const uint8_t LCD_ROTATION = 1;  // landscape, "0 degrees" (3 = 180 degrees)
static const int16_t LCD_W = 160;
static const int16_t LCD_H = 128;
// Set to true if red and blue are swapped on the bench (check the R/G/B boxes at boot).
static const bool LCD_SWAP_RB = false;

// ---- SPI speeds ------------------------------------------------------------
static const uint32_t LCD_SPI_HZ = 8000000;     // same as tft_test (proven)
static const uint32_t SD_INIT_HZ = 400000;      // spec: at most 400 kHz during init
static const uint32_t SD_FAST_HZ = 12000000;    // after init (SPI2 is on APB1, 50 MHz)

// ---- Behaviour -------------------------------------------------------------
static const bool IMAGE_STRETCH_TO_FILL = false;  // false: keep aspect, black bars
static const uint32_t RETRY_PERIOD_MS = 2000;
static const uint32_t ACMD41_TIMEOUT_MS = 1000;
static const uint32_t CMD0_TRIES = 5;
static const uint32_t IMAGE_MAX_DIM = 8192;
