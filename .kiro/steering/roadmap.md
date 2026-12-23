---
inclusion: always
---
# Roadmap discipline

Authoritative: `docs/design-roadmap.md` section 1 (v5). Read it before starting any work.

## Rules
- Before any task, check this file and `docs/design-roadmap.md`.
- Do only work that belongs to the current phase unless the user explicitly approves otherwise.
- If a request belongs to a later phase or is not in the roadmap, say so and ask before doing it.
- Do not add features that are not in the roadmap or `docs/design-future-features.md` scope.
- When a phase's exit criteria look met, ask the user before advancing, then update "Current status".
- Freeze rule: packet format and `Settings` layout freeze at Phase 1 exit (later-gated fields present at defaults, appendix A5). Later changes bump schema and protocol version with a migration.
- Phases 4 and 5a to 5d run in parallel after Phase 3. Numbers (30 min, 2 %, 500 ms, 300 m, 50 mV) are proposed defaults.

## Current status (edit this section when it changes)
Per user, 2026-12-12: confirmed **late Phase 0** (supersedes the 2026-12-11 "entered Phase 1" remark). Phase 1 starts only after the Phase 0 exit and the user's approval.
- Wired to the Black Pill: buttons, joysticks, pots (inputs), PCA9555 expander breakout (OQ-02 module choice: user is using a PCA9555 breakout; record in docs), battery circuitry.
- Wired since (user, 2026-12-22): TFT screen and SD card module, passive buzzer on PA8 (`tools/bringup/buzzer_test/` written and builds; plays the Flintstones theme once with stepped volume and a TFT readout). User, 2026-12-23: the nRF24L01 radio works and all bring-up tests worked fine (user-reported, not agent-verified).
- User confirmed 2026-12-22: "SD card comms work" (user-reported, not independently verified), using `tools/bringup/sd_image_test/`.
- USB HID host spike (OQ-47) result **GO** (user-reported 2026-12-23): J502 stays and the bottom shell can proceed with it. Devices are logged in design-ui-profiles.md section 3.6 "Tested USB devices" (an arcade controller with a digital joystick and 8 extra buttons was added). Phase 5a proper is unchanged (entry Phase 3 exit).
- Decided 2026-12-23 (OQ-48, user): buzzer volume is a user setting 0 to 100 %, default 50 % (100 % is loud), mapped to 0 to 50 % PWM duty (50 % duty is the loudest on the piezo); never above 50 % duty. `GlobalCfg.volume` must carry this before the Phase 1 `Settings` freeze.
- Display (user, 2026-12-23): `display_rotation` 0 is the correct orientation; 180 [verify]. Program port: an extension of the SWD upload pins already in use; pinout [verify].
- Phase 0 exit items done (user-reported): expander inputs, gimbal axes, pots and VBAT sense read (`tools/bringup/input_test/`, logs over USB CDC, not the UART log the exit criteria name); SD comms; radio works; bring-up tests pass; USB host GO.
- **Phase 0 exit items now look largely met by user report. Awaiting the user's decision on advancing to Phase 1 (do not advance without it).** Still unconfirmed or unmeasured: radio rail ripple under 50 mV p-p and no LDO oscillation, ADC noise with radio active, USART1 UART log, SWD flash with battery on, blink, host build and CI, ST7735 at rotation 180, TCA9555 stuck-bus test, Nano logic-level check, Black Pill USB-C and 3V3 check, crystal on PC14/PC15, USB 5 V brown-out with the radio running. Numeric radio readback (250 kbps) and register read are covered by `radio_test` if the user ran it [verify].
- No main firmware exists in the repo yet. Hardware is KiCad only.

