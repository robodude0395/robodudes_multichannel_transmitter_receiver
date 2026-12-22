// Integer-only streaming scaler: box average when shrinking, nearest when enlarging.
// Produces one RGB565 output row at a time. No platform dependencies.
#pragma once
#include <stdint.h>
#include "bmp.h"

static const uint32_t SCALER_MAX_W = 160;  // widest output row (screen width)

struct ScalePlan {
  uint32_t dstW, dstH;  // scaled image size on screen
  uint32_t xOff, yOff;  // top-left on the screen (letterbox bars around it)
  uint32_t srcW, srcH;
};

// stretch = false keeps the aspect ratio and centres the image; true fills the screen.
ScalePlan scalePlan(uint32_t srcW, uint32_t srcH, uint32_t screenW, uint32_t screenH, bool stretch);

struct ScaleScratch {
  uint32_t sum[3][SCALER_MAX_W];
};

// Writes plan.dstW RGB565 pixels for output row dy (0 = top). swapRb swaps red and blue.
// False on a read error. plan.dstW must not exceed SCALER_MAX_W.
bool scaleRow(BmpRowReader& reader, const ScalePlan& plan, uint32_t dy, bool swapRb,
              ScaleScratch& scratch, uint16_t* out);
