// Bench test: drives the OLD receiver of github.com/robodude0395/stingymans-malenki-nano
// (SparkFun Pro Micro, 2 PWM outputs) from this transmitter's gimbal and buttons.
// Throwaway. It uses the OLD receiver's 8-byte packet (link_compat.h), NOT the project's own
// packet format or Settings. Arduino STM32 core, no RTOS, no dynamic allocation.
//
// ---------------------------------------------------------------------------------------------
// MAPPING TABLE (edit the constants just below to change it; nothing else needs touching)
//   Receiver field   Source on this transmitter                     Constants
//   speed (-100..100) AXIS2 = PA1, gimbal 1 Y (forward/back)         SPEED_AXIS, SPEED_INVERT
//   turn  (-100..100) AXIS1 = PA0, gimbal 1 X (left/right)           TURN_AXIS,  TURN_INVERT
//   flags bit0        STICK_BTN_L = expander P0.0 (gimbal 1 button)  BUTTON_BIT
//   hopIdx            always 0 (receiver runs one fixed channel)
//   Unused here: twist axes, pots, triggers, toggles, d-pads (the receiver has only 2 channels).
// Axis numbers are indexes 0..5 into AXIS1..AXIS6 = PA0..PA5. Which gimbal is "1" and the
// stick directions are still [verify] in the project, so flip *_INVERT if a stick feels backwards.
// Receiver output: CH1 (D9) = speed, CH2 (D10) = turn, 1000..2000 us, 1500 us = 0.
// ---------------------------------------------------------------------------------------------
//
// Radio: nRF24 set up like the receiver's radioApplyCommonConfig(): 1 Mbps, CRC16, auto-ack,
// dynamic payloads, ACK payloads, ARD 3 / ARC 4, channel 50, 5-byte address from TX_ID. TX role.
// Safe start: neutral (0, 0, no button) for the first 1 s after power-up or after the 'c' command,
// and whenever the stick centre is not valid. The stick centre is averaged during that second,
// so keep the sticks released.
//
// Log  : USB CDC on the Black Pill USB-C (PA11/PA12), /dev/ttyACM*, about 5 Hz. Bench-only.
//        Do not use together with the USB-A host port J502.
// SPI1 : PB3 SCK, PB4 MISO, PB5 MOSI, CSN PA15, CE PC14 (see nrf24.h). I2C1: PB6/PB7, TCA9555 0x20.
// LED  : PC13 (active low), on while the receiver ACKs.
// USB command: "c" + Enter = restart safe start and re-measure the stick centre.
#include <Arduino.h>
#include <Wire.h>
#include <stdio.h>
#include "link_compat.h"
#include "nrf24.h"
using namespace nrf24;

// ---- Mapping (see table above) ----
static const uint8_t SPEED_AXIS = 1;      // AXIS2 = PA1
static const bool SPEED_INVERT = false;
static const uint8_t TURN_AXIS = 0;       // AXIS1 = PA0
static const bool TURN_INVERT = false;
static const uint8_t BUTTON_BIT = 0;      // expander bit 0 = STICK_BTN_L (active low)

// ---- Tuning ----
static const uint32_t SAFE_START_MS = 1000;   // neutral output at least this long
static const uint32_t CENTER_SAMPLE_FROM_MS = 600;  // average the centre from here to SAFE_START_MS
static const int DEADBAND = 88;               // 12-bit counts, same as the receiver TX's +-22 of 10-bit
static const int EDGE = 100;                  // counts short of the rail that already give +-100
static const int CENTER_MIN = 1500, CENTER_MAX = 2600;  // outside this the stick is not at rest
static const uint32_t LOG_PERIOD_MS = 200;    // 5 Hz
// 0..3 like RF24 (-18/-12/-6/0 dBm at the chip). 2 = -6 dBm at the chip, about +14 dBm after a 20 dBm PA module [verify].
// 3 on a PA/LNA module is about +20 dBm conducted and can exceed the EU 20 dBm EIRP limit once antenna gain is added. Not legal advice.
static const uint8_t RADIO_PA = 2;

// 0 = do not touch I2C at all (two-stick test, no expander fitted). 1 = read the TCA9555 for the button flag.
static const bool USE_EXPANDER = false;
static const uint8_t TCA_ADDR = 0x20;
static const uint32_t AXIS_PINS[6] = {PA2, PA1, PA0, PA3, PA4, PA5};
static const uint8_t LED_PIN = PC13;