## Phases (design-roadmap.md)
### 0 Decisions and bring-up (entry: none)
- Goal: resolve Phase 0 OQs (02, 07, 21, 22, 24, 44, 45); dev setup, repo and CMake skeleton, HAL interfaces, host test harness.
- Pulled-forward spike (OQ-47): USB HID host test in `tools/bringup/usb_input_test`, result go or no-go. Does not start 5a.
- Confirm pin map in CubeMX (I2C1 on PB6/PB7, PC14/PC15 as GPIO, 32.768 kHz crystal on PC14/PC15 removed or confirmed absent).
- TCA9555 read at 400 kHz with injected stuck-bus test; radio-rail ripple and ADC noise; Nano logic-level check; Black Pill USB-C and 3V3 check; choose TCA9555 module (OQ-02).
- Exit: blink, UART log, SWD flash with battery on, nRF24 register read (250 kbps readback), ST7735 text in both rotations, SD mounts, expander inputs read; radio rail under 50 mV p-p with 220 uF and no LDO oscillation; ADC noise OK with radio active; host build and CI pass.
### 1 Core link (entry: Phase 0 exit; OQ-05, 08, 14, 16, 19, 23, 25, 29-35 decided)
- Scope: all inputs scanned and calibrated; 100 Hz packets on a fixed channel; DEFAULT map; text screen with channel values and TX dot; buzzer beeps; onboard calibration with minimal key-value store; display rotation and boot combo; radio starts at power-up; watchdog and reset policy; IRQ-driven nRF24 state machine; four radio profiles and power table; bare Nano receiver with DEV constants. GUI emulator skeleton in parallel.
- Exit: each control moves the right channel; radio transmits within about 1 s of power-up until muted; 100 Hz stable 30 min; range baseline 300 m; unplugging screen or SD does not affect TX; resume gap at most 300 ms; power table filled; display flips blind; packet format and `Settings` freeze.
### 2 Receiver, telemetry, battery (entry: Phase 1 exit; OQ-11, 15, 26, 27)
- Scope: Nano receiver with 8 servo outputs and CH9/CH10; failsafe; bind with capability flags; ACK telemetry; voltage only if divider fitted; receiver calibrate command; battery divider and percent; factory record and hidden Factory screen; top bar.
- Exit: servos track smoothly; failsafe at 500 ms; resume test leaves failsafe unset; battery and receiver voltage within 2 % of a meter; no divider means no readout; RX dot verified against a dead receiver MCU; bind survives power cycles and two models; boot without SD still binds; failsafe block confirmed.
### 3 Mapping, rates, profiles (entry: Phase 2 exit; OQ-12, 13, 18)
- Scope: pipeline stage policy; map, reverse, trim, rates/expo with live curve preview, endpoints; menus; DEFAULT; JSON profiles, 50 slots, atomic writes, schema versioning; Import from SD; safe mode.
- Exit: stage tests pass; save and reload reproduces channel output exactly (host equals ARM); pulling SD leaves TX unaffected; corrupt file falls back to DEFAULT; bad map refuses the profile.
### 4 UI polish and emulator parity (entry: Phase 3 exit; OQ-14 full, 17)
- Scope: theme, widgets, transitions, mascot placeholders and sprites, GIF converter, tunes; emulator shows every screen.
- Exit: emulator and hardware show the same screens; animation never causes a missed tick (measured).
### 5a USB HID host (entry: Phase 3 exit)
- Scope: TinyUSB host spike on F411 (pulled forward to Phase 0, OQ-47; entry unchanged), `UsbInputDriver` and registry, `GenericHidDriver`, DualShock and DualSense quirks, per-device calibration, unplug safety.
- Exit: HID pad drives a servo through the full pipeline; hot-unplug applies failsafe preset; unknown device listed unsupported.
### 5b Xbox drivers (entry: 5a exit)
- Scope: `Xbox360WiredDriver`, then a time-boxed `XboxOneGipDriver` spike.
- Exit: Xbox 360 pad uses canonical layout; a failed GIP spike is dropped without side effects.
### 5c Hopping (entry: Phase 3 exit; OQ-09 deferred here)
- Scope: table hopping and sweep behind `RadioLink`, after the OQ-09 root-cause review.
- Exit: hopping beats a fixed channel in a noisy-band test, or stays off by default; reacquisition time recorded.
### 5d Optional extras (entry: Phase 4 exit; OQ-03 option d)
- Scope: SD firmware update with a 16 KB bootloader.
- Exit: independent, removable without touching the core.

## Risks (R1-R16, full table in design-roadmap.md section 4)
- High impact: R1 nRF24 PA unstable from noisy supply; R3 Black Pill has no spare GPIO; R6 display DMA stalls radio; R8 flash erase stalls tick; R11 battery safety; R13 resume loop or wrong model on air.
- Also: R2 hopping, R4 Black Pill USB-C vs weird port, R5 ADC noise, R7 Xbox One GIP, R10 regulatory, R12 clone nRF24, R14 Nano logic margin, R15 upside-down screen, R16 animation scope creep.

## Known inconsistencies
- Roadmap Phase 0 PowerBoost mention fixed 2026-12-23 (power is XL63000 plus IP2312, OQ-46); HANDOVER.md power text may still say PowerBoost in places.
- Working-tree docs are newer than the last commit (2026-11-23); `docs/design-roadmap.md` has uncommitted edits. Prefer the working tree.
