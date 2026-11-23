# Hardware and firmware runtime (v5)

Part of [design.md](design.md). Byte-level material is in [appendix-byte-level.md](appendix-byte-level.md). Radio protocol: [design-radio-link.md](design-radio-link.md).

## 1. Inputs and outputs

| Group | Items | Signal | Count |
|---|---|---|---|
| Gimbals (2) | per gimbal: x, y, twist-yaw (3 potentiometers) | Analog | 6 axes |
| Stick buttons | one push button at the top of each stick | Digital | 2 |
| Pots, toggles, triggers | 2, 2, 2 | Analog, digital, digital | 2, 2, 2 |
| D-pads | 2 x 4 directions, one each side of the screen, UI only | Digital | 8 |
| Battery sense | divider from the PowerBoost `VS` pin | Analog | 1 |
| Outputs | nRF24L01+ PA/LNA, ST7735 160x128 landscape, SD card on a microSD SPI module (no card-detect line), buzzer | SPI, SPI, SPI, PWM | |
| Ports | charge port (the PowerBoost micro-B), program port, weird port (USB-A host, always on) | | |
| USB present | 5 V charge-port sense, 68 kohm over 100 kohm, to PC15 | Digital | 1 |

**DECIDED (OQ-28):** each gimbal has three analog axes plus one digital button; no fourth analog axis. Analog total is **9** (6 axes, 2 pots, battery); digital total is 14. **DECIDED (OQ-06):** the trainer/PPM port is dropped (out of scope). Telemetry travels over the radio. If a trainer port is ever revived, the FlySky PPM frame, polarity, voltage and pin numbers are all unchecked [verify]. The transmitter has no PWM outputs; servo pulses come from the receiver.

```mermaid
flowchart LR
  G["Gimbals x2 and pots x2"] -->|"ADC DMA"| MCU["STM32F411 Black Pill"]
  S["Toggles, triggers, stick buttons, d-pads"] --> IOX["TCA9555 I2C expander, 0x20 (module OPEN)"] -->|"I2C1 PB6, PB7"| MCU
  UP["USB present from the PowerBoost USB pad"] -->|"PC15"| MCU
  MCU -->|"SPI1"| RF["nRF24L01+ PA/LNA"]
  MCU -->|"SPI2"| LCD["ST7735"]
  MCU -->|"SPI2"| SD["microSD SPI module"]
  MCU --> BZ["Buzzer, timer PWM"]
  MCU --> PRG["Program port"]
  MCU --> WP["Weird port USB-A host, VBUS always on"]
  PB["PowerBoost 1000C with its own charge port"] --> BAT["Protected 1S cell"]
  PB --> V5["5 V rail"]
  V5 --> MCU
  V5 --> RF
  PB -->|"VS divider"| MCU
```

## 2. MCU: STM32F411 Black Pill

**DECIDED (OQ-01):** STM32F411 Black Pill (you own one). It has 100 MHz, 512 KB flash, 128 KB RAM (all DMA-capable, no CCM), a hardware USB OTG FS core, SPI1 to 5, TIM1 to 5 and TIM9 to 11, no hardware RNG, and a 48-pin package that exposes about 32 GPIO [verify against the WeAct board schematic and RM0383]. Alternatives (G4: no USB host; H7: overkill; ESP32-S3: noisy ADC and a 2.4 GHz radio beside the PA; RP2040: too few ADC pins) were rejected. The F4 family has a Renode model but that route is dropped.

