# USB HID host bring-up test (throwaway, not the main firmware)
Go/no-go test for the USB-A host port J502 and USB host on the STM32F411. Run it before the bottom
shell is designed, because keeping or dropping J502 changes the enclosure (OQ-47, OQ-24).
This pulls the TinyUSB host spike forward from Phase 5a for that decision only. It does not start
Phase 5a (entry stays Phase 3 exit). Everything is shown on the TFT: no serial, UART or USB CDC. Flash over SWD (ST-Link).
Reads any USB HID device (gamepad, joystick, keyboard, mouse) from its report descriptor and shows
every input live, like a gamepad tester.

## Wiring (docs/design-hardware.md section 3, netlist of hardware/transmitter/transmitter.kicad_sch)
| Signal | Pin |
|---|---|
| USB D- / D+ (J502 pins 2 / 3, via D505/D506 and D503/D504 1N4148 clamps) | PA11 / PA12 (AF10, OTG FS) |
| J502 pin 1 VBUS (net `HOST_VBUS`) | `+5V` rail through F501 (0.5 A PTC), TVS D502, C504 100 uF. Always on. |
| SPI2 SCK / MISO / MOSI (LCD and SD shared) | PB13 / PB14 / PB15 (AF5) |
| LCD_CS / LCD_DC / LCD_RST / LCD_BL | PB12 / PB10 / PC13 / PB8 |
| SD_CS, NRF_CSN | PB9, PA15, both driven high (SD and radio not used here) |
PA9 (VBUS sense) and PA10 (ID) are not used by this test. They are the UART1 program port pins in the
main design. VBUS sensing is disabled (`NOVBUSSENS`, `VBUSASEN`/`VBUSBSEN` cleared, same as the ST HAL with
sensing off) and host mode is forced (`FHMOD`, done by TinyUSB), so no ID pin is needed [verify RM0383 GCCFG on the bench].
There is no VBUS enable GPIO and no over-current input (no spare GPIO; P1.6 and P1.7 are inputs only).
The test assumes VBUS is on whenever the 5 V rail is on, and says so on screen.
All pin constants are in `include/pins.h`.

**Warning:** never plug the Black Pill USB-C while testing J502. It shares PA11/PA12 and its VBUS is not
isolated from the 5 V rail (back-feed risk). Flash with the ST-Link over SWD and power the board from the
battery or the ST-Link 5 V as in the other bring-up tests. A device drawing more than the PTC holds (0.5 A)
or the 1S cell and XL63000 can deliver will brown out the board [verify]. Expected pad current is 100 to 500 mA [verify].

## Build and flash
```
cd tools/bringup/usb_input_test
pio run                 # build
pio run -t upload       # flash with ST-Link
```
Libraries are pinned (Adafruit GFX 1.11.9, ST7735 1.10.4) like `../sd_image_test`. Panel tab variant and
backlight polarity: see `../tft_test/README.md` (`-D TFT_TAB_GREEN`, `-D BL_ON_LEVEL=LOW`).
TinyUSB 0.19.0 (MIT, commit 331c263) is vendored in `lib/tinyusb` (host stack, HID host class,
Synopsys DWC2 port for STM32, no RTOS) with three local patches in `hcd_dwc2.c` (search `LOCAL PATCH`): channel
multi count 1 (without it a periodic/interrupt channel never sends a token), HFIR 5999 for low speed (6 MHz PHY clock,
the 0.19.0 code left the full-speed value, giving an 8 ms frame), and debug globals read by the diagnostics lines.
Upstream master has the first two fixes. Reason: it is not in the PlatformIO package set, 0.19.0 has the
enumeration descriptor callbacks needed for the class list, and a vendored copy builds offline and stays pinned.
Hubs are not supported (`CFG_TUH_HUB 0`, one device).

