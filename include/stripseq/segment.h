/*
 * Copyright (c) 2026 Esben Dueholm Nørgaard
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Segment: the only part of the design that knows pixels exist.
 *
 * A run of pixels, the sequencer driving them, and the pixel_delay that
 * staggers them -- plus, optionally, a function that draws in place of the
 * sequence. There is no per-pixel state here and there must never be: that
 * invariant is the whole argument of docs/DESIGN.md.
 */

#ifndef STRIPSEQ_SEGMENT_H_
#define STRIPSEQ_SEGMENT_H_

#include <cstdint>

#include "stripseq/sequence.h"
#include "stripseq/sequencer.h"

namespace stripseq {

/* The color of one pixel at one moment, in place of the segment's sequence: the
 * library's one plug-in point.
 *
 *   playhead_ms  *this pixel's* playhead: the sequencer's, less its stagger.
 *   index        the pixel's position *within the segment*, 0-based -- not its
 *                position on the strip. A segment therefore behaves identically
 *                wherever it sits, and hash(index) stays stable if it moves.
 *   count        how many pixels the segment covers, which is what a color that
 *                depends on position needs to normalise it.
 *   returns      a Sample. See Sample for the contract; reporting the hold
 *                honestly is what lets a segment driven by your function sleep
 *                exactly as long as one driven by a step list.
 *
 * Where a pixel looks on the timeline is a ColorFn's to change as well as what
 * it finds there, since at() answers for any playhead: the cookbook's Twinkle
 * asks its sequence about playhead_ms - hash(index) % loop. The price is that
 * such a function names its sequence, and does not follow the sequencer to
 * another one. */
using ColorFn = Sample (*)(int32_t playhead_ms, uint16_t index, uint16_t count);

/* A pseudo-random number for a ColorFn that wants one: a hash of the pixel's
 * index for an offset, or of the index and a time slot for a spark. A ColorFn
 * may not keep state, so a hash of what it is given is the only randomness it
 * has, and the same arguments always draw the same picture.
 *
 * Wellons' lowbias32: every input bit reaches every output bit, so any bits
 * of the result are as good as any others and `hash(i) % span` scatters
 * evenly. Never reduce a multiplicative hash like i * 2654435761 that way: the
 * remainder is near-linear in i, so neighbouring pixels land one of two fixed
 * distances apart and fire as a chase. A bijection on uint32_t, so distinct inputs
 * never collide; hash(0) is 0. */
constexpr uint32_t hash(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

/* Fit intent: the delay that spreads total_ms evenly across count pixels.
 * A free function rather than a Segment method, because the result is just a
 * delay -- once computed there is nothing about it left to remember.
 *
 * Rounded to the nearest 1/256 ms, so the accumulated error across a ring
 * stays under 1 ms up to 511 pixels; a floor reaches it at 257. A count
 * of 0 gives 0, and a delay too large for int32_t saturates. */
constexpr int32_t spread(uint32_t total_ms, uint16_t count) {
    if (count == 0)
        return 0;

    /* The whole milliseconds and the remainder's share of 256, rounded to
     * nearest, so total_ms * 256 is never formed: in uint32_t it would wrap
     * past 4.6 hours, and in uint64_t it is a library call on a Cortex-M.
     * rest < count, so rest * 256 stays under 2^24. */
    const uint32_t whole = total_ms / count;
    const uint32_t rest = total_ms % count;
    const uint32_t fraction = (rest * 256 + count / 2) / count;   /* 0..256 */

    if (whole > (uint32_t{INT32_MAX} - fraction) / 256)
        return INT32_MAX;
    return static_cast<int32_t>(whole * 256 + fraction);
}

class Segment {
public:
    Segment(uint16_t first, uint16_t count, Sequencer& seq);

    /* How far each pixel lags the one before it: pixel i looks i * pixel_delay
     * behind the sequencer's playhead, and 0, the default, shows every pixel
     * the same moment. A negative delay is the mirror image of the positive:
     * the last pixel leads and pixel 0 lags furthest, so a wipe crosses from
     * the other end and takes as long. Never have pixel 0 lead instead, with
     * the rest looking ahead of the playhead: a finite sequence would then
     * start nearly finished.
     *
     * Each setter returns false for a delay whose product with count - 1 would
     * overflow the pixel loop. Not [[nodiscard]], for the reason Strip::add()
     * gives. */
    bool set_pixel_delay(int32_t ms);            /* milliseconds */
    bool set_pixel_delay_q8(int32_t ms_q8);      /* 1/256 ms, which is how it is stored */

    /* Draws with fn from here on; nullptr goes back to the sequence. The
     * stagger applies either way, before fn is asked. */
    void set_color_fn(ColorFn fn);

private:
    /* Everything below is the strip's to call. A segment is a description until
     * it is on a strip, and a segment painted on its own would skip the clear
     * and the paint order. */
    friend class Strip;

    /* An empty slot in the strip's array, which never paints one. Private, so
     * every segment an application holds has a sequencer, and nothing below
     * has to ask. */
    constexpr Segment() = default;

    /* The pixel loop, here because a segment is what knows its pixels: it asks
     * its sequencer for the playhead once, samples each pixel, converts through
     * the strip's brightness and gamma, and writes 8-bit bytes straight into the
     * buffer at its own offset. Returns the smallest hold among its pixels. */
    uint32_t paint(uint8_t* buffer, uint16_t pixel_count, uint8_t brightness,
                   int64_t now_ms) const;

    /* One segment's share of Strip::finished(), which says what it means. The
     * scan stops at the first pixel still changing, so it runs in full only on
     * a segment that has finished. */
    bool finished(uint16_t pixel_count, int64_t now_ms) const;

    /* How many of the segment's pixels are on a strip of pixel_count, which is
     * all that paint and finished() look at. Both must clip alike. Once the
     * last visible pixel has landed, paint reports hold_forever, and a frame
     * loop that sleeps on that never asks again: were finished() still waiting
     * for a pixel past the end, the segment would never be removed. */
    uint16_t visible(uint16_t pixel_count) const;

    /* One pixel: its own playhead, then the color there, with the hold the
     * sequence or ColorFn reported. paint and finished() both go through it,
     * so what a segment paints and whether it has finished cannot disagree.
     * When the sequencer is not playing, paint then reports hold_forever
     * whatever the pixels said, which is why finished() asks here rather than
     * paint. */
    Sample sample(int32_t playhead_ms, uint16_t index) const;

    uint16_t   first_ = 0;
    uint16_t   count_ = 0;
    Sequencer* sequencer_ = nullptr;   /* null only in an empty slot */
    int32_t    delay_q8_ = 0;
    ColorFn    color_fn_ = nullptr;
};                                 /* 16 bytes on a 32-bit target */

}  // namespace stripseq

#endif  /* STRIPSEQ_SEGMENT_H_ */
