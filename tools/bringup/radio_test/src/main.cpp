// nRF24L01+ bring-up test. Needs NO receiver. Throwaway; separate from the main firmware.
// Arduino STM32 core, USB CDC log like input_test. Phase 0: register read, 250 kbps readback.
//
// Log  : USB CDC on the Black Pill USB-C (PA11/PA12), /dev/ttyACM*. Bench-only.
// SPI1 : PB3 SCK, PB4 MISO, PB5 MOSI (AF5), 1 MHz. CSN PA15, CE PC14, IRQ PB1 (read only).
// LED  : PC13 (active low). Fast blink = last run had a failure, slow = all pass.
// Does not touch PA0..PA7, PB0, SPI2 or I2C.
// USB commands (line + Enter): "c" or "c<ch>" = 5 s constant carrier on channel ch (default 76).
#include <Arduino.h>
#include "nrf24.h"

using namespace nrf24;

static const uint8_t LED_PIN = PC13;
static const uint32_t SUITE_PERIOD_MS = 5000;
static bool lastRunFailed = false;
static uint8_t g_pass, g_fail;

static char cmdBuf[8];
static uint8_t cmdLen = 0;
static int pendingCarrier = -1;

static void hex2(uint8_t v) {
  if (v < 16) Serial.print('0');
  Serial.print(v, HEX);
}

static void result(const char* name, bool ok, const char* detail = nullptr) {
  Serial.print(ok ? "PASS: " : "FAIL: ");
  Serial.print(name);
  if (detail) { Serial.print(" - "); Serial.print(detail); }
  Serial.println();
  if (ok) g_pass++; else g_fail++;
}

static void regLine(const char* name, uint8_t reg, uint8_t expect, bool& allSame00, bool& allSameFF, bool& match) {
  uint8_t v = read_reg(reg);
  Serial.print("  "); Serial.print(name); Serial.print(" = 0x"); hex2(v);
  Serial.print(" (default 0x"); hex2(expect); Serial.println(v == expect ? ", ok)" : ", differs)");
  if (v != 0x00) allSame00 = false;
  if (v != 0xFF) allSameFF = false;
  if (v != expect) match = false;
}

// Blink LED, collect serial command characters. Called from every wait.
static void service(uint32_t period) {
  static uint32_t lastToggle = 0;
  uint32_t now = millis();
  if (now - lastToggle >= period) {
    lastToggle = now;
    digitalToggle(LED_PIN);
  }
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (cmdLen > 0 && cmdBuf[0] == 'c') {
        cmdBuf[cmdLen] = 0;
        int ch = cmdLen > 1 ? atoi(cmdBuf + 1) : 76;
        pendingCarrier = (ch < 0 || ch > 125) ? 76 : ch;
      }
      cmdLen = 0;
    } else if (cmdLen < sizeof(cmdBuf) - 1) {
      cmdBuf[cmdLen++] = c;
    }
  }
}

static void idle(uint32_t ms) {
  uint32_t t0 = millis();
  while (millis() - t0 < ms) {
    service(lastRunFailed ? 100 : 1000);
    if (pendingCarrier >= 0) return;
  }
}

// Step 1: raw register read.
static bool step1() {
  Serial.println("[1] Register read");
  bool z = true, f = true, m = true;
  uint8_t st = status();
  Serial.print("  STATUS   = 0x"); hex2(st); Serial.println(" (default 0x0E)");
  if (st != 0x00) z = false;
  if (st != 0xFF) f = false;
  regLine("CONFIG   ", REG_CONFIG, 0x08, z, f, m);
  regLine("SETUP_AW ", REG_SETUP_AW, 0x03, z, f, m);
  regLine("RF_CH    ", REG_RF_CH, 0x02, z, f, m);
  regLine("RF_SETUP ", REG_RF_SETUP, 0x0E, z, f, m);
  regLine("SETUP_RETR", REG_SETUP_RETR, 0x03, z, f, m);
  if (z || f) {
    result("1 SPI response", false, "no SPI response, check wiring (CSN, MISO, power)");
    return false;
  }
  // Defaults only hold after a power-on reset; a warm MCU reset keeps old values.
  result("1 SPI response", true, m ? "all defaults match" : "values differ from defaults (radio not power-cycled since last run? not an error by itself)");
  return true;
}

static bool regCheck(uint8_t reg, uint8_t val) {
  write_reg(reg, val);
  return read_reg(reg) == val;
}