## What you see
1. Splash for 2 s with the back-feed warning. The USB host core is already running during the splash.
2. Status screen (before a HID device is OK). Green = done, yellow = in progress or note, red = fail, grey = not reached:
| Row | Meaning |
|---|---|
| `USB core: init ok` | `tuh_init` succeeded. `INIT FAILED` means the OTG core did not start. |
| `VBUS: always-on 5V (assumed)` | Reminder that the test cannot switch or sense VBUS. |
| `Attach: none / yes` | Port connect event (D+ or D- pulled up by a device). |
| `Enum: ...` | Step reached: attach, device desc, config desc, mounted. |
| `Addr n  FS 12M` | Assigned address and speed. |
| `VID:PID xxxx:xxxx` | From the device descriptor. Sony (054C) is marked: DualShock 4 and DualSense use the generic HID path [verify]. |
| `Mfr:` / `Prod:` | Strings, or `n/a` when the device has none or the read failed. |
| `Class: HID VEND ...` | Interface classes (alternate setting 0). |
3. Verdict row (bottom of the status screen):
| Verdict | Meaning |
|---|---|
| `NO DEVICE` | Nothing attached. The test returns here on unplug and detects a new device without a reset. |
| `ENUMERATING...` | Attach seen, enumeration running (up to 4 s). |
| `ENUM FAIL <step>` | No progress for 4 s. `<step>` is the step that did not complete: `DEVICE DESC`, `CONFIG DESC`, `SET CONFIG` or `HID MOUNT`. `DEVICE DESC` points at wiring, VBUS or D+/D- signal quality. Replug to retry. |
| `DEVICE OK, NOT HID` | Enumerated but no HID interface. Flagged unsupported. `XBOX360 (needs 5b driver)` (vendor 0xFF/0x5D/0x01), `XBOX ONE GIP (needs 5b drv)` (vendor 0xFF/0x47) and `HUB (not supported)` are named. These drivers are Phase 5b and are not implemented. |
| `HID REPORT DESC PARSE FAIL` | The report descriptor could not be parsed (cut off item) or was larger than 1024 bytes (`HID DESC TOO BIG`). |
| `HID OK` | A HID interface mounted and its descriptor parsed. The live view replaces the status screen. |
4. Live view (one compact screen, no buttons needed), redrawn only where values change, about 30 frames per second maximum:
   - Header: `VID:PID product`. Second row: `HID OK i1/2 4ax 12b 123/s` (interface 1 of 2, axes, buttons, reports per second).
   - Up to 8 axes, one row each: label (X Y Z Rx Ry Rz Sl Di Wh, simulation controls Acc Brk Thr Rud Str), bar, raw value and -100..+100 %.
     Bars with a negative minimum fill from the centre, others from the left.
   - Hat switch as text (N NE E SE S SW W NW, `-` released), up to 2 hats. Truncation tags `AX>8`, `BTN>32`, `FLD>64`, `RPT>8`.
   - Button grid, up to 32 boxes in 2 rows. Box 1 to 9 show `1`..`9`, then `A` = 10, `B` = 11 ... `W` = 32. Lit = pressed.
   - Three small diagnostics rows at the bottom (grey, red when something failed). They are on screen even when no report ever arrives:
     1. `LS 81 M8 B10 0.0 SI+ POLL` = port speed (`LS` low, `FS` full), interrupt IN endpoint address (hex, `--` none), wMaxPacketSize `M`,
        bInterval `B` in ms, interface subclass.protocol (`1.1` boot keyboard, `1.2` boot mouse, `0.0` none), SET_IDLE(0) result
        (`+` OK, `!` failed or stalled, `?` not done yet), mode. Mode `INT` = reports come from the interrupt endpoint.
        `POLL` (yellow) = no interrupt report arrived 300 ms after arming, so the test asks the device for its input report with a
        GET_REPORT control request every 15 ms (one request at a time, over the same control pipe that enumeration used).
        The first interrupt report switches the mode back to `INT` for good.
     2. `A12/0 r1 xS P4/0 XHNA` = `A` calls of `tuh_hid_receive_report` / how many returned false, `r` its last return value (`1` true, `0` false, `-` never called),
        `x` result of the last transfer on the interrupt channel (`S` success, `F` failed, `T` stalled, `O` timeout, `-` none yet),
        `P` polled GET_REPORT answers ok / failed, then the host channel flags seen on the interrupt channel since mount:
        `X` transfer complete, `H` halted, `S` stall, `N` NAK, `A` ACK, `Y` NYET, `T` transaction error, `B` babble, `F` frame overrun, `D` data toggle error.
        Counts stop at 999.
     3. `RRRRR LL+ HHHHHHHHHHHHHHHH` = reports received since attach (interrupt and polled, modulo 100000),
        last report length in bytes, receive-arm result (`+` OK, `!` FAIL and the row turns red, `?` never tried), first 8 raw bytes in hex.
     Troubleshooting when values do not move:
     - Mode `POLL`, `RRRRR` counts up, bars move: the decode path and the device are fine and the interrupt endpoint path is broken. Report the `x`/flags of row 2.
     - Row 2 flags `N` only (no `X`, no `T`): the device NAKs every IN token, it has nothing to send. Move the controls. If the bars still do not move in `POLL` either, the device only reports on a vendor command.
     - No flags at all, `A` > 0: no token was ever sent or answered (scheduling, speed or clock). Report row 1 and 2.
     - `T` (transaction error) or `F`/`B`: bus-level errors; check the cable, the 48 MHz clock and whether the speed on row 1 matches the device (a low-speed joystick must show `LS`).
     - `S` (stall): the endpoint rejects the transfer. Report `SI`, subclass and protocol.
     - `P` second number rises: GET_REPORT fails too. Report it with the VID:PID.
     - `RRRRR` stays 0 in `INT`, `r0` / `A` fails: the endpoint could not be armed (glue or endpoint problem).
     - `RRRRR` counts up but the hex never changes = the device sends constant data (check it in a PC gamepad tester).
     - hex changes but the bars do not = decoder or descriptor mismatch, compare the length `LL` with the descriptor's report size (and report ID byte).
     - `LL` = 0 = the transfer failed. The `/s` rate in the summary row is the number of reports that decoded.
   - Mouse: relative X, Y, wheel as running sum and last delta, plus buttons. Keyboard: pressed key names (`A`, `Enter`, `LShift`, `F5`).
   - A device with several HID interfaces (for example keyboard + mouse): the view switches between interfaces with known inputs every 3 s.
   - A HID device with no recognised inputs (vendor-only reports) shows `HID OK, no known inputs` and the first raw report bytes.
