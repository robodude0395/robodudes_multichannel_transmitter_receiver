# Bill of Materials (transmitter)

- Generated: 2026-12-08
- Source: `hardware/transmitter/transmitter.kicad_sch` (all sheets)
- Regenerate: `python3 hardware/tools/make_bom.py transmitter`

## Summary

| Section | Lines | Parts |
|---|---|---|
| Modules | 6 | 6 |
| ICs | 1 | 1 |
| Resistors | 15 | 36 |
| Capacitors | 11 | 19 |
| Inductors and ferrites | 2 | 2 |
| Diodes and transistors | 4 | 7 |
| Connectors | 12 | 12 |
| Switches | 1 | 1 |
| Buzzer/audio | 1 | 1 |
| Miscellaneous | 1 | 1 |
| **Total** | **54** | **86** |

## Modules

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 1 | Black Pill STM32F411 | WeAct Black Pill STM32F411CEU6 (v3.x). Pins 1-20 = header P2.1-P2.20 (left), 21-40 = P1.20..P1.1 (right), 41-44 = SWD header P3.1-P3.4, B0 = BOOT0 button pad (no header pin). Source: github.com/hojoonch/BlackPill_WeAct-BlackPill-STM32F411CEU6-KiCad-Library validation/pinout_and_geometry.csv. [verify] left/right edge. | U1 | - |
| 1 | IP2312 USB-C charger | IP2312 USB-C single-cell charger module, 4.2 V version only (4.35 V overcharges a standard 18650), 5 V in, charge current set by a resistor on the module (about 2 A), no load sharing | U101 | Connector_PinSocket_2.54mm:PinSocket_1x04_P2.54mm_Vertical |
| 1 | nRF24L01+ PA/LNA module | nRF24L01+ PA+LNA module on a plain 2x4 socket | U301 | Connector_PinSocket_2.54mm:PinSocket_2x04_P2.54mm_Vertical |
| 1 | ST7735 160x128 landscape | 1.8 in ST7735S SPI TFT module; LED is a logic input (high = on) | U501 | - |
| 1 | TCA9555PWR | OPEN: TCA9555 module or adapter not verified (SMD chip, user to choose) | U404 | - |
| 1 | XL63000-5V | XL63000 buck-boost module (TPS63000 based) set to 5 V by its solder bridges, 1.6 A headline, less from a 1S cell [verify] | U102 | Connector_PinSocket_2.54mm:PinSocket_1x03_P2.54mm_Vertical |

## ICs

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 1 | MCP1702-3302E/TO | 3.3 V 250 mA LDO for the radio, TO-92 | U302 | Package_TO_SOT_THT:TO-92_Inline |

## Resistors

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 8 | 100R | Resistor | R419-R426 | - |
| 1 | 100R | Backlight series resistor | R501 | - |
| 1 | 1k | Resistor | R203 | - |
| 1 | 1k | Buzzer base resistor | R503 | - |
| 2 | 4.7k | Resistor | R427, R428 | - |
| 14 | 10k | Resistor | R401-R414 | - |
| 1 | 10k | Backlight pull-down | R502 | - |
| 1 | 10k | Chip-select pull-up | R505 | - |
| 1 | 10k (BOOT0 pull-down) | Resistor | R202 | - |
| 1 | 68k | USB present divider top, 1% | R101 | - |
| 1 | 100k | USB present divider bottom, 1% | R102 | - |
| 1 | 100k | Battery sense top | R113 | - |
| 1 | 100k | Battery sense bottom | R114 | - |
| 1 | 100k | Base pull-down | R504 | - |
| 1 | 100k (PB2/BOOT1 pull-down) | Resistor | R201 | - |

