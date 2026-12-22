// Minimal SD card driver in SPI mode on the shared SPI2 bus (read only).
// Records every raw response in SdDiag so wiring faults show up on the screen.
#pragma once
#include <Arduino.h>
#include <SPI.h>

enum class SdType : uint8_t { None, V1, V2, Hc };

struct SdDiag {
  // 0xFF in a response field means "no reply" (the bus idles high).
  uint8_t misoIdle;     // byte read with CS high while clocking 0xFF
  uint8_t cmd0;         // R1 of CMD0 (expect 0x01)
  uint8_t cmd0Tries;
  bool cmd0Done;        // CMD0 answered 0x01
  uint8_t cmd8;         // R1 of CMD8 (0x01 = v2 card, 0x05 = v1 or MMC)
  uint32_t cmd8Echo;    // R7 (expect 0x1AA)
  uint8_t acmd41;       // last R1 of ACMD41 (expect 0x00)
  uint32_t acmd41Ms;    // time the ACMD41 loop took
  bool ready;           // card left idle state
  uint8_t cmd58;        // R1 of CMD58
  uint32_t ocr;
  SdType type;
  uint32_t sectors;     // from CSD, 0 if CSD read failed
  uint8_t csdToken;     // CMD9 R1 (0xFF = no reply)
  bool csdOk;
};

void sdAttach(SPIClass& bus);                 // SPI2, already started by the LCD init
bool sdInit(SdDiag& d);                       // false after the first failed step
bool sdIsReady();
uint32_t sdSectorCount();
bool sdReadBlocks(uint32_t sector, uint8_t* buf, uint32_t count);  // 512-byte sectors
const char* sdTypeText(SdType t);