The small package forces choices. Design decisions: (1) the nRF24 sits on SPI1 remapped to PB3/PB4/PB5 so that PA0 to PA7 stay ADC pins; (2) LCD and SD share SPI2 (PB13 to PB15) with separate chip selects; (3) **DECIDED (OQ-02, OQ-21): one TCA9555 I2C input expander** (U404, address 0x20 with A0 to A2 tied low, no reset pin) on I2C1 (PB6 SCL, PB7 SDA, AF4, 4.7 kohm pull-ups, 400 kHz) reads the 14 controls on its 16 inputs; P1.6 and P1.7 are spare inputs (no-connect in the schematic). The charger status and power-good lines of the earlier design no longer exist (the PowerBoost does not break them out); the host over-current line is gone too, and **USB present** goes to PC15 (section 3). You asked to keep the TCA9555 (round 4, answer 8), so the signal map and the I2C scheme are unchanged. **OPEN (no through-hole part or module found):** the TCA9555 is surface-mount only (SSOP, TSSOP, VQFN, WQFN) and no TCA9555 or PCA9555 breakout module was verified. User options: (a) buy a PCA9555 or TCA9555 breakout whose listing names the chip and brings out the pins, A0 to A2 and INT, and wire it to the same map; (b) a TSSOP-24 to DIP adapter with the TCA9555PWR soldered by you (small SMD work); (c) a DIP part such as the PCF8575 [verify], which needs a different firmware driver (you said not to rewrite for I2C unless asked). The MCP23017 (SPDIP-28) stays rejected: GPA7 and GPB7 are output-only [checked: Microchip DS20001952], leaving 14 usable inputs, which would fit the 14 controls now that charger STAT and power-good are gone, but it needs a driver rewrite, so it is listed only as a fallback. There is **no interrupt line**: the control tick polls the expander without blocking (section 7). **SD card-detect is removed** (the SD interface on the display module has no detect pin); the firmware finds the card by a mount attempt and polling, and the top bar shows an SD icon for mounted or not mounted. (4) There is **no spare MCU GPIO** (PC14, PC15 and PB1 carry NRF_CE, USB present and NRF_IRQ); the two spare expander inputs P1.6 and P1.7 are the only free inputs, and any further pin-hungry feature needs another expander on the same I2C bus (addresses 0x21 to 0x27 are free).

| Pin(s) | Function | Note |
|---|---|---|
| PA0 to PA5 | 6 gimbal axes, ADC1_IN0 to IN5 | PA0 is the board's KEY button; leave it unpopulated or desolder [verify] |
| PA6, PA7 | Pot 1, pot 2, ADC1_IN6, IN7 | |
| PB0 | Battery sense, ADC1_IN8 | |
| PA8 | Buzzer, TIM1_CH1 | |
| PA9, PA10 | USART1 program UART | ROM bootloader pins [verify AN2606] |
| PA11, PA12 | USB D-, D+ (OTG FS, host) | Shared with the Black Pill USB-C connector, see section 3 |
| PA13, PA14 | SWD | |
| PA15, PB3, PB4, PB5 | nRF24 CSN, SPI1 SCK, MISO, MOSI (AF5) | PA15 and PB3 to PB5 are free because JTAG is off [verify AF map] |
| PB6, PB7 | I2C1 SCL, SDA (AF4) to the TCA9555 at 0x20 | 4.7 kohm pull-ups to 3V3, 400 kHz; the only I2C1 pair not used by SPI1 [verify AF map] |
| PB8 | LCD backlight, TIM4_CH3 | Drives the display module `LED` pin directly through 100 ohm with a 10 kohm pull-down (the MSP1803 `LED` pin is a logic input, high = on [checked: LCDwiki]); bench-check the pin current [verify] |
| PB9, PB10, PB12, PC13 | SD CS, LCD DC, LCD CS, LCD reset | PC13 also drives the board LED |
| PB13, PB14, PB15 | SPI2 SCK, MISO, MOSI (LCD and SD) | |
| PC14 | nRF24 CE (static output) | PC14 and PC15 are low-drive pins (2 MHz, a few mA), enough for a CE line [verify]. The Black Pill boards normally carry a 32.768 kHz crystal on PC14 and PC15 [verify on your board]. We never enable the low-speed crystal (the watchdog uses the internal LSI), so for a static CE output and a pulled-up input the crystal is harmless; remove it only if you see odd CE or USB-present behaviour |
| PC15 | USB present input | From the PowerBoost `USB` pad through 68 kohm over 100 kohm (5.25 V gives 3.12 V, 4.5 V gives 2.68 V, above the 2.31 V input-high level); PC13 to PC15 are 3.3 V-only pins [verify DS10314]; no pull needed; the tick polls it |
| PB1 | nRF24 IRQ (EXTI1) | PB1 is also ADC1_IN9, unused |
| PB2 | Free (BOOT1 pull-down) | PB2 is BOOT1 and must read low at boot: R201 (100 kohm) keeps it low. The earlier host VBUS enable function is removed (host VBUS is always on) |

