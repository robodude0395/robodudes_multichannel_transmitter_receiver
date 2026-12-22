#include "sd_card.h"
#include "pins.h"

static SPIClass* bus = nullptr;
static bool cardReady = false;
static SdType cardType = SdType::None;
static uint32_t cardSectors = 0;
static uint32_t busHz = SD_INIT_HZ;

static const uint8_t CMD0 = 0, CMD8 = 8, CMD9 = 9, CMD16 = 16, CMD17 = 17, CMD55 = 55,
                     CMD58 = 58, ACMD41 = 41;
static const uint8_t R1_IDLE = 0x01;

// Holds one SPI transaction at the current SD clock. Deselects the card on exit.
class SdBus {
 public:
  SdBus() { bus->beginTransaction(SPISettings(busHz, MSBFIRST, SPI_MODE0)); }
  ~SdBus() {
    digitalWrite(PIN_SD_CS, HIGH);
    bus->transfer((uint8_t)0xFF);  // one extra clock lets the card release MISO
    bus->endTransaction();
  }
};

static uint8_t xfer(uint8_t v) { return bus->transfer(v); }

static bool waitReady(uint32_t ms) {
  const uint32_t t0 = millis();
  while (xfer(0xFF) != 0xFF) {
    if (millis() - t0 > ms) return false;
  }
  return true;
}

// Sends a command with CS held low; returns R1 (0xFF = no reply).
static uint8_t sendCmd(uint8_t cmd, uint32_t arg, uint8_t crc, uint32_t readyMs) {
  digitalWrite(PIN_SD_CS, HIGH);
  xfer(0xFF);
  digitalWrite(PIN_SD_CS, LOW);
  if (!waitReady(readyMs)) return 0xFF;
  xfer(0x40 | cmd);
  xfer(arg >> 24);
  xfer(arg >> 16);
  xfer(arg >> 8);
  xfer(arg);
  xfer(crc);
  uint8_t r = 0xFF;
  for (int i = 0; i < 10; i++) {
    r = xfer(0xFF);
    if (!(r & 0x80)) break;
  }
  return r;
}

static uint8_t sendAcmd(uint8_t cmd, uint32_t arg) {
  uint8_t r = sendCmd(CMD55, 0, 0x65, 50);
  if (r > 1) return r;
  return sendCmd(cmd, arg, 0x77, 50);
}

static uint32_t readBe32() {
  uint32_t v = 0;
  for (int i = 0; i < 4; i++) v = (v << 8) | xfer(0xFF);
  return v;
}

static bool readDataBlock(uint8_t* buf, uint32_t len) {
  const uint32_t t0 = millis();
  uint8_t tok;
  while ((tok = xfer(0xFF)) == 0xFF) {
    if (millis() - t0 > 200) return false;
  }
  if (tok != 0xFE) return false;
  memset(buf, 0xFF, len);
  bus->transfer(buf, len);
  xfer(0xFF);  // CRC, ignored
  xfer(0xFF);
  return true;
}

static void readCsd(SdDiag& d) {
  uint8_t csd[16];
  SdBus b;
  d.csdToken = sendCmd(CMD9, 0, 0xAF, 50);
  d.csdOk = d.csdToken == 0 && readDataBlock(csd, 16);
  if (!d.csdOk) return;
  if ((csd[0] >> 6) == 1) {  // CSD v2: (C_SIZE + 1) * 512 KB
    const uint32_t cs = ((uint32_t)(csd[7] & 0x3F) << 16) | ((uint32_t)csd[8] << 8) | csd[9];
    d.sectors = (cs + 1) * 1024;
  } else {  // CSD v1
    const uint32_t blLen = csd[5] & 15;
    const uint32_t cs = ((uint32_t)(csd[6] & 3) << 10) | ((uint32_t)csd[7] << 2) | (csd[8] >> 6);
    const uint32_t mult = ((csd[9] & 3) << 1) | (csd[10] >> 7);
    d.sectors = ((cs + 1) << (mult + 2)) << (blLen > 9 ? blLen - 9 : 0);
  }
}

void sdAttach(SPIClass& b) {
  bus = &b;
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);
}

static bool initCard(SdDiag& d) {
  // CS high, at least 74 clocks. The last byte shows what MISO idles at.
  {
    SdBus b;
    for (int i = 0; i < 10; i++) d.misoIdle = xfer(0xFF);
  }
  for (uint32_t t = 1; t <= CMD0_TRIES; t++) {
    SdBus b;
    d.cmd0Tries = (uint8_t)t;
    d.cmd0 = sendCmd(CMD0, 0, 0x95, 20);
    if (d.cmd0 == R1_IDLE) { d.cmd0Done = true; break; }
    for (int i = 0; i < 10; i++) xfer(0xFF);
  }
  if (!d.cmd0Done) return false;

  {
    SdBus b;
    d.cmd8 = sendCmd(CMD8, 0x1AA, 0x87, 50);
    if (d.cmd8 == R1_IDLE) d.cmd8Echo = readBe32();
  }
  const bool v2 = d.cmd8 == R1_IDLE;
  if (v2 && (d.cmd8Echo & 0xFFF) != 0x1AA) return false;

  const uint32_t t0 = millis();
  do {
    SdBus b;
    d.acmd41 = sendAcmd(ACMD41, v2 ? 0x40000000UL : 0);
    if (d.acmd41 == 0) break;
    delay(5);
  } while (millis() - t0 < ACMD41_TIMEOUT_MS);
  d.acmd41Ms = millis() - t0;
  if (d.acmd41 != 0) return false;
  d.ready = true;

  d.type = v2 ? SdType::V2 : SdType::V1;
  if (v2) {
    SdBus b;
    d.cmd58 = sendCmd(CMD58, 0, 0xFD, 50);
    if (d.cmd58 == 0) {
      d.ocr = readBe32();
      if (d.ocr & 0x40000000UL) d.type = SdType::Hc;
    }
  }
  if (d.type != SdType::Hc) {
    SdBus b;
    if (sendCmd(CMD16, 512, 0x15, 50) != 0) return false;
  }
  readCsd(d);
  return true;
}

bool sdInit(SdDiag& d) {
  memset(&d, 0, sizeof d);
  d.misoIdle = d.cmd0 = d.cmd8 = d.acmd41 = d.cmd58 = d.csdToken = 0xFF;
  cardReady = false;
  cardType = SdType::None;
  busHz = SD_INIT_HZ;
  if (!initCard(d)) return false;
  cardType = d.type;
  cardSectors = d.sectors;
  busHz = SD_FAST_HZ;
  cardReady = true;
  return true;
}

bool sdIsReady() { return cardReady; }
uint32_t sdSectorCount() { return cardSectors; }

bool sdReadBlocks(uint32_t sector, uint8_t* buf, uint32_t count) {
  if (!cardReady) return false;
  for (uint32_t i = 0; i < count; i++) {
    SdBus b;
    const uint32_t addr = cardType == SdType::Hc ? sector + i : (sector + i) * 512;
    if (sendCmd(CMD17, addr, 0x55, 100) != 0) return false;
    if (!readDataBlock(buf + i * 512, 512)) return false;
  }
  return true;
}

const char* sdTypeText(SdType t) {
  switch (t) {
    case SdType::V1: return "SDSC v1";
    case SdType::V2: return "SDSC v2";
    case SdType::Hc: return "SDHC/XC";
    default: return "none";
  }
}