static LinkParams lnk;
static uint8_t txAddr[5];
static bool radioOk = false;
static bool expanderOk = false;
static uint16_t ioWord = 0xFFFF;  // active low, all released

static uint32_t safeStartMs = 0;
static int centerAcc[6];
static uint16_t centerN = 0;
static int center[6];
static bool centerValid = false;

static uint8_t seq = 0;
static uint32_t sentWin = 0, ackWin = 0;
static bool lastAcked = false;
static uint8_t lastArc = 0;
static bool haveAck = false;
static AckPacket lastAck;
static uint32_t lastAckMs = 0;
static bool ackBadId = false;
static bool everAckPayload = false;

static bool readExpander(uint16_t& word) {
  Wire.beginTransmission(TCA_ADDR);
  Wire.write((uint8_t)0x00);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)TCA_ADDR, 2) != 2) return false;
  uint8_t lo = Wire.read();
  uint8_t hi = Wire.read();
  word = (uint16_t)(hi << 8) | lo;
  return true;
}

// Configure the nRF24 as the receiver does, then read the key registers back.
static bool radioInit() {
  ce(false);
  write_reg(REG_CONFIG, 0x0C);  // EN_CRC, CRCO (16 bit), power down
  delay(5);
  write_reg(REG_SETUP_AW, 0x03);                                  // 5-byte address
  write_reg(REG_EN_AA, 0x3F);                                     // auto-ack, all pipes (RF24 default)
  write_reg(REG_EN_RXADDR, 0x03);                                 // pipe 0 and 1 (RF24 default)
  write_reg(REG_SETUP_RETR, (uint8_t)((RADIO_ARD << 4) | RADIO_ARC));
  write_reg(REG_RF_CH, RADIO_CHANNEL);
  write_reg(REG_RF_SETUP, (uint8_t)(RADIO_PA << 1));              // 1 Mbps (DR bits 0), PA level
  uint8_t feat[1] = {0x06};                                       // EN_DPL | EN_ACK_PAY
  write_buf(REG_FEATURE, feat, 1);
  write_reg(REG_DYNPD, 0x3F);
  write_buf(REG_TX_ADDR, txAddr, 5);                              // LSByte first, as RF24 does
  write_buf(REG_RX_ADDR_P0, txAddr, 5);                           // pipe 0 receives the ACK
  cmd(FLUSH_TX);
  cmd(FLUSH_RX);
  write_reg(REG_STATUS, 0x70);
  write_reg(REG_CONFIG, 0x0E);  // + PWR_UP, PTX
  delay(5);
  uint8_t a[5];
  read_buf(REG_TX_ADDR, a, 5);
  return read_reg(REG_CONFIG) == 0x0E && read_reg(REG_RF_CH) == RADIO_CHANNEL &&
         read_reg(REG_SETUP_RETR) == ((RADIO_ARD << 4) | RADIO_ARC) &&
         read_reg(REG_FEATURE) == 0x06 && read_reg(REG_DYNPD) == 0x3F && !memcmp(a, txAddr, 5);
}

// Send one packet and wait for TX_DS or MAX_RT. Parses an ACK payload if one came back.
static void radioSend(const CommandPacket& p) {
  write_reg(REG_STATUS, 0x70);
  transfer(W_TX_PAYLOAD, (const uint8_t*)&p, nullptr, sizeof(p));
  ce(true);
  uint32_t t0 = micros();
  uint8_t st = 0;
  do {
    st = status();
  } while (!(st & (ST_TX_DS | ST_MAX_RT)) && (micros() - t0) < 12000);
  ce(false);
  lastAcked = (st & ST_TX_DS) != 0;
  lastArc = read_reg(REG_OBSERVE_TX) & 0x0F;
  if (!lastAcked) cmd(FLUSH_TX);  // MAX_RT or timeout: drop the stuck payload
  for (uint8_t n = 0; n < 3 && !(read_reg(REG_FIFO_STATUS) & 0x01); n++) {  // RX FIFO not empty
    uint8_t w = 0;
    transfer(R_RX_PL_WID, nullptr, &w, 1);
    if (w != sizeof(AckPacket)) {
      cmd(FLUSH_RX);
      break;
    }
    AckPacket a;
    transfer(R_RX_PAYLOAD, nullptr, (uint8_t*)&a, sizeof(a));
    everAckPayload = true;
    if (a.idTagLo == (uint8_t)(lnk.idTag & 0xFF)) {
      lastAck = a;
      haveAck = true;
      ackBadId = false;
      lastAckMs = millis();
    } else {
      ackBadId = true;  // another pair's receiver answered
    }
  }
  write_reg(REG_STATUS, 0x70);
}

