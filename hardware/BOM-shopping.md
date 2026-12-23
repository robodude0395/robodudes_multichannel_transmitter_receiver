# Shopping list (transmitter + receiver)

- Generated: 2026-12-08
- Source: both board schematics, one transmitter and one receiver
- Regenerate: `python3 hardware/tools/make_bom.py shopping`
- Board column: TX = transmitter only, RX = receiver only, both = used on both (per-board counts shown).
- Parts marked DNP are left out. Buy spares on top of these quantities.
- Total parts: 111

## Modules

| Qty | Board | Value | Notes |
|---|---|---|---|
| 1 | TX only | Black Pill STM32F411 | WeAct Black Pill STM32F411CEU6 (v3.x). Pins 1-20 = header P2.1-P2.20 (left), 21-40 = P1.20..P1.1 (right), 41-44 = SWD header P3.1-P3.4, B0 = BOOT0 button pad (no header pin). Source: github.com/hojoonch/BlackPill_WeAct-BlackPill-STM32F411CEU6-KiCad-Library validation/pinout_and_geometry.csv. [verify] left/right edge. |
| 1 | TX only | IP2312 USB-C charger | IP2312 USB-C single-cell charger module, 4.2 V version only (4.35 V overcharges a standard 18650), 5 V in, charge current set by a resistor on the module (about 2 A), no load sharing |
| 1 | RX only | nRF24L01+ | 2x4 socket; PA/LNA module is a fit option (longer, keep antenna clear) |
| 1 | TX only | nRF24L01+ PA/LNA module | nRF24L01+ PA+LNA module on a plain 2x4 socket |
| 1 | TX only | ST7735 160x128 landscape | 1.8 in ST7735S SPI TFT module; LED is a logic input (high = on) |
| 1 | TX only | TCA9555PWR | OPEN: TCA9555 module or adapter not verified (SMD chip, user to choose) |
| 1 | TX only | XL63000-5V | XL63000 buck-boost module (TPS63000 based) set to 5 V by its solder bridges, 1.6 A headline, less from a 1S cell [verify] |

## ICs

| Qty | Board | Value | Notes |
|---|---|---|---|
| 1 | RX only | 5V BEC | Buck BEC, 5 V, input >= 20 V [verify part] |
| 1 | RX only | Arduino Nano | Arduino Nano v3 class board |
| 2 | both: TX 1, RX 1 | MCP1702-3302E/TO | 3.3 V 250 mA LDO for the radio, TO-92 |

## Resistors

| Qty | Board | Value | Notes |
|---|---|---|---|
| 9 | TX only | 100R | Backlight series resistor |
| 2 | TX only | 1k | Buzzer base resistor |
| 2 | TX only | 4.7k | - |
| 1 | RX only | 5.1k | Divider bottom, 1% |
| 17 | TX only | 10k | Backlight pull-down; Chip-select pull-up |
| 1 | TX only | 68k | USB present divider top, 1% |
| 6 | both: TX 5, RX 1 | 100k | USB present divider bottom, 1%; Battery sense top; Battery sense bottom; Base pull-down; Divider top, 1% |

## Capacitors

| Qty | Board | Value | Notes |
|---|---|---|---|
| 14 | both: TX 12, RX 2 | 100nF | ADC filter; Radio decoupling at the module; LCD decoupling; ADC input capacitor |
| 6 | both: TX 4, RX 2 | 10uF | LDO output, 16 V, at the LDO; LDO input, 16 V; LCD bulk; LDO input; LDO output |
| 1 | TX only | 100uF | Host VBUS bulk capacitor |
| 2 | both: TX 1, RX 1 | 220uF 10V | Radio bulk capacitor at the module, low-ESR radial, same part as RX C6; Radio bulk capacitor at the module, low-ESR radial, same part as TX C304 [verify LDO stability] |
| 2 | both: TX 1, RX 1 | 470uF 10V | 5 V output bulk, low-ESR radial, same part as RX C1; Servo rail bulk capacitor [verify] |

## Inductors and ferrites

| Qty | Board | Value | Notes |
|---|---|---|---|
| 1 | TX only | Ferrite | - |
| 2 | both: TX 1, RX 1 | Ferrite 600R@100MHz | Axial ferrite bead, low DCR: filters XL63000 ripple; Axial ferrite bead, filters BEC ripple for the radio LDO, same part as TX FB301 |

## Diodes and transistors

| Qty | Board | Value | Notes |
|---|---|---|---|
| 4 | TX only | 1N4148 | Signal diode steering clamp, DO-35 |
| 1 | RX only | 1N5819 | 1N5819 Schottky (DO-41, through hole): keeps USB 5 V from back-feeding the BEC. RX only, TX has no diode of this type |
| 1 | TX only | 2N3904 | Buzzer driver NPN, TO-92 (pin 1 E, 2 B, 3 C), bench-check the lot |
| 1 | TX only | P6KE6.8A | TVS on the charger module VBUS input, ESD clamp only (not over-voltage protection); same part as D502 |
| 1 | TX only | P6KE6.8A | TVS on HOST_VBUS, same part as D101 |

## Connectors

| Qty | Board | Value | Notes |
|---|---|---|---|
| 1 | RX only | CH9 CH10 digital | On/off outputs A4 (CH9) and A5 (CH10) |
| 4 | TX only | Gimbal 1 (3V3 GND X Y Z) ... SWD (GND CLK DIO 3V3sense NRST) (4 labels) | Generic connector, single row, 01x05, script generated (kicad-library-utils/schlib/autogen/connector/) |
| 1 | TX only | microSD SPI module | microSD SPI breakout module, on-board LDO and buffer, VCC from +5V |
| 1 | RX only | Pack 2S-4S (+, -) | Battery pack connector (XT30 or JST) |
| 2 | TX only | Pot 1, Pot 2 | Generic connector, single row, 01x03, script generated (kicad-library-utils/schlib/autogen/connector/) |
| 1 | TX only | Protected 18650 cell | Protected 18650 Li-ion cell, 2 A or better; pin 1 + (VBAT), pin 2 GND |
| 8 | RX only | Servo 1 ... Servo 8 (8 labels) | Servo header: pin 1 GND, pin 2 +5V, pin 3 signal |
| 1 | TX only | SMA bulkhead | SMA bulkhead (OQ-24 open); pigtail from the module U.FL port, no net |
| 1 | TX only | Switch bank 1 (GND + 8) | Generic connector, single row, 01x09, script generated (kicad-library-utils/schlib/autogen/connector/) |
| 1 | TX only | Switch bank 2 (GND + 6 d-pad) | Generic connector, single row, 01x07, script generated (kicad-library-utils/schlib/autogen/connector/) |
| 1 | TX only | USB-A host (weird port) | USB-A receptacle for the host port |

## Switches

| Qty | Board | Value | Notes |
|---|---|---|---|
| 1 | RX only | Bind | Bind button, A3 to GND (internal pull-up) |
| 1 | TX only | Power switch | Hard power switch in series with the cell positive line: closed = on |

## Buzzer/audio

| Qty | Board | Value | Notes |
|---|---|---|---|
| 1 | TX only | Buzzer | Passive piezo buzzer, no flyback diode needed |

## Miscellaneous

| Qty | Board | Value | Notes |
|---|---|---|---|
| 1 | TX only | PTC 0.5A hold | Resettable fuse 0.5 A hold, radial |
