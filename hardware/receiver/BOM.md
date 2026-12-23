# Bill of Materials (receiver)

- Generated: 2026-12-08
- Source: `hardware/receiver/receiver.kicad_sch` (all sheets)
- Regenerate: `python3 hardware/tools/make_bom.py receiver`

## Summary

| Section | Lines | Parts |
|---|---|---|
| Modules | 1 | 1 |
| ICs | 3 | 3 |
| Resistors | 2 | 2 |
| Capacitors | 6 | 6 |
| Inductors and ferrites | 1 | 1 |
| Diodes and transistors | 1 | 1 |
| Connectors | 10 | 10 |
| Switches | 1 | 1 |
| **Total** | **25** | **25** |

## Modules

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 1 | nRF24L01+ (standard, no PA/LNA) | 2x4 socket; PA/LNA module is a fit option (longer, keep antenna clear) | U4 | Connector_PinSocket_2.54mm:PinSocket_2x04_P2.54mm_Vertical |

## ICs

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 1 | 5V BEC | Buck BEC, 5 V, input >= 20 V [verify part] | U1 | - |
| 1 | Arduino Nano | Arduino Nano v3 class board | U2 | Module:Arduino_Nano |
| 1 | MCP1702-3302E/TO | 3.3 V 250 mA LDO for the radio, TO-92 | U3 | Package_TO_SOT_THT:TO-92_Inline |

## Resistors

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 1 | 5.1k | Divider bottom, 1% | R2 | - |
| 1 | 100k | Divider top, 1% | R1 | - |

## Capacitors

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 1 | 100nF | ADC input capacitor | C2 | - |
| 1 | 100nF | Radio decoupling at the module | C7 | - |
| 1 | 10uF | LDO input | C3 | - |
| 1 | 10uF | LDO output | C5 | - |
| 1 | 220uF 10V | Radio bulk capacitor at the module, low-ESR radial, same part as TX C304 [verify LDO stability] | C6 | - |
| 1 | 470uF 10V | Servo rail bulk capacitor [verify] | C1 | - |

## Inductors and ferrites

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 1 | Ferrite 600R@100MHz | Axial ferrite bead, filters BEC ripple for the radio LDO, same part as TX FB301 | FB1 | - |

## Diodes and transistors

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 1 | 1N5819 | 1N5819 Schottky (DO-41, through hole): keeps USB 5 V from back-feeding the BEC. RX only, TX has no diode of this type | D1 | - |

## Connectors

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 1 | CH9 CH10 digital | On/off outputs A4 (CH9) and A5 (CH10) | J10 | - |
| 1 | Pack 2S-4S (+, -) | Battery pack connector (XT30 or JST) | J1 | - |
| 1 | Servo 1 | Servo header: pin 1 GND, pin 2 +5V, pin 3 signal | J2 | - |
| 1 | Servo 2 | Servo header: pin 1 GND, pin 2 +5V, pin 3 signal | J3 | - |
| 1 | Servo 3 | Servo header: pin 1 GND, pin 2 +5V, pin 3 signal | J4 | - |
| 1 | Servo 4 | Servo header: pin 1 GND, pin 2 +5V, pin 3 signal | J5 | - |
| 1 | Servo 5 | Servo header: pin 1 GND, pin 2 +5V, pin 3 signal | J6 | - |
| 1 | Servo 6 | Servo header: pin 1 GND, pin 2 +5V, pin 3 signal | J7 | - |
| 1 | Servo 7 | Servo header: pin 1 GND, pin 2 +5V, pin 3 signal | J8 | - |
| 1 | Servo 8 | Servo header: pin 1 GND, pin 2 +5V, pin 3 signal | J9 | - |

## Switches

| Qty | Value | Description | References | Footprint |
|---|---|---|---|---|
| 1 | Bind | Bind button, A3 to GND (internal pull-up) | SW1 | - |
