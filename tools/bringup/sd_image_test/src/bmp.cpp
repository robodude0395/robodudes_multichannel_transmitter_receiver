#include "bmp.h"

const char* bmpStatusText(BmpStatus s) {
  switch (s) {
    case BmpStatus::Ok: return "ok";
    case BmpStatus::ReadFail: return "read error";
    case BmpStatus::TooSmall: return "file too small";
    case BmpStatus::BadSignature: return "not a BMP";
    case BmpStatus::BadHeader: return "bad header";
    case BmpStatus::Compressed: return "compressed";
    case BmpStatus::UnsupportedBpp: return "unsupported bpp";
    case BmpStatus::UnsupportedMasks: return "unsupp. masks";
    case BmpStatus::ZeroSize: return "zero size";
    case BmpStatus::TooLarge: return "too large";
    case BmpStatus::Truncated: return "truncated";
  }
  return "?";
}

static uint16_t le16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t le32(const uint8_t* p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static const uint32_t COMP_RGB = 0;
static const uint32_t COMP_BITFIELDS = 3;

// Checks bit masks (from BI_BITFIELDS) against the layouts we can decode.
static BmpStatus checkMasks(BmpInfo& out, uint32_t rm, uint32_t gm, uint32_t bm) {
  if (out.bpp == 16) {
    if (rm == 0xF800 && gm == 0x07E0 && bm == 0x001F) { out.rgb565 = true; return BmpStatus::Ok; }
    if (rm == 0x7C00 && gm == 0x03E0 && bm == 0x001F) { out.rgb565 = false; return BmpStatus::Ok; }
    return BmpStatus::UnsupportedMasks;
  }
  if (out.bpp == 32 && rm == 0x00FF0000 && gm == 0x0000FF00 && bm == 0x000000FF) return BmpStatus::Ok;
  return BmpStatus::UnsupportedMasks;
}

static BmpStatus readPalette(ByteSource& src, uint32_t offset, uint32_t colours, BmpInfo& out) {
  uint8_t e[4];
  for (uint32_t i = 0; i < 256; i++) out.palette[i][0] = out.palette[i][1] = out.palette[i][2] = 0;
  if (colours == 0 || colours > 256) colours = 256;
  for (uint32_t i = 0; i < colours; i++) {
    if (!src.read(offset + i * 4, e, 4)) return BmpStatus::Truncated;
    out.palette[i][0] = e[2];
    out.palette[i][1] = e[1];
    out.palette[i][2] = e[0];
  }
  return BmpStatus::Ok;
}

BmpStatus bmpParse(ByteSource& src, uint32_t maxDim, BmpInfo& out) {
  uint8_t h[14 + 40];
  const uint32_t fileSize = src.size();
  if (fileSize < sizeof h) return BmpStatus::TooSmall;
  if (!src.read(0, h, sizeof h)) return BmpStatus::ReadFail;
  if (h[0] != 'B' || h[1] != 'M') return BmpStatus::BadSignature;
  out.dataOffset = le32(h + 10);
  const uint32_t dibSize = le32(h + 14);
  if (dibSize < 40 || dibSize > 124) return BmpStatus::BadHeader;  // OS/2 core header not supported
  const int32_t w = (int32_t)le32(h + 18);
  const int32_t hh = (int32_t)le32(h + 22);
  const uint16_t planes = le16(h + 26);
  out.bpp = (uint8_t)le16(h + 28);
  const uint32_t comp = le32(h + 30);
  const uint32_t clrUsed = le32(h + 46);
  if (planes != 1 || w <= 0 || hh == INT32_MIN) return BmpStatus::BadHeader;
  out.topDown = hh < 0;
  out.width = (uint32_t)w;
  out.height = (uint32_t)(hh < 0 ? -hh : hh);
  if (out.width == 0 || out.height == 0) return BmpStatus::ZeroSize;
  if (out.width > maxDim || out.height > maxDim) return BmpStatus::TooLarge;
  if (comp != COMP_RGB && comp != COMP_BITFIELDS) return BmpStatus::Compressed;
  if (out.bpp != 8 && out.bpp != 16 && out.bpp != 24 && out.bpp != 32) return BmpStatus::UnsupportedBpp;
  if (comp == COMP_BITFIELDS && (out.bpp == 8 || out.bpp == 24)) return BmpStatus::BadHeader;

  out.rgb565 = false;
  if (comp == COMP_BITFIELDS) {
    uint8_t m[12];
    if (!src.read(14 + 40, m, 12)) return BmpStatus::Truncated;
    BmpStatus s = checkMasks(out, le32(m), le32(m + 4), le32(m + 8));
    if (s != BmpStatus::Ok) return s;
  }
  if (out.bpp == 8) {
    BmpStatus s = readPalette(src, 14 + dibSize, clrUsed, out);
    if (s != BmpStatus::Ok) return s;
  }
  out.rowStride = ((out.width * out.bpp + 31) / 32) * 4;
  // 64-bit maths: stride * height can pass 32 bits at the 8192 limit.
  const uint64_t end = (uint64_t)out.dataOffset + (uint64_t)out.rowStride * out.height;
  if (out.dataOffset < 14 + dibSize || end > fileSize) return BmpStatus::Truncated;
  return BmpStatus::Ok;
}

void BmpRowReader::setRow(uint32_t y) {
  const uint32_t fileRow = info_.topDown ? y : info_.height - 1 - y;
  rowOffset_ = info_.dataOffset + fileRow * info_.rowStride;
}

bool BmpRowReader::fetch(uint32_t off, uint32_t n, const uint8_t*& p) {
  if (!(off >= winStart_ && off + n <= winStart_ + winLen_)) {
    uint32_t start = off & ~511u;
    uint32_t len = src_.size() - start;
    if (len > WIN) len = WIN;
    if (!src_.read(start, win_, len)) { winLen_ = 0; return false; }
    winStart_ = start;
    winLen_ = len;
    if (off + n > start + len) return false;
  }
  p = win_ + (off - winStart_);
  return true;
}

bool BmpRowReader::pixel(uint32_t x, uint8_t& r, uint8_t& g, uint8_t& b) {
  const uint8_t* p;
  switch (info_.bpp) {
    case 8:
      if (!fetch(rowOffset_ + x, 1, p)) return false;
      r = info_.palette[*p][0]; g = info_.palette[*p][1]; b = info_.palette[*p][2];
      return true;
    case 16: {
      if (!fetch(rowOffset_ + x * 2, 2, p)) return false;
      const uint16_t v = le16(p);
      if (info_.rgb565) {
        const uint8_t r5 = (v >> 11) & 31, g6 = (v >> 5) & 63, b5 = v & 31;
        r = (uint8_t)((r5 << 3) | (r5 >> 2)); g = (uint8_t)((g6 << 2) | (g6 >> 4)); b = (uint8_t)((b5 << 3) | (b5 >> 2));
      } else {
        const uint8_t r5 = (v >> 10) & 31, g5 = (v >> 5) & 31, b5 = v & 31;
        r = (uint8_t)((r5 << 3) | (r5 >> 2)); g = (uint8_t)((g5 << 3) | (g5 >> 2)); b = (uint8_t)((b5 << 3) | (b5 >> 2));
      }
      return true;
    }
    case 24:
      if (!fetch(rowOffset_ + x * 3, 3, p)) return false;
      b = p[0]; g = p[1]; r = p[2];
      return true;
    default:  // 32
      if (!fetch(rowOffset_ + x * 4, 4, p)) return false;
      b = p[0]; g = p[1]; r = p[2];
      return true;
  }
}