**Re-pin for I2C (round 3).** Removing the shift registers freed PC14, PC15 and PB1, but none of them has an I2C function, and every I2C-capable pin was taken (I2C1: SCL PB6 or PB8, SDA PB7 or PB9; I2C2: SCL PB10, SDA PB3 or PB9; I2C3: SCL PA8, SDA PB4 or PB8 [verify against DS10314]). The nRF24 CE and IRQ therefore moved from PB6 and PB7 to PC14 and PB1, and I2C1 took PB6 and PB7. CE is a static line, and IRQ works on any EXTI line (EXTI1 instead of EXTI7), so the move costs nothing in function. The schematic and this table agree. Round 4 freed PC15 again (no more host over-current line) and used it for USB present.

The final assignment is confirmed in CubeMX in Phase 0 [verify every row]. Timers: TIM1 buzzer, TIM4 backlight, TIM5 control tick (32-bit). DMA: ADC1 on DMA2 stream 0, SPI1 on DMA2 streams 2 and 3, SPI2 on DMA1 streams 3 and 4, I2C1 RX on DMA1 stream 0 and TX on stream 6 [verify the request table].

## 3. Ports

**Weird port (USB-A host), DECIDED (round 4, answers 4 and 5): VBUS is always on.** One OTG FS core is host or device, never both, and the Black Pill USB-C connector is wired to the same PA11/PA12 pins as a device port. The USB-A socket is therefore wired to those pins in forced host mode. Its 5 V comes straight from the PowerBoost 5 V rail through a **0.5 A hold PTC resettable fuse** (F501); there is no switch, no enable pin and no over-current line. A P6KE6.8A TVS (D502) on host VBUS and four 1N4148 steering diodes on D+ and D- (one to VBUS and one to GND per line, close to the connector) give through-hole ESD protection; 1N5819 or SS14-type Schottkys are not used on data lines because their capacitance is too high [verify full-speed signal quality]. The PTC can trip near 1 A, which equals the PowerBoost limit, so a faulty gamepad can brown out the whole transmitter; a 470 uF low-ESR capacitor on the 5 V rail reduces the risk, and a 0.3 A hold PTC is the alternative [verify]. The Black Pill USB-C connector is used inside the case for bench power or DFU only, and the two must never be connected at the same time. Per-device drivers are in [design-ui-profiles.md](design-ui-profiles.md) section 3.6.

**Charge port (DECIDED, round 4, answer 6).** The charge port is the PowerBoost 1000C's own micro-B connector; no extra charge-port parts. The charger is the PowerBoost's MCP73871 load-sharing charger (1 A maximum charge current). One P6KE6.8A TVS (D101) from the `USB` pad to GND gives ESD protection only; it is not over-voltage protection [verify against the charger's 6 V absolute maximum]. Charger status LEDs are not readable by the MCU, so the UI shows "USB power" from the USB-present input. The hard power switch (SW101) pulls the PowerBoost `EN` pin to GND (off, about 20 uA) and does not cut the charge path, so the cell charges while the transmitter is switched off.

**Program port, DECIDED (OQ-03).** Two ways in. (1) A UART port (J201) on the ROM bootloader (USART1, PA9/PA10 [verify AN2606]) with BOOT0 and NRST, flashed with `stm32flash` or STM32CubeProgrammer [verify versions]; a USB-serial adapter with DTR to BOOT0 and RTS to NRST gives one-command flashing. (2) A **5-pin SWD header (J202): GND, SWCLK, SWDIO, 3V3 sense, NRST**, for an ST-Link, because programming over the Black Pill USB-C has not worked for you. The 3V3 pin is **sense only**: it connects to the +3V3 rail through a 1 kohm series resistor (R203) so the ST-Link can read the target voltage (its sense input is high impedance [verify]). It never powers the board and cannot back-feed the rails, so you can flash while the board runs from the battery or while it is off with the battery switch open, and the laptop is never loaded by the board. With the board off the sense pin reads 0 V, and some ST-Link software then refuses to connect; use connect-under-reset or disable the voltage check [verify]. NRST lets the ST-Link reset the MCU. **Never connect an ST-Link 3V3 output wire to this header or to the Black Pill's own P3 header** (U1 pad 41 is the board's 3V3 net); power the board from the battery or the charge port. The receiver follows the same rule: its programming adapter (USB-serial or ISP) must not feed 5 V into a pack-powered receiver; unplug the pack while the Nano is connected over USB, or put a Schottky diode in the BEC output [verify]. Optional later (Phase 5d): firmware update from the SD card with a 16 KB bootloader (appendix A6).

