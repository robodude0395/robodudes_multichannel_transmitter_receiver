# Input bring-up test (throwaway)

Reads every transmitter input and prints it on USART1. Separate from the main firmware (Phase 0: "UART log", "expander inputs read"). It touches only the pins listed here: no radio, LCD, SD, USB or SWD pins.

## Wiring
USB-serial adapter (3.3 V logic) on the program port: adapter TX to PA10, adapter RX to PA9, GND to GND. Do not connect the adapter's 5 V or 3V3 pin. Do not use the Black Pill USB-C for serial (policy: unused while the transmitter is on).

## Build, flash, monitor
```
cd tools/bringup/input_test
pio run                      # build
pio run -t upload            # flash with an ST-Link on the SWD header (J202)
pio device monitor -b 115200 # or any terminal, 115200 8N1, on the adapter's port
```
Never connect an ST-Link 3V3 output to the SWD header; power the board from the battery.

## Output
About every 100 ms one line: `AX:` 6 axes (PA0..PA5), `POT:` 2 pots (PA6, PA7), `VBAT:` raw then approximate mV, `IO:` 16-bit expander word (P1 byte _ P0 byte), `PRESSED:` names of pressed controls. Each digital edge also prints `CHANGED: <name> pressed|released`. At boot it scans I2C and reports whether 0x20 ACKs. If it does not, it prints an error line (repeated every 2 s) and keeps reporting analog values.

## Expander bits (from the schematic netlist, U404)
Active low: each input has a 10 kohm pull-up to +3V3 and the switch goes to GND, so pressed reads 0 and released reads 1.

| Bit | Pin | Control | Bit | Pin | Control |
|---|---|---|---|---|---|
| 0 | P0.0 | STICK_BTN_L | 8 | P1.0 | DPAD_L_LEFT |
| 1 | P0.1 | STICK_BTN_R | 9 | P1.1 | DPAD_L_RIGHT |
| 2 | P0.2 | TOG1 | 10 | P1.2 | DPAD_R_UP |
| 3 | P0.3 | TOG2 | 11 | P1.3 | DPAD_R_DOWN |
| 4 | P0.4 | TRIG1 | 12 | P1.4 | DPAD_R_LEFT |
| 5 | P0.5 | TRIG2 | 13 | P1.5 | DPAD_R_RIGHT |
| 6 | P0.6 | DPAD_L_UP | 14 | P1.6 | spare, no connect |
| 7 | P0.7 | DPAD_L_DOWN | 15 | P1.7 | spare, no connect |

Docs vs schematic: `docs/design-hardware.md` gives only the count (14 controls on P0.0 to P1.5, P1.6/P1.7 spare) and no per-bit assignment, so there is no disagreement; this table comes from the schematic only. Spare bits are ignored in edge and pressed output.

## Caveats
- PA0 (AXIS1) shares the Black Pill KEY button. If the button is populated it can pull the axis; the docs say leave it unpopulated or desolder [verify].
- ADC values are raw 12-bit (0..4095), no oversampling, filtering or calibration.
- VBAT: the schematic divider is R113 = R114 = 100k, so the mV value is raw x 3300 / 4095 x 2. It assumes a 3.3 V reference and no VREFINT or factory correction, so expect a few percent error. Treat it as approximate.
- Switch power on from the battery for the cleanest readings; do not charge while running.
- The TCA9555 is still an OPEN part (module or adapter). Address 0x20 assumes A0 to A2 low.
