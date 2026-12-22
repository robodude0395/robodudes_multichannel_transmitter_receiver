#include "scaler.h"

ScalePlan scalePlan(uint32_t srcW, uint32_t srcH, uint32_t screenW, uint32_t screenH, bool stretch) {
  ScalePlan p;
  p.srcW = srcW;
  p.srcH = srcH;
  if (stretch) {
    p.dstW = screenW;
    p.dstH = screenH;
  } else if (srcW * screenH > srcH * screenW) {  // wider than the screen: fit width
    p.dstW = screenW;
    p.dstH = srcH * screenW / srcW;
  } else {  // fit height
    p.dstH = screenH;
    p.dstW = srcW * screenH / srcH;
  }
  if (p.dstW < 1) p.dstW = 1;
  if (p.dstH < 1) p.dstH = 1;
  if (p.dstW > screenW) p.dstW = screenW;
  if (p.dstH > screenH) p.dstH = screenH;
  p.xOff = (screenW - p.dstW) / 2;
  p.yOff = (screenH - p.dstH) / 2;
  return p;
}

// Source range [lo, hi) covered by output index i: at least one source pixel.
static void srcRange(uint32_t i, uint32_t dstN, uint32_t srcN, uint32_t& lo, uint32_t& hi) {
  lo = i * srcN / dstN;
  hi = (i + 1) * srcN / dstN;
  if (hi <= lo) hi = lo + 1;
  if (hi > srcN) hi = srcN;
  if (lo >= hi) lo = hi - 1;
}

static uint16_t toRgb565(uint32_t r, uint32_t g, uint32_t b, bool swapRb) {
  if (swapRb) { uint32_t t = r; r = b; b = t; }
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

bool scaleRow(BmpRowReader& reader, const ScalePlan& plan, uint32_t dy, bool swapRb,
              ScaleScratch& s, uint16_t* out) {
  uint32_t y0, y1;
  srcRange(dy, plan.dstH, plan.srcH, y0, y1);
  for (uint32_t i = 0; i < plan.dstW; i++) s.sum[0][i] = s.sum[1][i] = s.sum[2][i] = 0;
  for (uint32_t sy = y0; sy < y1; sy++) {
    reader.setRow(sy);
    for (uint32_t dx = 0; dx < plan.dstW; dx++) {
      uint32_t x0, x1;
      srcRange(dx, plan.dstW, plan.srcW, x0, x1);
      for (uint32_t sx = x0; sx < x1; sx++) {
        uint8_t r, g, b;
        if (!reader.pixel(sx, r, g, b)) return false;
        s.sum[0][dx] += r;
        s.sum[1][dx] += g;
        s.sum[2][dx] += b;
      }
    }
  }
  for (uint32_t dx = 0; dx < plan.dstW; dx++) {
    uint32_t x0, x1;
    srcRange(dx, plan.dstW, plan.srcW, x0, x1);
    const uint32_t n = (x1 - x0) * (y1 - y0);
    out[dx] = toRgb565((s.sum[0][dx] + n / 2) / n, (s.sum[1][dx] + n / 2) / n,
                       (s.sum[2][dx] + n / 2) / n, swapRb);
  }
  return true;
}