static void step2() {
  Serial.println("[2] Write/readback");
  const uint8_t chans[3] = {0, 76, 125};
  bool ok = true;
  for (uint8_t c : chans) {
    if (!regCheck(REG_RF_CH, c)) { ok = false; Serial.print("  RF_CH readback mismatch for "); Serial.println(c); }
  }
  result("2a RF_CH 0/76/125", ok);

  const uint8_t pats[2][5] = {{0xE7, 0xE7, 0xE7, 0xE7, 0xE7}, {0xA5, 0x5A, 0xC3, 0x3C, 0x96}};
  ok = true;
  for (int p = 0; p < 2; p++) {
    uint8_t rb[5] = {0};
    write_buf(REG_TX_ADDR, pats[p], 5);
    read_buf(REG_TX_ADDR, rb, 5);
    if (memcmp(rb, pats[p], 5) != 0) {
      ok = false;
      Serial.print("  TX_ADDR pattern "); Serial.print(p); Serial.print(" read back ");
      for (int i = 0; i < 5; i++) hex2(rb[i]);
      Serial.println();
    }
  }
  result("2b TX_ADDR 5-byte patterns", ok);

  // 250 kbps = RF_DR_LOW (bit5) set, RF_DR_HIGH (bit3) clear. Power bits kept at 11.
  bool r250 = regCheck(REG_RF_SETUP, 0x26);
  bool r1m = regCheck(REG_RF_SETUP, 0x06);
  bool r2m = regCheck(REG_RF_SETUP, 0x0E);
  result("2c RF_SETUP 1 Mbps / 2 Mbps", r1m && r2m);
  if (r250) Serial.println("INFO: 250 kbps bit sticks: nRF24L01+ (plus variant)");
  else Serial.println("INFO: 250 kbps bit did NOT stick: non-plus nRF24L01 or clone");
  result("2d RF_SETUP 250 kbps readback", r250, r250 ? nullptr : "non-plus or clone chip");
}

static bool waitStatus(uint8_t mask, uint32_t timeout_us) {
  uint32_t t0 = micros();
  while (micros() - t0 < timeout_us) {
    if (status() & mask) return true;
    delayMicroseconds(50);
  }
  return false;
}

static void txPowerUp() {
  write_reg(REG_CONFIG, 0x0A);  // EN_CRC, PWR_UP, PRIM_RX = 0
  delay(5);                     // Tpd2stby up to 4.5 ms
}

static void pulseCE() {
  ce(true);
  delayMicroseconds(20);  // >= 10 us required, 15 us minimum asked for
  ce(false);
}

static void step3() {
  Serial.println("[3] Receiver-less TX");
  ce(false);
  write_reg(REG_EN_AA, 0x00);
  write_reg(REG_SETUP_RETR, 0x00);
  write_reg(REG_EN_RXADDR, 0x01);
  write_reg(REG_RF_CH, 76);
  write_reg(REG_RF_SETUP, 0x00);  // 1 Mbps, lowest power: this is only a bench test
  txPowerUp();
  uint8_t payload[32];
  for (uint8_t i = 0; i < 32; i++) payload[i] = i;
  int good = 0;
  for (int n = 0; n < 100; n++) {
    write_reg(REG_STATUS, ST_TX_DS | ST_MAX_RT);
    cmd(FLUSH_TX);
    transfer(W_TX_PAYLOAD, payload, nullptr, 32);
    pulseCE();
    if (waitStatus(ST_TX_DS, 5000)) good++;
    write_reg(REG_STATUS, ST_TX_DS);
  }
  Serial.print("  TX_DS seen "); Serial.print(good); Serial.println("/100 (auto-ack off)");
  result("3a TX_DS with auto-ack off", good == 100, good == 0 ? "never TX_DS: check CE (PC14), CONFIG PWR_UP, 3.3 V supply, PC14 LSE" : (good < 100 ? "intermittent: check 3.3 V supply and decoupling" : nullptr));

  // Auto-ack on, nobody answers: expect MAX_RT.
  write_reg(REG_EN_AA, 0x01);
  write_reg(REG_SETUP_RETR, 0x23);  // ARD 750 us, 3 retries
  write_reg(REG_STATUS, ST_TX_DS | ST_MAX_RT);
  write_reg(REG_RF_CH, 76);  // writing RF_CH also resets PLOS_CNT
  cmd(FLUSH_TX);
  transfer(W_TX_PAYLOAD, payload, nullptr, 32);
  pulseCE();
  bool rt = waitStatus(ST_MAX_RT | ST_TX_DS, 30000);
  uint8_t st = status();
  uint8_t obs = read_reg(REG_OBSERVE_TX);
  Serial.print("  STATUS=0x"); hex2(st);
  Serial.print(" OBSERVE_TX=0x"); hex2(obs);
  Serial.print(" PLOS_CNT="); Serial.print(obs >> 4);
  Serial.print(" ARC_CNT="); Serial.println(obs & 0x0F);
  bool maxrt = rt && (st & ST_MAX_RT);
  result("3b MAX_RT with auto-ack on", maxrt,
         maxrt ? nullptr : ((st & ST_TX_DS) ? "TX_DS got ACKed: a receiver is answering, or something else is on this address" : "no MAX_RT within 30 ms"));
  cmd(FLUSH_TX);
  write_reg(REG_STATUS, ST_MAX_RT | ST_TX_DS);
  write_reg(REG_EN_AA, 0x00);
  write_reg(REG_SETUP_RETR, 0x00);
}