**Black Pill 3V3 and USB-C power (finding, superseded OQ-38, now OQ-44).** The PowerBoost 5 V rail feeds the Black Pill 5V pins (U1 pads 18 and 40). The Black Pill's own regulator (ME6231A33M3G on V3.1 [checked: WeAct release notes]; current rating of this variant not found, so treat it as 300 mA or less and measure its temperature [verify]) makes 3.3 V and U1 pads 20, 38 and 41 are now **outputs** that feed the +3V3 rail (ST7735, TCA9555, pull-ups, the VDDA ferrite). The 3.3 V load without the radio is about 61 mA typical and about 226 mA peak, which is within 300 mA. The Black Pill has a Schottky (D4) between its USB-C VBUS and its 5V pin, so feeding the 5V pin while USB-C is plugged does not back-feed the PC [checked: release notes; orientation not read, [verify]]. **Leave the V3.1 bottom solder pad open** (it bridges that diode so USB-C can source 5 V). **Policy: the Black Pill USB-C stays unused while the PowerBoost is on**, and while the PowerBoost is switched off the Black Pill USB-C must not be plugged in, because the Black Pill would put about 4.7 V on the PowerBoost output and Adafruit says not to apply voltage to the output while it is disabled [checked: Adafruit pinouts page]. The radio rail `+3V3_RF` is made by a separate through-hole regulator (MCP1702-3302E/TO, section 5) and is never connected to the Black Pill 3V3 pins, so the MCU does not share the radio's 3.3 V rail; both 3.3 V rails do share the 5 V rail, which is why the ripple and ADC-noise gates in section 5 matter.

## 4. Analog and battery measurement

**DECIDED (OQ-29).** Potentiometers are fed from the same filtered 3.3 V as VDDA so reference error cancels (ratiometric). Per input: 100 ohm plus 100 nF at the pin, 12-bit ADC in DMA scan mode, 16x oversampling, median of 3, slew limit. VREFINT corrects the battery reading. The Black Pill's VDDA is tied to its 3.3 V rail, probably through a ferrite [verify]; Phase 0 measures ADC noise on the board and adds a filtered feed if the noise is too high.

Battery sense: 100k/100k divider from the PowerBoost **`VS`** pin (the cell voltage with no USB, about 5 V with USB present), 100 nF, ADC on PB0 (values in appendix A8). The divider is not behind the hard power switch, so it draws about 21 uA from the cell all the time; the PowerBoost off-state draw is about 20 uA, so a switched-off transmitter drains about 40 uA. The reading is ignored while USB present (PC15) is set (`VS` then sits at the charger output), and a charging icon replaces the percent. Percent is per cell with a 1 s average and a lookup table, clamped to 100 % at or above 4.20 V; the measured voltage can also be shown on screen (setting "Show battery voltage", see [design-ui-profiles.md](design-ui-profiles.md) section 3.7); warning at 3.3 V per cell and 15 %, red alarm below 5 %, protection cut-off about 3.0 V. The PowerBoost LBO pin (3.2 V) is not used: it is pulled up to the cell voltage (not 3.3 V safe) and the ADC reading already covers it.

