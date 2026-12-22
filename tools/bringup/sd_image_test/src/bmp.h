// BMP header parser and streaming pixel reader. No platform dependencies.
// Supported: BI_RGB 8-bit palette, 16-bit (555), 24-bit, 32-bit; BI_BITFIELDS 16-bit
// (565 or 555) and 32-bit (standard BGRA masks). Bottom-up and top-down rows.
#pragma once
#include <stdint.h>

// Random access byte source (file on SD in firmware, memory in the host check).
class ByteSource {
 public:
  virtual bool read(uint32_t offset, uint8_t* dst, uint32_t count) = 0;
  virtual uint32_t size() const = 0;
 protected:
  ~ByteSource() {}
};

enum class BmpStatus : uint8_t {
  Ok,
  ReadFail,
  TooSmall,
  BadSignature,
  BadHeader,
  Compressed,
  UnsupportedBpp,
  UnsupportedMasks,
  ZeroSize,
  TooLarge,
  Truncated,
};

// Short reason (at most 14 characters) for the on-screen per-file list.
const char* bmpStatusText(BmpStatus s);

struct BmpInfo {
  uint32_t width;
  uint32_t height;
  uint32_t dataOffset;
  uint32_t rowStride;  // bytes per row, padded to 4
  uint8_t bpp;         // 8, 16, 24 or 32
  bool topDown;
  bool rgb565;         // 16-bit only: true for 565 masks, false for 555
  uint8_t palette[256][3];  // r, g, b (8-bit images only)
};

BmpStatus bmpParse(ByteSource& src, uint32_t maxDim, BmpInfo& out);

// Reads pixels of one image row (y = 0 is the top of the picture) with a small
// window buffer. Calls with increasing x within a row are cheap.
class BmpRowReader {
 public:
  BmpRowReader(ByteSource& src, const BmpInfo& info) : src_(src), info_(info) {}
  void setRow(uint32_t y);
  // False on a read error. r, g, b are 8-bit.
  bool pixel(uint32_t x, uint8_t& r, uint8_t& g, uint8_t& b);
 private:
  static const uint32_t WIN = 1024;
  bool fetch(uint32_t off, uint32_t n, const uint8_t*& p);
  ByteSource& src_;
  const BmpInfo& info_;
  uint32_t rowOffset_ = 0;
  uint32_t winStart_ = 0;
  uint32_t winLen_ = 0;
  uint8_t win_[WIN];
};
