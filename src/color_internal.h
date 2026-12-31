/*
 * Copyright (c) 2026 Esben Dueholm Nørgaard
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* The output conversion, shared by the library sources and the tests and seen
 * by nobody else.
 *
 * It lives under src/ rather than include/stripseq/ so it never ships: a
 * consumer's include path reaches include/ only, while the library's sources
 * find this file beside them and the test targets add src/ explicitly.
 */

#ifndef STRIPSEQ_COLOR_INTERNAL_H_
#define STRIPSEQ_COLOR_INTERNAL_H_

#include <cstdint>

#include "stripseq/color.h"

namespace stripseq {

/* Writes c as 3 bytes, or 4 in an RGBW build, in r, g, b, w order -- the
 * driver owns the wire order. Brightness scales each channel while it is still
 * 16-bit, in the space colors are written in, and only then does gamma map it
 * to the 8-bit emitted level, so 128 looks half as bright. Why in that order
 * is docs/DESIGN.md, "Color", and notes/gamma-and-color-guide.md works through
 * what it costs at the dim end. 255 leaves the color as it is, 0 gives black. */
void to_bytes(Color c, uint8_t brightness, uint8_t* out);

}  // namespace stripseq

#endif  /* STRIPSEQ_COLOR_INTERNAL_H_ */
