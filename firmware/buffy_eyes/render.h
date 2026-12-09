#pragma once

#include "config.h"
#include "expression.h"

namespace buffy {

// Draw one frame into a 128 x 64 monochrome buffer. The bit order is the XBM
// order that U8g2 uses: byte per 8 pixels, least significant bit first.
void renderFrame(const Engine &engine, uint8_t *frame);

}  // namespace buffy