**DECIDED (OQ-36): the battery scale is a one-time factory calibration.** `battery_cal_q15` lives in a protected `FactoryRecord` in the flash key-value store (appendix A5), two copies with sequence numbers, copied forward on compaction, never touched by reset, import or profile code, writable only through an unlock token from a hidden menu (Settings, About, hold left and right d-pad Down for 3 s). The factory step applies a known voltage, types it in millivolts, and presses A on the confirm dialog to apply; the scale must land in 0.9 to 1.1 or the screen says "Check divider". Without a record the scale is 1.0 and the battery icon shows "?"; nothing is blocked. Stick calibration stays user-redoable; the first-time stick wizard may also be run at the factory.

## 5. Power (1S)

**DECIDED (OQ-07, cell count): 1S Li-ion/LiPo.** **DECIDED (OQ-07): a protected 1S cell bank of about 2000 mAh.** Runtime at the budget below is **about 15.3 h** (about 13 h with the backlight at full brightness); it was about 21 h with the earlier buck-boost design. You accepted the shorter runtime (round 4, answer 1). A standard 18650 is usually 2600 to 3500 mAh [verify], which wins the time back. **You supply your own cell and protection board; the design treats them as a generic protected 1S cell** (4.2 V full, about 3.0 V protection cut-off). The cell peak is about 1.5 A (all loads at 3.3 V on a 3.3 V cell plus a gamepad), so **the protected cell must pass at least 2 A**. The 2S option from v4 is removed.

**DECIDED (OQ-44, replaces OQ-38; round 3 and 4 answers):** the power chain is one module and one regulator.