Hot-plug: unplug returns to `NO DEVICE`; a new device is enumerated without a reset.

## Supported and unsupported
- Supported: any HID class device with a report descriptor of 1024 bytes or less, through the generic parser (joysticks, gamepads, keyboards, mice, report IDs, several interfaces).
  DualShock 4 and DualSense are handled by the generic parser; their vendor-specific parts are skipped [verify on hardware].
- Detected only (no driver): Xbox 360 wired pad, Xbox One (GIP). Phase 5b.
- Low-speed devices plugged straight into J502 are supported (the host switches the PHY clock to 6 MHz). Not supported: hubs, USB devices without a HID interface, low-speed devices behind hubs.
- Limits: 64 fields, 8 axes shown, 32 buttons shown, 8 report IDs, 4 HID interfaces, 8 interfaces in the class list. Overflow is shown on screen, never a crash.

## Host check
`.agents/tasks/usb-input-test/host_check/build.sh` compiles only `hid_parser`, `hid_report`, `hid_names` and `usb_classify`
(no Arduino, no TinyUSB) with sanitizers and checks real descriptors (joystick, gamepad, boot keyboard, boot mouse, report IDs, signed fields, flight controller, a Genius 3-axis 4-button low-speed joystick fed like polled GET_REPORT answers) and the endpoint facts read from the configuration descriptor.

## GO / NO-GO checklist (bench, the decision is yours)
- [ ] (a) The pad enumerates reliably: 10 of 10 plug-ins reach `HID OK` (also with the pad plugged in before power-up).
- [ ] (b) All gamepad inputs show: every axis, hat and button reacts, compared with a gamepad tester on a PC.
- [ ] (c) Hot-unplug returns to `NO DEVICE` and re-plug works without a reset.
- [ ] (d) The 5 V rail does not brown out with the pad attached (screen stays stable, no resets); repeat later with the radio running [verify].
- [ ] (e) The J502 connector position fits the shell plan (OQ-24, you handle the enclosure).
All five pass = GO (keep J502 and continue to Phase 5a later). A hard fail in (a) to (d) that wiring or the PTC cannot fix = NO-GO (drop J502 before the shell is designed).
Record the result in `docs/open-questions.md` OQ-47.
