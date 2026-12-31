/*
 * Copyright (c) 2026 Esben Dueholm Nørgaard
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Integer arithmetic the rest of the library is built on: the divisions a
 * Cortex-M has no instruction for, and the remainder C++ gives the wrong sign.
 *
 * Not part of the API. It ships with the headers because the constexpr
 * functions in color.h and sequence.h use it, and nothing outside the library
 * should name what is in here.
 */

#ifndef STRIPSEQ_ARITHMETIC_H_
#define STRIPSEQ_ARITHMETIC_H_

#include <cstdint>

#include "stripseq/config.h"

namespace stripseq::inline STRIPSEQ_SETTINGS {
namespace detail {

/* x / 65535, floored, without a division: on a Cortex-M0 every `/` is a
 * library call, and the compiler does not turn this one into a multiply at
 * -Os. 65535 is 2^16 - 1, so x / 65535 is x / 2^16 times 1 + 2^-16 + 2^-32 +
 * ..., and the first correction term plus a carry of one is enough: the result
 * is exact for every x up to 65535^2, the largest a product of two 16-bit
 * values can be, and the sum stays under 2^32 there. It is non-decreasing in
 * x, so being exact on both sides of every multiple of 65535 is being exact
 * everywhere -- 131,070 cases rather than four billion, which is how
 * tests/arithmetic.cpp checks it. */
constexpr uint32_t div65535(uint32_t x) {
    return (x + 1 + (x >> 16)) >> 16;
}

/* n % d, for a d of at most 2^31, in 32-bit arithmetic only. A 64-bit `%` is
 * a call into libgcc on every Cortex-M.
 *
 * Long division in base 2: n is hi * 2^32 + lo, so the high word is reduced by
 * the core's own 32-bit remainder and the low word's bits are brought down one
 * at a time, most significant first, each doubling what is left over. The
 * remainder stays below d, so doubling it and adding a bit stays below 2^32.
 * One division and 32 shift-and-subtract steps, whatever n is: the cost of a
 * frame never depends on how long the sequencer has been playing.
 *
 * Bit by bit rather than three bits at a time through `%`, which the headroom
 * under a 2^29 loop would also allow: that is eleven divisions, and on a
 * Cortex-M0, which has no divide instruction, eleven library calls. */
constexpr uint32_t remainder(uint64_t n, uint32_t d) {
    uint32_t r = static_cast<uint32_t>(n >> 32) % d;
    const auto lo = static_cast<uint32_t>(n);
    for (int bit = 31; bit >= 0; --bit) {
        r = (r << 1) | ((lo >> bit) & 1u);
        if (r >= d)
            r -= d;
    }
    return r;
}

/* n wrapped into [0, d), for a d of at most 2^31: where a playhead falls in a
 * loop. The classic trap is that `n % d` is negative for a negative n, which is
 * exactly what a staggered pixel has. So the remainder is taken of n's
 * magnitude, unsigned -- one remainder, not the two of `((n % d) + d) % d` --
 * and counted back from d where n is negative. Negated in the unsigned type, so
 * the most negative n is no special case. */
constexpr uint32_t from_magnitude(uint32_t r, uint32_t d, bool negative) {
    return negative && r != 0 ? d - r : r;
}
constexpr uint32_t wrap(int32_t n, uint32_t d) {
    const uint32_t magnitude = n < 0 ? 0 - static_cast<uint32_t>(n) : static_cast<uint32_t>(n);
    return from_magnitude(magnitude % d, d, n < 0);
}
constexpr uint32_t wrap(int64_t n, uint32_t d) {
    const uint64_t magnitude = n < 0 ? 0 - static_cast<uint64_t>(n) : static_cast<uint64_t>(n);
    return from_magnitude(remainder(magnitude, d), d, n < 0);
}

}  // namespace detail
}  // namespace stripseq

#endif  /* STRIPSEQ_ARITHMETIC_H_ */
