// Minimal nRF24L01+ SPI helper for the bring-up test. Throwaway.
// SPI1: SCK PB3, MISO PB4, MOSI PB5 (AF5). CSN PA15, CE PC14. Mode 0, 1 MHz.
#pragma once
#include <Arduino.h>
#include <SPI.h>

namespace nrf24 {

// Commands
static const uint8_t R_REGISTER = 0x00;
static const uint8_t W_REGISTER = 0x20;
static const uint8_t W_TX_PAYLOAD = 0xA0;
static const uint8_t FLUSH_TX = 0xE1;
static const uint8_t FLUSH_RX = 0xE2;
static const uint8_t NOP = 0xFF;
static const uint8_t R_RX_PL_WID = 0x60;
static const uint8_t R_RX_PAYLOAD = 0x61;
// Registers
static const uint8_t REG_CONFIG = 0x00;
static const uint8_t REG_EN_AA = 0x01;
static const uint8_t REG_EN_RXADDR = 0x02;
static const uint8_t REG_SETUP_AW = 0x03;
static const uint8_t REG_SETUP_RETR = 0x04;
static const uint8_t REG_RF_CH = 0x05;
static const uint8_t REG_RF_SETUP = 0x06;
static const uint8_t REG_STATUS = 0x07;
static const uint8_t REG_OBSERVE_TX = 0x08;
static const uint8_t REG_RPD = 0x09;
static const uint8_t REG_RX_ADDR_P0 = 0x0A;
static const uint8_t REG_TX_ADDR = 0x10;
static const uint8_t REG_DYNPD = 0x1C;
static const uint8_t REG_FEATURE = 0x1D;
static const uint8_t REG_FIFO_STATUS = 0x17;
// STATUS bits
static const uint8_t ST_RX_DR = 0x40;
static const uint8_t ST_TX_DS = 0x20;
static const uint8_t ST_MAX_RT = 0x10;

static const uint32_t PIN_CSN = PA15;
static const uint32_t PIN_CE = PC14;
static const uint32_t PIN_IRQ = PB1;

static SPIClass spi(PB5, PB4, PB3);  // MOSI, MISO, SCK
static const SPISettings SPI_CFG(1000000, MSBFIRST, SPI_MODE0);

inline void ce(bool high) { digitalWrite(PIN_CE, high ? HIGH : LOW); }

inline void begin() {
  pinMode(PIN_CSN, OUTPUT);
  digitalWrite(PIN_CSN, HIGH);
  pinMode(PIN_CE, OUTPUT);  // PC14 is the LSE pin; LSE is never enabled here
  digitalWrite(PIN_CE, LOW);
  pinMode(PIN_IRQ, INPUT_PULLUP);
  spi.begin();  // sets PB3/PB4/PB5 to AF5 explicitly (they are JTAG pins at reset)
}

// Sends cmd, then len bytes. tx may be null (sends 0xFF) and rx may be null.
// Returns the STATUS byte clocked out with the command.
inline uint8_t transfer(uint8_t cmd, const uint8_t* tx, uint8_t* rx, uint8_t len) {
  spi.beginTransaction(SPI_CFG);
  digitalWrite(PIN_CSN, LOW);
  delayMicroseconds(2);
  uint8_t st = spi.transfer(cmd);
  for (uint8_t i = 0; i < len; i++) {
    uint8_t b = spi.transfer(tx ? tx[i] : NOP);
    if (rx) rx[i] = b;
  }
  delayMicroseconds(2);
  digitalWrite(PIN_CSN, HIGH);
  spi.endTransaction();
  delayMicroseconds(2);
  return st;
}

inline uint8_t cmd(uint8_t c) { return transfer(c, nullptr, nullptr, 0); }
inline uint8_t read_reg(uint8_t reg) {
  uint8_t v = 0;
  transfer(R_REGISTER | reg, nullptr, &v, 1);
  return v;
}
inline void write_reg(uint8_t reg, uint8_t val) { transfer(W_REGISTER | reg, &val, nullptr, 1); }
inline void read_buf(uint8_t reg, uint8_t* buf, uint8_t len) { transfer(R_REGISTER | reg, nullptr, buf, len); }
inline void write_buf(uint8_t reg, const uint8_t* buf, uint8_t len) { transfer(W_REGISTER | reg, buf, nullptr, len); }
inline uint8_t status() { return cmd(NOP); }

}  // namespace nrf24