1. **Adafruit PowerBoost 1000C** (#2465) does charging, load sharing, the 1S boost to a 5 V rail (5.0 to 5.2 V, 1 A maximum [checked: Adafruit]) and the charge port (its micro-B). It replaces the BQ24074 charger, the TPS63000 buck-boost, the TPS63060 5 V boost, the TLV75533 and TPS7A2033 LDOs and the USB charge connector of the earlier design.
2. **Black Pill onboard regulator** makes the MCU 3.3 V rail from the 5 V pin (section 3).
3. **MCP1702-3302E/TO** (TO-92, 250 mA, 2 uA quiescent, 13.2 V maximum input [checked: Microchip]) makes `+3V3_RF` for the radio. It is chosen over the 5 V adapter board with an AMS1117 because it gives the more stable output (round 4, answer 2): a 5 mA AMS1117 clone with unknown output-capacitor behaviour is a known source of droop with PA/LNA modules [checked: EEVblog and Arduino forum threads]. The adapter board is the documented fallback. The LDO input has a ferrite bead (FB301) and 10 uF; the output has 10 uF at the LDO and **220 uF 10 V low-ESR plus 100 nF at the module** on the same net. 220 uF is outside the datasheet's 1 to 22 uF range for ceramic output capacitors, so confirm the LDO does not oscillate with a scope on the output during a TX burst; if it rings, use 100 uF or add 0.47 ohm in series [verify].
4. The hard power switch SW101 pulls the PowerBoost `EN` pin to GND to turn it off. A series switch would also cut the charge path.
5. Your earlier concern (OQ-38: keep radio noise to a minimum, the MCU must not share the radio rail) is met by separate 3.3 V regulators (Black Pill regulator for the MCU and MCP1702 for the radio, the radio one behind a ferrite), but both hang off one switched 5 V rail with PowerBoost switching ripple (about 700 kHz [verify]), so ripple at the module and ADC noise are Phase 0 gates (below).

Proven-project check (round 4, "borrow from existing projects"): TheDIYGuy999's RC transmitter feeds the radio from its own linear regulator (LM1117-3.3) off the battery rail with 3.3 uF, 10 uF and 100 nF at the module; its STM32 version limits PA power unless a separate 3.3 V supply exists; the RF24 library notes say PA/LNA modules need a stable supply with a capacitor at the module; and a forum report fixed a sagging module with 220 uF across its supply. Sources are in `.agents/tasks/power-simplification-report.md` section 2.

```mermaid
flowchart LR
  USB["PowerBoost micro-B charge port"] --> PB["PowerBoost 1000C"]
  CELL["Protected 1S cell, 2 A or more"] <--> PB
  SW["Power switch, EN to GND"] -.-> PB
  PB --> V5["5 V rail, 470 uF"]
  PB -->|"VS"| DIV["Divider 100k and 100k"] --> ADC["PB0 battery sense"]
  PB -->|"USB pad, 68k and 100k"| UPR["PC15 USB present"]
  V5 --> BP["Black Pill 5V pin, onboard 3.3 V regulator"] --> LOGIC["3V3: MCU, ST7735, TCA9555, buzzer driver"]
  V5 --> FB["Ferrite and 10 uF"] --> LDO["MCP1702 3.3 V"] --> PA["nRF24 PA/LNA with 220 uF and 100 nF"]
  V5 --> SD["microSD SPI module, 5 V"]
  V5 --> PTC["0.5 A PTC"] --> USBH["USB-A host VBUS, always on"]
```

Current budget (estimates, [verify] against the chosen parts): MCU at 100 MHz about 30 mA typical and 45 peak; ST7735 with backlight 25 and 45 (the module backlight is 38.2 mA at full brightness [checked: LCDwiki]); SD 2 and 100; TCA9555, I2C pull-ups and pot resistors 4 and 6; buzzer 0 and 30; nRF24 PA module about 13 average (8.4 % TX at about 115 mA plus RX at about 45 mA) and 130 peak. Rail total about **74 mA typical, 356 mA peak at 3.3 V**. Every 3.3 V load now passes through a linear regulator from the 5 V rail, so the 5 V rail carries the same current: 74 mA x 5.1 V is about 377 mW. From the cell (PowerBoost about 88 % [verify the light-load figure], about 2 mA of fixed overhead): about **117 mA** at 3.7 V, so 2000 mAh x 0.9 / 117 mA is **about 15.3 h** [estimate]. With the backlight at full brightness the cell current is about 138 mA and the runtime about 13 h. A gamepad adds about 160 mA to about 795 mA at the cell (100 to 500 mA at 5 V) [verify the pad's draw]. Peak: the 5 V rail carries 356 mA plus 500 mA from the gamepad, about 860 mA, under the PowerBoost 1 A limit; at the cell that is about 1.5 A at 3.3 V.

Capacitors and layout: 470 uF low-ESR on the 5 V rail at the PowerBoost output (it also rides through gamepad plug-in and PTC transients). Radio: 220 uF 10 V low-ESR electrolytic plus 100 nF at the module pins (130 mA x 50 us = 6.5 uC droops 220 uF by about 30 mV), 10 uF in and out of the LDO. Keep the PowerBoost inductor and its loop away from the antenna feed, the radio and the gimbal traces; one ground plane. **Phase 0 gates (kept and extended):** (1) radio-rail ripple under TX below 50 mV peak-to-peak and no droop below 3.1 V [verify module minimum]; (2) no LDO oscillation with the 220 uF; (3) ADC noise: measure the PB0 and gimbal channels with the radio transmitting and the backlight on, because the MCU 3.3 V now comes from a linear regulator on the same switched 5 V rail; add a filtered feed if the noise is too high. Power switch: EN to GND on the PowerBoost. Protection (over-discharge, over-current, short) is mandatory and comes only from your protected cell, because the PowerBoost does not protect the cell from over-discharge. If the protection trips, the cell usually needs a charger connected to reset [verify], and the transmitter cannot run from USB alone.


**DECIDED (OQ-24):** you handle the enclosure and mechanical design. The module's own antenna is used, and the hard power switch stays (now on the PowerBoost `EN` pin instead of between the cell and the regulators). The schematic still carries an SMA bulkhead J301 from the earlier recommendation; it stays until you decide whether to keep it. The U.FL jumper J302 (a small SMD part) is removed.

## 6. Receiver (Nano class)

**DECIDED (OQ-40):** Arduino Nano class (ATmega328P, 5 V, 16 MHz); a 3.3 V Pro Mini is the alternative. The nRF24L01+ inputs tolerate 5 V while its VDD is 2.7 to 3.3 V, so no level shifter; its MISO and IRQ high level has no guaranteed margin against the ATmega's input-high level, so measure it (appendix A10). The radio gets its own 3.3 V LDO, the same **MCP1702-3302E/TO** (TO-92) as the transmitter, because the Nano 3V3 pin is too weak for a PA module. **DECIDED (round 4, answer 3): the receiver assumes a standard nRF24L01+ module without PA/LNA, but the schematic accommodates a PA/LNA module** (same 2x4 socket; fit the longer module and keep the antenna clear). The LDO input has a ferrite bead and 10 uF, the output has 10 uF at the LDO and 220 uF 10 V plus 100 nF at the module, the same values as the transmitter so the shopping list merges. The Schottky between the BEC and the logic rail is a 1N5819 (DO-41, through hole). Eight servo outputs come from the Servo library on Timer1 (0.5 us ticks, 1000 to 2000 us clamp, 50 Hz frame); no pulses until the first valid packet; failsafe after 500 ms. EEPROM holds bind trio, failsafe values and voltage scale (appendix A4). Pin map: appendix A10. The receiver schematic is in `hardware/receiver/` (single sheet, ERC clean).

**DECIDED (OQ-05):** 10 channels in the packet, 8 servo outputs, CH9 and CH10 as on/off digital outputs on A4 and A5 (high above 0 with 10 % hysteresis), because the default map puts the two toggles on CH9 and CH10. Alternatives: ignore CH9 and CH10, or an 8-channel packet (saves no bytes). The Bind screen shows "8 outputs" from `rx_caps`. The receiver firmware is generic: a board-capability layer (pin map, servo output count, sense divider, cell range) selects the target, so a board with 10 PWM outputs needs no change to the shared code.

**Receiver power and voltage sense (DECIDED, OQ-27, OQ-37).** The receiver monitors the **battery pack that feeds it**, 2S to 4S (16.8 V maximum). A **5 V buck BEC** sits between the pack and the Nano, because a Nano's onboard regulator must not be fed from 4S; the BEC must accept at least 20 V in with margin for transients and supply the Nano, the radio LDO and the servo rail you choose [verify the part]. The receiver reports voltage **only if a divider is fitted**. The divider is taken from the pack **before** the BEC: **100 kohm over 6.2 kohm** on A0 against the internal 1.1 V reference (1.0 to 1.2 V across parts [checked]). The ratio is 0.0584, so 16.8 V gives 0.981 V, which stays under the lowest allowed reference (1.0 V); a ratio of 1/16 would clip on a part with a 1.0 V reference. Resolution is about 18 mV per count. The source impedance is about 5.8 kohm, so a 100 nF capacitor at the pin keeps the reading stable [verify], and the divider draws about 160 uA from a full 4S pack. The one-time scale (OQ-37) absorbs the reference and resistor tolerance. **Cell count is auto-detected at power-up** as `n = ceil(pack_mv / 4250)` and must give at least 2.5 V per cell, else the pack counts as too low. The 3S and 4S ranges overlap (a 3S pack is 9.0 to 12.6 V, a 4S pack 12.0 to 16.8 V), so the detector takes the **lowest count whose per-cell voltage does not exceed 4.25 V**, and a 4S pack below about 12.75 V (under 3.2 V per cell, already nearly empty) reads as 3S. A user override `cell_count_override` (2, 3 or 4) in receiver EEPROM, set from the transmitter's receiver screen, removes the ambiguity; a 4S user should set it. The **low-voltage warning is 3.3 V per cell** (your choice), sent as the `low voltage` flag together with the pack voltage in millivolts. The calibrate command and its safety rules are in [design-radio-link.md](design-radio-link.md) section 7.

## 7. Firmware runtime

**DECIDED (OQ-21): bare-metal, interrupt-driven, no RTOS.** The nRF24 has its own bus (SPI1), so a full-screen LCD refresh (40,960 bytes; at 10.5 MHz about 31 ms, at 21 MHz about 16 ms if the panel accepts it [verify]) never delays a radio transaction. LCD and SD share SPI2 behind one lock. Refresh runs in 16-row strips.

| Priority | Context | Does | Must never |
|---|---|---|---|
| 1 | nRF24 IRQ (EXTI1) and SPI1 DMA complete | Advance the non-blocking nRF24 state machine (`Idle`, `WritingPayload`, `WaitingForIrq`, `ReadingAck`) | Block or call FatFs |
| 2 | TIM5 tick (10 ms), ADC DMA complete | Pend PendSV; flip the ADC half buffer | Do other work |
| 3 | **PendSV control tick** | Swap `Settings` if a commit is pending; consume the last I2C expander read and start the next, read USB present on PC15, read ADC; debounce; run pipeline; build and start the packet; feed IWDG; supervise UI heartbeat | Wait on SD, LCD, USB or flash; allocate; exceed 150 us |
| 6, 7, 8 | USB OTG, SPI2 DMA, SysTick | Stack work, completion flags, 1 ms counter | |
| thread | Main loop | UI, animations, FatFs, USB host task, tone queue, KV store | Hold SPI1 |

SD, USB and LCD drawing never run in PendSV, so a 300 ms SD write cannot delay the tick. The UI never edits what the tick reads: `Settings` lives in two static buffers; the UI fills the inactive one, sets `pending`, and the tick swaps with one atomic store at the start of the next tick. Button events (20 ms debounce, repeat after 400 ms then every 100 ms; there are no long-press actions except the power-on boot combinations) go through a 32-entry single-producer ring to the UI.

**Input expander polling (DECIDED, OQ-02).** Every tick the control tick starts one non-blocking read of the TCA9555 input registers (command 0x00, two data bytes; only P0.0 to P1.5 are used, P1.6 and P1.7 are spare and masked, I2C1 with DMA, about 125 us on the wire at 400 kHz, so it is never waited for) and the next tick consumes the result, so a control change reaches the pipeline one tick (10 ms) later. A control state must read the same on two consecutive samples (20 ms) to count. A transfer that is not finished within 2 ms is aborted, the bus is cleared (up to 9 SCL pulses and a STOP) and the previous state is kept; after 3 consecutive failures buttons read as released, toggles and triggers keep their last value, the top bar shows "INPUT BUS FAULT", `i2c_fault` counts in System telemetry, and the radio keeps transmitting. A good read clears the fault. No interrupt line is used, and the tick never blocks on the bus. The first valid read completes before the first packet is built.

**Radio fault policy.** A fault is three consecutive ticks with STATUS 0x00 or 0xFF, or the state machine forced to `Idle` with no `TX_DS` or `MAX_RT`. A lost packet (`MAX_RT`) is not a fault. Recovery: CE low, power down 5 ms, reload every register, flush FIFOs, read back `RF_SETUP` and `CONFIG`. After the third bad tick the TX dot goes red, the critical alarm sounds and the screen shows "RADIO FAULT". Retry every 100 ms, then every second after 10 failures; success returns to green with a short tone. Tested with a fake `IRadio`.

**Watchdog.** IWDG 100 ms nominal, fed only by the tick; the LSI tolerance is wide so the real timeout is about 70 to 190 ms [verify]. If the main loop heartbeat stalls for 2 s, the supervisor stores a magic value in no-init RAM and resets deliberately.

**DECIDED (OQ-32), option (b): resume in flight.** After an IWDG, brown-out or UI-hang reset the transmitter resumes transmitting at once (gap about 235 ms against the 500 ms failsafe), using a CRC-guarded two-slot mirror of `Settings` in no-init RAM, and stops resuming after 3 resets in 10 s. Power-on, NRST and user reboots are normal starts: they run the startup checks and then transmit as soon as core init is done, with no mute (design-radio-link.md section 6). Flag order, mirror rules and the outage budget are in appendix A7 [verify the F4 reset flags]. Pass level at the bench: packet gap at most 300 ms at the receiver (Phase 1), and from Phase 2 the receiver failsafe flag never sets.

**Build (DECIDED, OQ-22).** C++17 without exceptions or RTTI, CMake with arm-none-eabi-gcc, STM32 HAL/LL, FatFs, a small JSON library, TinyUSB host, GoogleTest on the host, SDL2 for the GUI emulator, a small custom widget layer (not LVGL), `-ffp-contract=off` on host builds. Integer maths only on the hot path.