// Raw 12-bit axis -> -100..100 using the measured centre. Both sides scale on their own.
static int8_t scaleAxis(int raw, int c, bool invert) {
  int lo = c - DEADBAND, hi = c + DEADBAND, v;
  if (raw >= lo && raw <= hi) v = 0;
  else if (raw > hi) v = (int)((int32_t)(raw - hi) * 100 / (4095 - EDGE - hi));
  else v = -(int)((int32_t)(lo - raw) * 100 / (lo - EDGE));
  if (v > 100) v = 100;
  if (v < -100) v = -100;
  return (int8_t)(invert ? -v : v);
}

static void restartSafeStart() {
  safeStartMs = millis();
  centerN = 0;
  for (uint8_t i = 0; i < 6; i++) centerAcc[i] = 0;
  centerValid = false;
}

static void handleSerial() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == 'c' || c == 'C') {
      restartSafeStart();
      Serial.println("RECENTER: neutral for 1 s, keep sticks released");
    }
  }
}

void setup() {
  Serial.begin(115200);  // baud ignored over USB CDC
  uint32_t t0 = millis();
  while (!Serial && (millis() - t0) < 5000) {}
  delay(200);
  Serial.println();
  Serial.println("=== RX compat test: stingymans-malenki-nano receiver ===");
  Serial.println("Old receiver packet, ch50, 1 Mbps, CRC16, auto-ack, dyn payload, ack payload.");
  Serial.println("Neutral output for the first 1 s.");

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);
  analogReadResolution(12);
  if (USE_EXPANDER) {
    Wire.setSDA(PB7);
    Wire.setSCL(PB6);
    Wire.begin();
    Wire.setClock(400000);
    Wire.setTimeout(10);
    uint16_t w;
    expanderOk = readExpander(w);
    if (expanderOk) ioWord = w;
    Serial.println(expanderOk ? "TCA9555 at 0x20: OK" : "WARN: TCA9555 not found, button stays released");
  } else {
    Serial.println("Expander disabled (USE_EXPANDER=0): I2C not used, button flag always 0");
  }

  deriveLinkParams(TX_ID, lnk);
  memcpy(txAddr, lnk.address, 5);
  char b[96];
  snprintf(b, sizeof(b), "LINK id=%08lX addr=%02X%02X%02X%02X%02X tag=%04X key=%02X ch=%u",
           (unsigned long)TX_ID, txAddr[0], txAddr[1], txAddr[2], txAddr[3], txAddr[4],
           (unsigned)lnk.idTag, (unsigned)lnk.key, (unsigned)RADIO_CHANNEL);
  Serial.println(b);

  nrf24::begin();
  radioOk = radioInit();
  Serial.println(radioOk ? "Radio: OK" : "ERROR: radio register readback failed (check wiring, 3.3 V)");
  restartSafeStart();
}