// Step 4: IRQ pin (active low). Informational.
static void step4() {
  Serial.println("[4] IRQ pin PB1 (informational)");
  uint8_t payload[32] = {0};
  write_reg(REG_STATUS, ST_TX_DS | ST_MAX_RT);
  cmd(FLUSH_TX);
  bool before = digitalRead(PIN_IRQ);
  transfer(W_TX_PAYLOAD, payload, nullptr, 32);
  pulseCE();
  bool gotDs = waitStatus(ST_TX_DS, 5000);
  bool low = digitalRead(PIN_IRQ) == LOW;
  write_reg(REG_STATUS, ST_TX_DS);
  delayMicroseconds(10);
  bool after = digitalRead(PIN_IRQ);
  bool ok = gotDs && before && low && after;
  Serial.print("  before="); Serial.print(before); Serial.print(" at TX_DS="); Serial.print(low ? "low" : "high");
  Serial.print(" after clear="); Serial.println(after);
  Serial.println(ok ? "INFO: IRQ pin OK" : "INFO: IRQ pin did not behave (check PB1 wiring and pull-up) [verify]; not counted as a failure");
}

// Step 5: RPD carrier scan. Informational.
static void step5() {
  Serial.println("[5] 2.4 GHz scan, channels 0..125 ('#' = carrier seen, '.' = quiet) (informational)");
  write_reg(REG_EN_AA, 0x00);
  write_reg(REG_RF_SETUP, 0x06);
  write_reg(REG_CONFIG, 0x0B);  // PWR_UP, PRIM_RX, CRC
  delay(5);
  ce(true);
  for (int pass = 0; pass < 3; pass++) {
    char line[127];
    int hits = 0;
    for (int ch = 0; ch <= 125; ch++) {
      write_reg(REG_RF_CH, ch);
      delayMicroseconds(200);
      bool hit = read_reg(REG_RPD) & 1;
      line[ch] = hit ? '#' : '.';
      hits += hit;
    }
    line[126] = 0;
    Serial.print("  "); Serial.print(line); Serial.print("  hits="); Serial.println(hits);
  }
  ce(false);
  write_reg(REG_CONFIG, 0x0A);
}

// Step 6: optional constant carrier, 5 s. Always ends with carrier off.
static void carrier(int ch) {
  Serial.print("[6] Constant carrier on channel "); Serial.print(ch); Serial.println(" for 5 s (low power)");
  ce(false);
  write_reg(REG_CONFIG, 0x0A);
  delay(5);
  write_reg(REG_RF_CH, ch);
  write_reg(REG_RF_SETUP, 0x90);  // CONT_WAVE | PLL_LOCK, lowest power
  ce(true);
  uint32_t t0 = millis();
  while (millis() - t0 < 5000) service(50);
  ce(false);
  write_reg(REG_RF_SETUP, 0x06);  // clears CONT_WAVE and PLL_LOCK
  write_reg(REG_CONFIG, 0x08);    // power down
  Serial.println("  carrier OFF");
}

static void runSuite() {
  static uint32_t run = 0;
  g_pass = g_fail = 0;
  Serial.print("--- run "); Serial.println(++run);
  ce(false);
  if (step1()) {
    step2();
    step3();
    step4();
    step5();
  } else {
    g_fail++;
  }
  write_reg(REG_CONFIG, 0x08);  // power down between runs
  lastRunFailed = g_fail > 0;
  Serial.print("SUMMARY: run "); Serial.print(run);
  Serial.print(" pass="); Serial.print(g_pass);
  Serial.print(" fail="); Serial.print(g_fail);
  Serial.println(lastRunFailed ? " RESULT=FAIL" : " RESULT=OK");
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);  // off (active low)
  Serial.begin(115200);         // baud is ignored over USB CDC
  uint32_t t0 = millis();
  while (!Serial && (millis() - t0) < 5000) {}
  delay(200);
  Serial.println();
  Serial.println("=== nRF24L01+ radio bring-up test (no receiver needed) ===");
  Serial.println("USB CDC. SPI1 1 MHz. Type 'c' or 'c<ch>' + Enter for a 5 s carrier test.");
  begin();
  delay(100);  // radio power-up
}

void loop() {
  runSuite();
  uint32_t t0 = millis();
  while (millis() - t0 < SUITE_PERIOD_MS) {
    idle(SUITE_PERIOD_MS - (millis() - t0));
    if (pendingCarrier >= 0) {
      int ch = pendingCarrier;
      pendingCarrier = -1;
      carrier(ch);
    }
  }
}
