// Receiver link parameters and packet format of stingymans-malenki-nano (OLD receiver).
// Copied from include/link_protocol.h and include/radio_config.h of that repo (hop table omitted,
// the receiver runs a single fixed channel). NOT the project's own packet format.
// Pure C++ so it also builds on the host (see host_selftest.cpp).
#pragma once
#include <stddef.h>
#include <stdint.h>

// ---- radio_config.h defaults (RX/radio_config.h:20,32,41,51,60-61) ----
static const uint32_t TX_ID = 0x5EED1234UL;  // must equal TX_ID in the receiver build
static const uint8_t RADIO_CHANNEL = 50;     // 2450 MHz
static const uint8_t RADIO_ARD = 3;          // (3+1)*250 us
static const uint8_t RADIO_ARC = 4;          // 4 retries
static const uint32_t PACKET_PERIOD_US = 10000;

struct LinkParams {
  uint8_t address[5];
  uint16_t idTag;
  uint8_t key;
};

inline uint32_t lpXorshift32(uint32_t& x) {
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  return x;
}

// Address, idTag and key stream of deriveLinkParams() (link_protocol.h:105-115).
inline void deriveLinkParams(uint32_t id, LinkParams& out) {
  uint32_t a = id ^ 0xA5C35A3CUL;
  if (a == 0) a = 1;
  for (uint8_t i = 0; i < 5; i++) {
    uint8_t b = (uint8_t)(lpXorshift32(a) >> 8);
    if (b == 0x00 || b == 0x55 || b == 0xAA || b == 0xFF) b ^= 0x3C;
    out.address[i] = b;
  }
  out.idTag = (uint16_t)(lpXorshift32(a) >> 16);
  if (out.idTag == 0) out.idTag = 0x5A5A;
  out.key = (uint8_t)lpXorshift32(a);
}

struct __attribute__((packed)) CommandPacket {  // 8 bytes, TX -> RX, little endian
  uint16_t idTag;
  uint8_t seq;
  uint8_t hopIdx;  // unused, 0
  int8_t speed;    // -100..100
  int8_t turn;     // -100..100
  uint8_t flags;   // bit0 = button
  uint8_t check;   // CRC-8 poly 0x07 over bytes 0..6, init = key
};

struct __attribute__((packed)) AckPacket {  // 4 bytes, RX -> TX ACK payload
  uint8_t idTagLo;
  uint8_t seqEcho;
  uint8_t linkQuality;
  uint8_t flags;  // bit0 failsafe, bit1 acquire
};

static_assert(sizeof(CommandPacket) == 8, "CommandPacket must be 8 bytes");
static_assert(offsetof(CommandPacket, idTag) == 0, "idTag offset");
static_assert(offsetof(CommandPacket, seq) == 2, "seq offset");
static_assert(offsetof(CommandPacket, hopIdx) == 3, "hopIdx offset");
static_assert(offsetof(CommandPacket, speed) == 4, "speed offset");
static_assert(offsetof(CommandPacket, turn) == 5, "turn offset");
static_assert(offsetof(CommandPacket, flags) == 6, "flags offset");
static_assert(offsetof(CommandPacket, check) == 7, "check offset");
static_assert(sizeof(AckPacket) == 4, "AckPacket must be 4 bytes");
static_assert(offsetof(AckPacket, idTagLo) == 0 && offsetof(AckPacket, seqEcho) == 1 &&
                  offsetof(AckPacket, linkQuality) == 2 && offsetof(AckPacket, flags) == 3,
              "AckPacket offsets");

static const uint8_t ACK_FLAG_FAILSAFE = 0x01;
static const uint8_t ACK_FLAG_ACQUIRE = 0x02;
static const uint8_t CMD_FLAG_BUTTON = 0x01;

inline uint8_t crc8(const uint8_t* data, uint8_t len, uint8_t init) {
  uint8_t crc = init;
  for (uint8_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (uint8_t b = 0; b < 8; b++) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
  }
  return crc;
}

inline void sealCommandPacket(CommandPacket& p, const LinkParams& lp) {
  p.idTag = lp.idTag;  // little endian on both ARM and AVR
  p.check = crc8((const uint8_t*)&p, sizeof(CommandPacket) - 1, lp.key);
}
