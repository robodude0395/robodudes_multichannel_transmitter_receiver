---
inclusion: always
---
# Product: multichannel nRF24L01 RC transmitter

Sources: `docs/design.md`, `docs/HANDOVER.md`, `docs/design-brief.md` (user's original notes, never modify), `docs/design-future-features.md`.

## What it is
- Custom RC transmitter on a WeAct STM32F411 Black Pill V3.0 with an nRF24L01+ PA/LNA radio.
- Inputs: two 3-axis gimbals (x, y, twist-yaw) each with a top button, 2 pots, 2 toggles, 2 triggers, two d-pads (8 buttons) beside the screen.
- Outputs: 1.8" ST7735 160x128 landscape TFT, microSD (JSON profiles), passive piezo buzzer, UART and SWD program port, USB-A "weird port" (host, for gamepads).
- Receiver: Arduino Nano class (ATmega328P, 5 V), 8 servo outputs, CH9/CH10 digital outputs, optional voltage telemetry.
- Packet carries 10 channels (OQ-05).
- Power: protected 1S cell (about 2000 mAh), IP2312 USB-C charger module, XL63000-5V module, series power switch, MCP1702 LDO for the radio.

## Goals in priority order (design.md)
1. Reliable core link: inputs to radio to servo.
2. Optional features that cannot break the core.
3. Pretty, easy UI with mascot and animations arriving late via placeholders.
4. GUI emulator on the desktop built from the shared UI code.
5. Phased path so GUI, Code and Testing workstreams run in parallel.

## Decisions already made (do not reopen without the user)
- nRF24 stays; ELRS and Crossfire ruled out (OQ-10).
- STM32F411 Black Pill (OQ-01). Bare-metal, interrupt-driven, no RTOS (OQ-21).
- One TCA9555 I2C expander (0x20) reads the 14 digital controls; polled, no INT line; module or adapter still OPEN (OQ-02).
- No SD card-detect; the firmware finds the card by a mount attempt.
- Radio on its own SPI1; LCD and SD share SPI2. IRQ used on both ends, polling as fallback.
- Four radio profiles: Safe, Medium, Extreme (warning and opt-in), Custom (OQ-08, 34). Not legal advice.
- Radio starts at power-up, not muted; no throttle lockout (OQ-25). Reset policy: resume at once, at most 3 resets in 10 s (OQ-32).
- Failsafe at 500 ms. Hopping deferred to Phase 5c (OQ-09).
- Button map (OQ-16): left d-pad moves the cursor, right d-pad Xbox layout (A accept, B back, X save, Y options). No long presses except boot combos.
- Buzzer volume (OQ-48): user setting 0 to 100 %, default 50 %, mapped to 0 to 50 % PWM duty (piezo is loudest at 50 % duty; 100 % volume is loud).
- `display_rotation` 0 or 180 with a blind boot combo (OQ-42).
- One-time factory calibration of battery voltage; stick calibration user-redoable (OQ-36).
- Emulator is GUI and UX only, shared UI and profile code; Renode and QEMU dropped (OQ-43).
- Packet format and `Settings` layout freeze at Phase 1 exit.
- Code practices: DRY, KISS, SOLID, decoupled features, core first. C++17 without exceptions or RTTI, CMake, arm-none-eabi-gcc, HAL/LL, FatFs, TinyUSB host, GoogleTest, SDL2 emulator, custom widget layer (not LVGL) (OQ-22).
- Testing is mostly manual on top of host unit tests (design-roadmap.md section 3).
- The user handles enclosure and mechanical design (OQ-24).

## Non-goals and deferred (design-future-features.md)
- Mixer: out of scope, no phase (OQ-20). Do not add mixer fields.
- Trainer/PPM port (OQ-06), fourth gimbal axis (OQ-28), wireless or Bluetooth gamepads (OQ-04), Renode/QEMU firmware emulation (OQ-43).
- Startup mute, throttle-high lockout, regional power cap, per-input reverse, endpoint overtravel to 120 %, Hold-Back-to-save, second expander.
- Code refactoring or cleanup pass: deferred by the user's choice.
- Later phases only: USB HID host (5a), Xbox drivers (5b), hopping (5c), SD firmware update (5d). Xbox One GIP may be dropped.

## Known inconsistencies
- `docs/HANDOVER.md` says "Phase 5 is removed" in one place and lists phases 5a to 5d elsewhere. Use design-roadmap.md (5a to 5d).
- HANDOVER and some older text still mention the PowerBoost 1000C; round 5 (OQ-46) replaced it with XL63000 plus IP2312.
