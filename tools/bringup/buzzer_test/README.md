# Buzzer bring-up test (throwaway, not the main firmware)
Plays the Flintstones theme once after power-up or reset, then does nothing.
Checks the passive piezo buzzer on PA8 (TIM1_CH1).
## Wiring (docs/design-hardware.md)
| Signal | Pin |
|---|---|
| BUZZ | PA8, TIM1_CH1 |
The buzzer wiring is user-reported (2026-12-22) and not independently verified.
## Build and flash
```
cd tools/bringup/buzzer_test
pio run                 # build
pio run -t upload       # flash with ST-Link
```
## Expected behavior
1. About 0.5 s of silence after boot.
2. The theme plays once (about 112 bpm, 50 % duty PWM at each note frequency).
3. Afterwards the MCU idles in a WFI loop, TIM1 stopped and PA8 low (silent).
The note transcription in `src/melody.h` is approximate and may not match the original tune exactly.
## [verify] on the bench
- Buzzer is passive (an active buzzer plays a fixed tone regardless of frequency).
- Loudness and pitch accuracy; any series resistor or driver on the real board.
