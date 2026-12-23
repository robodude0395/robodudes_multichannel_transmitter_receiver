# Radio bring-up test (throwaway)
Checks the nRF24L01+ without a receiver. Separate from the main firmware (Phase 0: "nRF24 register read, 250 kbps readback"). It uses only the radio pins below plus PC13 (LED) and USB CDC for the log. It does not touch PA0..PA7, PB0, SPI2 or I2C. No packet format, no main firmware code.
## Wiring
| Signal | Black Pill pin | Notes |
|---|---|---|
| SCK | PB3 (SPI1, AF5) | JTAG pin at reset; the HAL sets AF5 explicitly |
| MISO | PB4 (SPI1, AF5) | JTAG pin at reset |
| MOSI | PB5 (SPI1, AF5) | |
| CSN | PA15 | JTAG pin at reset |
| CE | PC14 | LSE pin on the board; LSE is never enabled by this test. 3.3 V, low drive |
| IRQ | PB1 | Only read as a level (internal pull-up). IRQ is active low |
| LED | PC13 | Active low. Also LCD_RST in the final design |
| Radio VCC | `+3V3_RF` (own MCP1702 LDO) | 3.3 V only, never the Black Pill 3V3 [verify wiring] |
SPI clock is 1 MHz, mode 0. Log goes over USB CDC on the Black Pill USB-C, same as `input_test` (bench-only). Power the board from that USB cable alone while testing. Do not use J502 (USB-A host) at the same time.
## Build, flash, monitor
```
cd tools/bringup/radio_test
pio run                      # build
pio run -t upload            # flash with an ST-Link on the SWD header (J202)
pio device monitor -p /dev/ttyACM0 -b 115200   # baud is ignored over CDC
```
Never connect an ST-Link 3V3 output to the SWD header. Build result (2026-12-12, host PlatformIO ststm32): success, flash 30336 bytes (5.8 %), RAM 4920 bytes. Not run on hardware.
## Output
The suite runs at boot and then every ~5 s. Each step prints `PASS:` or `FAIL:` with a name. Steps 4 to 6 are informational. The last line is `SUMMARY: run N pass=P fail=F RESULT=OK|FAIL`.
LED (PC13): slow blink (1 s) = last run all pass. Fast blink (100 ms) = last run had a failure.
| Step | What | Counts as pass/fail |
|---|---|---|
| 1 | Reads STATUS, CONFIG, SETUP_AW, RF_CH, RF_SETUP, SETUP_RETR and prints them with defaults | Fails if all reads are 0x00 or all 0xFF |
| 2a | RF_CH written 0, 76, 125 and read back | yes |
| 2b | TX_ADDR 5-byte patterns E7E7E7E7E7 and A55AC33C96 | yes |
| 2c | RF_SETUP 1 Mbps and 2 Mbps readback | yes |
| 2d | RF_SETUP 250 kbps (RF_DR_LOW) readback. Sticks = plus variant | yes |
| 3a | 100 TX of 32 bytes, auto-ack off, count TX_DS | needs 100/100 |
| 3b | One TX with auto-ack on and no receiver, expects MAX_RT; prints OBSERVE_TX PLOS_CNT and ARC_CNT | yes |
| 4 | PB1 high before, low at TX_DS, high after clear | info only |
| 5 | RPD scan of channels 0..125, three lines, `#` = carrier seen, `.` = quiet | info only |
| 6 | Optional constant carrier (see below) | not part of the run |
Registers keep their values across an MCU reset. The "defaults" shown in step 1 only hold after the radio loses power, so a mismatch after a re-flash is not an error. The test powers the radio down at the end of each run.
## Carrier test (optional, off by default)
Type `c` then Enter (channel 76) or `c40` then Enter (channel 40) in the monitor. It sends a constant carrier (CONT_WAVE and PLL_LOCK) for 5 s at the lowest power setting, then always switches it off and prints `carrier OFF`. It starts after the current run ends. Use it with a spectrum analyser or a second radio on RPD. A PA/LNA module still radiates; check local rules [verify].
## Failure messages and likely causes
| Message | Likely cause |
|---|---|
| `no SPI response, check wiring (CSN, MISO, power)` | Radio unpowered or LDO not at 3.3 V; MISO open (all 0x00 or 0xFF); CSN not on PA15; SCK/MOSI open; CE and CSN swapped; PB3/PB4/PA15 still in JTAG mode (should not happen: HAL sets AF) [verify]; board powered from a different ground |
| Step 1 reads all 0xFF | MISO pulled high, CSN stuck, or radio unpowered |
| Step 1 reads all 0x00 | MISO shorted to GND, or radio held in reset by low supply |
| Step 1 STATUS reads 0x0E but writes fail (2a/2b) | MOSI or SCK open or swapped |
| `2a`/`2b` mismatch | SCK/MOSI wiring, noisy supply, SPI wires too long or too close to the PA output. Twist or shield and add decoupling at the module |
| `2d` 250 kbps did not stick, 1/2 Mbps ok | Non-plus nRF24L01 or a clone chip (Si24R1 and BK2423 vary) [verify]. Not a wiring fault |
| `3a` never TX_DS | CE (PC14) not reaching the module or CE and CSN swapped; PC14 loaded by an LSE crystal on the board (remove crystal only if CE misbehaves [verify]); radio not powered up (CONFIG PWR_UP) |
| `3a` intermittent (less than 100/100) | Weak 3.3 V rail or missing 220 uF/100 nF near the module, long SPI wires |
| `3b` TX_DS instead of MAX_RT | Something is ACKing on the default address (another receiver nearby) or a clone chip that does not honour auto-ack |
| `3b` no MAX_RT | Auto-ack setup not applied (SPI writes failing), or CE not pulsing |
| Step 4 IRQ not low at TX_DS | PB1 not wired to IRQ, wrong pin, or IRQ line missing its pull-up (internal pull-up is on) |
| Step 5 all `#` | Supply noise or a faulty RPD/clone; compare with `hits=` when the radio is far from other 2.4 GHz sources |
| Step 5 all `.` for every pass | Normal in a quiet room. RPD only detects carriers above about -64 dBm |
| Nothing in the monitor | Close other programs using the port, check `/dev/ttyACM0`, check `dialout` group (see `input_test/README.md`) |
