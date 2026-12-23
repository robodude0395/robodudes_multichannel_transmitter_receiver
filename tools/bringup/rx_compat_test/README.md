# rx_compat_test

Throwaway bench firmware. It reads this transmitter's gimbal and buttons and sends them, in the
**old receiver's own packet format**, to the receiver from
<https://github.com/robodude0395/stingymans-malenki-nano> (read at commit `5d2c93a`). It is not the
project's packet format and does not touch the `Settings` layout. Not tested on hardware: it was
built (`pio run`) and the packet code was checked on the host only.

## Receiver facts (repo `stingymans-malenki-nano`)

| Item | Value | Source |
|---|---|---|
| Receiver board | SparkFun Pro Micro 5 V (ATmega32U4), env `rx`. Not a Nano. | `platformio.ini:127-132` |
| Library | RF24 (TMRh20) 1.4.11 | `platformio.ini:107,135` |
| Receiver nRF pins | CE D7, CSN D8, SCK D15, MOSI D16, MISO D14, IRQ not used | `src/rx/main.cpp:21-26,46-47` |
| Channel | 50 (2450 MHz) | `include/radio_config.h:32` |
| Data rate | 0 = **1 Mbps** (header comment in `rx/main.cpp:3` says 250 kbps, stale) | `radio_config.h:51,67` |
| PA level | 3 (MAX); not a wire parameter | `radio_config.h:41,68` |
| CRC | 16 bit | `radio_config.h:66` |
| Auto-ack | on | `radio_config.h:70` |
| Payloads | dynamic, ACK payloads enabled. RX accepts only width 8. | `radio_config.h:71-72`, `rx/main.cpp:202-207` |
| Retries | ARD 3 (1000 us), ARC 4 | `radio_config.h:60-61,73` |
| Address | 5 bytes, from `TX_ID` (default `0x5EED1234`): `72 38 8C C2 69`. RX `openReadingPipe(1, addr)`, TX `openWritingPipe(addr)`. | `link_protocol.h:105-112`, `rx/main.cpp:193`, `tx/main.cpp:118` |
| Packet | 8 bytes packed, little endian: `u16 idTag, u8 seq, u8 hopIdx(0), i8 speed, i8 turn, u8 flags(bit0 button), u8 crc8` | `link_protocol.h:119-127` |
| CRC-8 | poly 0x07, MSB first, init = key (`0xC9` for default ID), over bytes 0..6 | `link_protocol.h:145-160` |
| Range | speed and turn -100..100, 0 = neutral. Out of range packets are rejected. | `link_protocol.h:162-168` |
| Outputs | CH1 D9 = speed, CH2 D10 = turn, 1500 + 5*v us, 50 Hz | `rx/main.cpp:225`, `link_protocol.h:199-204` |
| Rate | 100 Hz (10 ms) | `radio_config.h:56` |
| Failsafe | no valid packet for 200 ms: 1500 us (default) or pulses off. No outputs until the first valid packet. | `rx/main.cpp:12,53-60,263-271` |
| ACK payload | 4 bytes: `u8 idTagLo, u8 seqEcho, u8 linkQuality, u8 flags(bit0 failsafe, bit1 acquire)` | `link_protocol.h:129-134`, `rx/main.cpp:179-187` |
| Hopping | `hop[]` is derived but unused. Fixed channel. | `radio_config.h:3`, `rx/main.cpp:3` |

## Mapping (edit the constants at the top of `src/main.cpp`)

| Receiver field | Transmitter source | Constants |
|---|---|---|
| speed | AXIS2 = PA1 (gimbal 1 Y) | `SPEED_AXIS`, `SPEED_INVERT` |
| turn | AXIS1 = PA0 (gimbal 1 X) | `TURN_AXIS`, `TURN_INVERT` |
| flags bit0 | STICK_BTN_L (expander P0.0) | `BUTTON_BIT` |
| hopIdx | 0 | - |

Which gimbal is "1" and the stick directions are `[verify]` in the project (`input_test/visualizer.py`).
The receiver has only two channels, so pots, triggers, toggles and d-pads are unused.
Scaling: centre is averaged over 0.6 to 1.0 s after power-up, deadband +-88 counts (12-bit), each side
scaled on its own to +-100. The PA0 board KEY button hazard still applies (leave it unpopulated).

Safe start: neutral (0, 0, no button) for the first 1 s, while the radio is not ready, and until the
stick centre was measured within 1500..2600 counts (otherwise it retries). Send `c` + Enter on the
serial port to repeat this.

## Wiring (receiver side)

Pro Micro: CE D7, CSN D8, SCK D15, MOSI D16, MISO D14, nRF VCC on its own 3.3 V with 10 to 100 uF, ESC or servo
signals on D9 and D10, common GND. The transmitter side is the radio already wired for `radio_test`.
The transmitter radio stays on `+3V3_RF`.

## Build, flash, monitor

```
cd tools/bringup/rx_compat_test
pio run                       # build
pio run -t upload             # ST-Link (SWD)
pio device monitor            # USB-C CDC, /dev/ttyACM*
cat /dev/ttyACM0 | python3 check_packet.py      # verify CRC and fields of each line (pio monitor cannot be piped)
g++ -std=c++17 host_selftest.cpp -o /tmp/st && /tmp/st   # host check of address, tag, key and packet bytes
```

## Test with the receiver

1. Both boards use the same `TX_ID`. Defaults match (`0x5EED1234`). If you changed it in the receiver, change `TX_ID` in `src/link_compat.h` and `check_packet.py`.
2. Power the receiver, then the transmitter with the sticks released. Log shows `SAFE` for 1 s, then `LIVE`.
3. Receiver LED goes solid, its serial shows `LINKED`. Log shows `ack=Y` and `| RX echo=.. lq=..`.
4. Without a receiver the log shows `ack=N arc=4` and `RX no telemetry`.
5. Move the stick: speed and turn follow in the log and as 1000..2000 us on D9/D10. Releasing the transmitter power makes the receiver failsafe after 200 ms.
6. Bench PA level is 1 (`RADIO_PA`) to avoid overloading the receiver at close range.

Log example: `TX seq=7 spd=50 trn=-50 btn=1 LIVE pkt=9E55070032CE01C2 ack=Y arc=0 win=20/20 io=ok | RX echo=6 lq=100 fs=0 acq=0`

## Open points `[verify]`

- The receiver you built "once for a small bot" may be the older Nano build (`env:robot`, `src/robot`), which is commented out and not in the repo. Its packet format is unknown. This tool matches the current Pro Micro `rx` code only.
- Address byte order: the same byte array goes to `TX_ADDR` and `RX_ADDR_P0` as RF24 does (first array byte on SPI first). Both sides therefore agree as long as both use RF24 1.4.x. Not verified on air.
- Data rate: code says 1 Mbps, comments say 250 kbps. If the receiver was built with `-D RADIO_DATA_RATE=2` or another `TX_ID` or `RADIO_CHANNEL`, change `link_compat.h` and `radioInit()` (`RF_SETUP`) to match.
- Clone nRF24 modules: the receiver chose 1 Mbps for them.
- The radio is configured by direct register writes (no RF24 library) to reuse `nrf24.h`; behaviour should match RF24 `begin()` plus `radioApplyCommonConfig()` but is untested on air.