void loop() {
  static uint32_t nextTick = 0;
  static uint32_t nextLog = 0;
  static uint32_t nextHealth = 0;
  static int8_t speed = 0, turn = 0;
  static uint8_t flags = 0;
  static bool neutral = true;
  uint32_t nowUs = micros();
  if ((int32_t)(nowUs - nextTick) < 0) {
    handleSerial();
    return;
  }
  nextTick += PACKET_PERIOD_US;
  if ((int32_t)(nowUs - nextTick) >= 0) nextTick = nowUs + PACKET_PERIOD_US;  // overran, resync

  uint32_t nowMs = millis();
  uint32_t age = nowMs - safeStartMs;

  // Inputs
  int raw[6];
  for (uint8_t i = 0; i < 6; i++) raw[i] = analogRead(AXIS_PINS[i]);
  // A failed I2C transfer blocks for about 100 ms (HAL timeout), which would cut the packet rate to 10 Hz.
  // So while the expander is missing, retry only once per second and keep sending packets in between.
  static uint32_t nextIoTry = 0;
  if (USE_EXPANDER && (expanderOk || (int32_t)(nowMs - nextIoTry) >= 0)) {
    uint16_t w = ioWord;
    bool ok = readExpander(w);
    if (ok) ioWord = w;
    expanderOk = ok;
    if (!ok) nextIoTry = nowMs + 1000;
  }

  // Centre measurement during the end of the safe-start window
  if (!centerValid && age >= CENTER_SAMPLE_FROM_MS && age < SAFE_START_MS) {
    for (uint8_t i = 0; i < 6; i++) centerAcc[i] += raw[i];
    centerN++;
  }
  if (!centerValid && age >= SAFE_START_MS && centerN >= 8) {
    bool good = true;
    for (uint8_t i = 0; i < 6; i++) center[i] = centerAcc[i] / centerN;
    if (center[SPEED_AXIS] < CENTER_MIN || center[SPEED_AXIS] > CENTER_MAX) good = false;
    if (center[TURN_AXIS] < CENTER_MIN || center[TURN_AXIS] > CENTER_MAX) good = false;
    centerValid = good;
    if (!good) restartSafeStart();  // sticks were not at rest: try again, stay neutral
  }

  neutral = !(centerValid && age >= SAFE_START_MS && radioOk);
  if (neutral) {
    speed = 0;
    turn = 0;
    flags = 0;
  } else {
    speed = scaleAxis(raw[SPEED_AXIS], center[SPEED_AXIS], SPEED_INVERT);
    turn = scaleAxis(raw[TURN_AXIS], center[TURN_AXIS], TURN_INVERT);
    flags = (expanderOk && !(ioWord & (1u << BUTTON_BIT))) ? CMD_FLAG_BUTTON : 0;
  }

  CommandPacket p = {};
  p.seq = seq++;
  p.hopIdx = 0;
  p.speed = speed;
  p.turn = turn;
  p.flags = flags;
  sealCommandPacket(p, lnk);

  if (radioOk) {
    radioSend(p);
    sentWin++;
    if (lastAcked) ackWin++;
    digitalWrite(LED_PIN, lastAcked ? LOW : HIGH);
    if (haveAck && (nowMs - lastAckMs) > 500) haveAck = false;  // stale telemetry
  }

  // Radio health: a brownout resets the chip to defaults, so re-initialise like the receiver does.
  if ((int32_t)(nowMs - nextHealth) >= 0) {
    nextHealth = nowMs + 1000;
    if (!radioOk || read_reg(REG_RF_CH) != RADIO_CHANNEL || read_reg(REG_SETUP_RETR) != ((RADIO_ARD << 4) | RADIO_ARC)) {
      bool was = radioOk;
      radioOk = radioInit();
      Serial.println(radioOk ? (was ? "Radio re-initialised (brownout?)" : "Radio found")
                             : "ERROR: radio not responding");
    }
  }

  if ((int32_t)(nowMs - nextLog) >= 0) {
    nextLog = nowMs + LOG_PERIOD_MS;
    const uint8_t* b = (const uint8_t*)&p;
    char line[200];
    int n = snprintf(line, sizeof(line),
                     "TX seq=%u spd=%d trn=%d btn=%u %s pkt=%02X%02X%02X%02X%02X%02X%02X%02X ack=%s arc=%u win=%lu/%lu io=%s",
                     (unsigned)p.seq, (int)speed, (int)turn, (unsigned)(flags & 1),
                     neutral ? "SAFE" : "LIVE", b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7],
                     lastAcked ? "Y" : "N", (unsigned)lastArc, (unsigned long)ackWin, (unsigned long)sentWin,
                     !USE_EXPANDER ? "off" : (expanderOk ? "ok" : "ERR"));
    sentWin = ackWin = 0;
    if (haveAck) {
      n += snprintf(line + n, sizeof(line) - n, " | RX echo=%u lq=%u fs=%u acq=%u",
                    (unsigned)lastAck.seqEcho, (unsigned)lastAck.linkQuality,
                    (unsigned)(lastAck.flags & ACK_FLAG_FAILSAFE ? 1 : 0),
                    (unsigned)(lastAck.flags & ACK_FLAG_ACQUIRE ? 1 : 0));
    } else if (ackBadId) {
      n += snprintf(line + n, sizeof(line) - n, " | RX ack payload from another pair (idTag mismatch)");
    } else if (lastAcked && !everAckPayload) {
      n += snprintf(line + n, sizeof(line) - n, " | RX acked but sent no ack payload");
    } else {
      n += snprintf(line + n, sizeof(line) - n, " | RX no telemetry");
    }
    (void)n;
    Serial.println(line);
  }
  handleSerial();
}