## Capacitors

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 1 | 100nF | ADC filter | C116 | - |
| 1 | 100nF | Radio decoupling at the module | C301 | - |
| 9 | 100nF | Unpolarized capacitor | C402, C404-C411 | - |
| 1 | 100nF | LCD decoupling | C501 | - |
| 1 | 10uF | LDO output, 16 V, at the LDO | C302 | - |
| 1 | 10uF | LDO input, 16 V | C303 | - |
| 1 | 10uF | Unpolarized capacitor | C412 | - |
| 1 | 10uF | LCD bulk | C502 | - |
| 1 | 100uF | Host VBUS bulk capacitor | C504 | - |
| 1 | 220uF 10V | Radio bulk capacitor at the module, low-ESR radial, same part as RX C6 | C304 | Capacitor_THT:CP_Radial_D8.0mm_P3.50mm |
| 1 | 470uF 10V | 5 V output bulk, low-ESR radial, same part as RX C1 | C101 | Capacitor_THT:CP_Radial_D8.0mm_P3.50mm |

## Inductors and ferrites

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 1 | Ferrite 600R@100MHz | Axial ferrite bead, low DCR: filters XL63000 ripple | FB301 | - |
| 1 | Ferrite (analog 3V3, match VDDA) | Ferrite bead | FB401 | - |

## Diodes and transistors

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 4 | 1N4148 | Signal diode steering clamp, DO-35 | D503-D506 | Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal |
| 1 | 2N3904 | Buzzer driver NPN, TO-92 (pin 1 E, 2 B, 3 C), bench-check the lot | Q502 | Package_TO_SOT_THT:TO-92_Inline |
| 1 | P6KE6.8A | TVS on the charger module VBUS input, ESD clamp only (not over-voltage protection); same part as D502 | D101 | Diode_THT:D_DO-15_P10.16mm_Horizontal |
| 1 | P6KE6.8A | TVS on HOST_VBUS, same part as D101 | D502 | Diode_THT:D_DO-15_P10.16mm_Horizontal |

## Connectors

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 1 | Gimbal 1 (3V3 GND X Y Z) | Generic connector, single row, 01x05, script generated (kicad-library-utils/schlib/autogen/connector/) | J403 | - |
| 1 | Gimbal 2 (3V3 GND X Y Z) | Generic connector, single row, 01x05, script generated (kicad-library-utils/schlib/autogen/connector/) | J404 | - |
| 1 | microSD SPI module | microSD SPI breakout module, on-board LDO and buffer, VCC from +5V | J501 | Connector_PinSocket_2.54mm:PinSocket_1x06_P2.54mm_Vertical |
| 1 | Pot 1 | Generic connector, single row, 01x03, script generated (kicad-library-utils/schlib/autogen/connector/) | J405 | - |
| 1 | Pot 2 | Generic connector, single row, 01x03, script generated (kicad-library-utils/schlib/autogen/connector/) | J406 | - |
| 1 | Program port | Generic connector, single row, 01x05, script generated (kicad-library-utils/schlib/autogen/connector/) | J201 | - |
| 1 | Protected 18650 cell | Protected 18650 Li-ion cell, 2 A or better; pin 1 + (VBAT), pin 2 GND | J102 | - |
| 1 | SMA bulkhead | SMA bulkhead (OQ-24 open); pigtail from the module U.FL port, no net | J301 | - |
| 1 | SWD (GND CLK DIO 3V3sense NRST) | Generic connector, single row, 01x05, script generated (kicad-library-utils/schlib/autogen/connector/) | J202 | - |
| 1 | Switch bank 1 (GND + 8) | Generic connector, single row, 01x09, script generated (kicad-library-utils/schlib/autogen/connector/) | J401 | - |
| 1 | Switch bank 2 (GND + 6 d-pad) | Generic connector, single row, 01x07, script generated (kicad-library-utils/schlib/autogen/connector/) | J402 | - |
| 1 | USB-A host (weird port) | USB-A receptacle for the host port | J502 | - |

## Switches

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 1 | Power switch | Hard power switch in series with the cell positive line: closed = on | SW101 | - |

## Buzzer/audio

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 1 | Buzzer (30 mA peak) | Passive piezo buzzer, no flyback diode needed | LS501 | - |

## Miscellaneous

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 1 | PTC 0.5A hold | Resettable fuse 0.5 A hold, radial | F501 | - |
