# Buzzer bring-up test (throwaway, not the main firmware)
Plays the Flintstones theme once after power-up or reset, with the volume dropping every 4 notes. The ST7735 shows which note and volume step is playing. Afterwards it shows DONE and stays silent.
Checks the passive piezo buzzer on PA8 (TIM1_CH1) and how loudness changes with PWM duty.

Wiring and results are user-reported or unverified. The buzzer wiring was reported by the user (2026-12-22). This code has been built but not run on hardware.

## Wiring (docs/design-hardware.md)
| Signal | Pin |
|---|---|
| BUZZ | PA8, TIM1_CH1 |
| SPI2 SCK / MISO / MOSI | PB13 / PB14 / PB15 |
| LCD_CS, LCD_DC, LCD_RST | PB12, PB10, PC13 |
| LCD_BL | PB8 (driven high) |
| SD_CS | PB9 (driven high, SD deselected, shared bus) |

No other pins are touched. No serial output.

## Build and flash
```
cd tools/bringup/buzzer_test
pio run                 # build (full path ~/.platformio/penv/bin/pio if pio is not on PATH)
pio run -t upload       # flash with ST-Link
```
Panel variant: `TFT_TAB_BLACK` in `platformio.ini`, same as `sd_image_test` [verify]. Change to `TFT_TAB_GREEN` or `TFT_TAB_RED` if the picture is shifted.

## Reading the display (160x128 landscape)
| Area | Meaning |
|---|---|
| Large yellow text | Note name and octave (G6, C7) |
| Cyan, right of it | Frequency in Hz |
| Green line `Vol n/18 duty x.x%` | Volume step (1 is loudest) and PWM duty |
| Green bar | Shrinks one segment per step |
| White text | Lyric line / phrase name |
| `Note n/73` and cyan bar | Progress |
| `DONE` | Finished, buzzer silent |

The screen is updated while the buzzer is silent, just before each note starts.

## Volume steps
Volume is the PWM duty on TIM1_CH1. 50 % is loudest on a piezo, lower duty is quieter. The compare value is computed from the timer period for each note and is at least 1 count.
The volume drops one step every `NOTES_PER_STEP` = 4 notes (in `src/melody.h`). With 73 notes and 18 steps the last note plays at step 18.

| Step | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|
| Duty % | 50 | 36 | 26 | 19 | 14 | 10 | 7.2 | 5.2 | 3.8 |

| Step | 10 | 11 | 12 | 13 | 14 | 15 | 16 | 17 | 18 |
|---|---|---|---|---|---|---|---|---|---|
| Duty % | 2.8 | 2.0 | 1.5 | 1.1 | 0.8 | 0.6 | 0.4 | 0.3 | 0.2 |

## Octave mapping
Plain letters use octave 6 and a `5` suffix means one octave up (octave 7). This keeps the tune between about 1 and 2.4 kHz, where a piezo is loud.

| Token | C | D | E | F | G | A | B |
|---|---|---|---|---|---|---|---|
| Plain (octave 6, Hz) | 1047 | 1175 | 1319 | 1397 | 1568 | 1760 | 1976 |
| With `5` (octave 7, Hz) | 2094 | 2350 | 2638 | 2794 | 3136 | 3520 | 3952 |

The phrases come from the user's note list. `G - C` is a falling fourth (G6 to C6).

## Rhythm
Notes are 200 ms with a 60 ms silent gap at the end. The last note of each phrase is 450 ms, with a 150 ms pause after each phrase. The rhythm was not given, so it is a simple guess. All timings and the phrase table are in `src/melody.h`.

## Expected behavior
1. About 0.5 s of silence after boot, backlight on, static layout drawn.
2. The theme plays once, getting quieter every 4 notes.
3. `DONE` appears and the buzzer is silent (TIM1 paused, PA8 low). The MCU idles in WFI.

## What to listen for
- Each volume step audibly quieter than the previous. The last steps (below about 1 %) may be nearly inaudible. Tell me which step you can no longer hear, and the table can be adjusted.
- The tune is recognisable and the pitch is sensible.
- No hiss or click from the display updates between notes.

## [verify] on the bench
- Buzzer is passive (an active buzzer plays a fixed tone and ignores frequency).
- Real loudness per step, and any series resistor or driver on the real board.
- Panel tab variant and backlight polarity.
