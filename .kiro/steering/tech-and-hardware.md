---
inclusion: always
---
# Tech and hardware

Authoritative: `docs/design-hardware.md` (sections 2 to 5, 7). Verify against it before trusting any table here.

## Board and MCU
- WeAct Black Pill V3.0, STM32F411CEU6: 100 MHz, 512 KB flash, 128 KB RAM, USB OTG FS, 48 pins.
- User confirmed the silkscreen matches the WeAct v2.0+ diagram (USB-C up, chip facing viewer).
- LEFT header, top to bottom: B12, B13, B14, B15, A8, A9, A10, A11, A12, A15, B3, B4, B5, B6, B7, B8, B9, 5V, G, 3V3.
- RIGHT header, top to bottom: 5V, G, 3V3, B10, B2, B1, B0, A7, A6, A5, A4, A3, A2, A1, A0, R (NRST), C15, C14, C13, VB.
- SWD header: 3V3, DIO (PA13), SCK (PA14), GND.
- The symbol in `hardware/transmitter/transmitter_custom.kicad_sym` follows this physical order.

## Hazards
- PC14/PC15 are LSE crystal pins on the board; used as NRF_CE and USB_PRESENT. Low drive (2 MHz, few mA), 3.3 V-only. Crystal presence is [verify]; remove only if CE or USB-present misbehave.
- PA0 is shared with the board KEY button (V3.0 has a 330 ohm series resistor per user's earlier session, not in the docs). Docs say leave unpopulated or desolder [verify]. PA0 carries gimbal axis 1.
- PC13 drives the board LED and is also LCD_RST; low drive.
- PA11/PA12 are USB D-/D+, shared with the Black Pill USB-C. Do not use the Black Pill USB-C together with the USB-A host port J502. Policy: Black Pill USB-C unused while the transmitter is on.
- PA15, PB3, PB4 are JTAG pins at reset; firmware must disable JTAG (they carry NRF_CSN, SPI1 SCK, MISO).
- PB2 is BOOT1, must read low at boot (R201 100 kohm pull-down). PA9/PA10 are ROM bootloader UART pins. The USB host bring-up test forces host mode with VBUS sensing off, so PA9 (VBUS sense) and PA10 (ID) stay free for the UART.
- nRF24L01+ is 3.3 V only on its own MCP1702 LDO (`+3V3_RF`), never on the Black Pill 3V3. Its inputs tolerate 5 V; the Nano side needs no level shifter.
- Black Pill 3V3 pins are outputs feeding `+3V3`. Never connect an ST-Link 3V3 output to the SWD header or Black Pill P3. SWD header 3V3 is sense-only (1 kohm).
- STM32 5 V tolerance: only on FT pins; PC13 to PC15 are 3.3 V-only [verify DS10314]. Check the datasheet before wiring any 5 V signal to a GPIO.
- No spare MCU GPIO. P1.6 and P1.7 on the expander are the only free inputs.

## Signal-to-pin table (net, pin, function)
Verify against the repo's `docs/design-hardware.md` before trusting this table. Cross-checked with the netlist exported from `hardware/transmitter/transmitter.kicad_sch` (all rows match).
- AXIS1..AXIS6: PA0..PA5, gimbal ADC1_IN0..5
- POT1, POT2: PA6, PA7, ADC1_IN6, IN7
- VBAT_SENSE: PB0, ADC1_IN8
- BUZZ: PA8, TIM1_CH1
- UART_TX, UART_RX: PA9, PA10, USART1 program UART
- USB_DM, USB_DP: PA11, PA12, OTG FS host
- SWDIO, SWCLK: PA13, PA14
- NRF_CSN: PA15; SPI1_SCK, MISO, MOSI: PB3, PB4, PB5 (AF5)
- I2C_SCL, I2C_SDA: PB6, PB7 (AF4), TCA9555 at 0x20, 4.7 kohm pull-ups, 400 kHz
- LCD_BL: PB8, TIM4_CH3, via 100 ohm with 10 kohm pull-down
- SD_CS: PB9; LCD_DC: PB10; LCD_CS: PB12; LCD_RST: PC13
- SPI2_SCK, MISO, MOSI: PB13, PB14, PB15 (LCD and SD shared)
- NRF_CE: PC14; USB_PRESENT: PC15 (68k/100k divider from charger VBUS_IN)
- NRF_IRQ: PB1 (EXTI1)
- PB2: BOOT1 pull-down, otherwise free
- Timers: TIM1 buzzer, TIM4 backlight, TIM5 10 ms control tick.

## Firmware stack (docs/design-hardware.md section 7, OQ-21, OQ-22)
- No firmware exists in the repo yet.
- Bare-metal, interrupt-driven, no RTOS. C++17 without exceptions or RTTI. CMake with arm-none-eabi-gcc, STM32 HAL/LL, FatFs, small JSON library, TinyUSB host, GoogleTest, SDL2 emulator, custom widgets.
- Integer maths on the hot path; `-ffp-contract=off` on host builds.
- Control tick is PendSV, must not exceed 150 us and must not wait on SD, LCD, USB or flash.
- Flash writes only while TX is muted (OQ-35).

## Known inconsistencies
- `docs/design-hardware.md` mentions a V3.1 solder pad and regulator facts for V3.1; the user's board is V3.0. Recheck on the board.
- Docs say the board exposes "about 32" GPIO but the pin table uses 34 pins (docs/.review/design-review.md, deferred).
- Phase 0 gates still [verify]: AF map for SPI1 on PB3..PB5, crystal on PC14/PC15, USB-C VBUS wiring.
