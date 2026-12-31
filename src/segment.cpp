/*
 * Copyright (c) 2026 Esben Dueholm Nørgaard
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Segment: the per-pixel loop, the stagger, and whether it has finished. */

#include "stripseq/segment.h"

#include <cstddef>

#include "color_internal.h"
#include "stripseq/strip.h"

namespace stripseq {

namespace {

/* The furthest a pixel can lag. The pixel loop multiplies in int32_t, in
 * 1/256 ms, and the setters clamp so that it needs no test of its own. */
constexpr int32_t max_lag_ms = INT32_MAX / 256;

constexpr int32_t clamp(int32_t value, int32_t most) {
    return value > most ? most : value < -most ? -most : value;
}

}  // namespace

Segment::Segment(uint16_t first, uint16_t count, Sequencer& seq)
    : first_(first), count_(count), sequencer_(&seq) {}

void Segment::set_pixel_delay(int32_t ms) {
    /* The limit is max_lag_ms / span, and this is that same number for every
     * span. Never write it the plain way: where GCC 13 can see that neither
     * side of an unsigned division reaches 2^31, it also declares the signed
     * helper, __aeabi_idiv, and on a Cortex-M0 the linker pulls that in whether
     * or not anything calls it. */
    const uint32_t span = count_ > 1 ? count_ - 1u : 1u;
    const auto most = static_cast<int32_t>((UINT32_MAX / span) >> 9);
    delay_q8_ = clamp(ms, most) * 256;
}

void Segment::spread(int32_t total_ms) {
    if (count_ == 0)
        return;   /* no pixel to give a share to */

    /* Rounded to nearest, which can add half a unit for each pixel. Clamping
     * the total is still enough to keep the furthest lag inside int32_t: the
     * last pixel lags by one share less than the total, and at the clamp a
     * share is at least 32,768 units, against at most 32,767 of rounding.
     *
     * The sum can pass 2^31, which is what keeps this division clear of the
     * trap in set_pixel_delay(). */
    const int32_t total = clamp(total_ms, max_lag_ms);
    const auto magnitude = static_cast<uint32_t>(total < 0 ? -total : total);
    const auto share = static_cast<int32_t>((magnitude * 256 + count_ / 2u) / count_);
    delay_q8_ = total < 0 ? -share : share;
}

void Segment::set_color_fn(ColorFn fn) { color_fn_ = fn; }

bool Segment::finished(uint16_t pixel_count, int64_t now_ms) const {
    /* Asked before any pixel. When the sequencer is not playing, paint reports
     * hold_forever, and finished() must not mistake that stillness for
     * landing. */
    if (!sequencer_->playing() || sequencer_->sequence().total_duration_ms() == hold_forever)
        return false;

    const int32_t playhead = sequencer_->playhead(now_ms);
    const uint16_t shown = visible(pixel_count);
    for (uint16_t i = 0; i < shown; ++i)
        if (sample(playhead, i).hold_ms != hold_forever)
            return false;
    return true;
}

uint16_t Segment::visible(uint16_t pixel_count) const {
    if (first_ >= pixel_count)
        return 0;   /* before the subtraction, which would wrap */
    const uint16_t room = static_cast<uint16_t>(pixel_count - first_);
    return count_ < room ? count_ : room;
}

Sample Segment::sample(int32_t playhead_ms, uint16_t index) const {
    /* Under a negative delay the last pixel leads, so the distance is counted
     * from that end, and downwards. Both factors are then negative, and the
     * product is the one the positive delay gives the mirrored pixel.
     *
     * The setters keep the product within INT32_MAX, so a pixel lags by at most
     * max_lag_ms and never looks ahead. Sequencer::playhead() leaves room for
     * that much below what it returns, so the subtraction cannot overflow. */
    const int32_t from_leader = delay_q8_ < 0 ? int32_t{index} - (int32_t{count_} - 1)
                                              : int32_t{index};
    const int32_t mine = playhead_ms - ((from_leader * delay_q8_) >> 8);
    return color_fn_ != nullptr ? color_fn_(mine, index, count_)
                                : sequencer_->sequence().at(mine);
}

uint32_t Segment::paint(uint8_t* buffer, uint16_t pixel_count, uint8_t brightness,
                        int64_t now_ms) const {
    const uint16_t shown = visible(pixel_count);
    if (shown == 0)
        return hold_forever;

    const int32_t playhead = sequencer_->playhead(now_ms);
    uint8_t* out = buffer + size_t{first_} * Strip::bytes_per_pixel;
    uint32_t hold = hold_forever;

    /* Every pixel is painted, so a hold of 0 cannot end the loop early; the
     * fold is one comparison on work being done regardless. */
    for (uint16_t i = 0; i < shown; ++i, out += Strip::bytes_per_pixel) {
        const Sample s = sample(playhead, i);
        to_bytes(s.color, brightness, out);
        if (s.hold_ms < hold)
            hold = s.hold_ms;
    }

    /* The lookup reports holds as if the playhead were moving, because a
     * sequence cannot know whether anything plays it. A sequencer that is not
     * playing never moves, so none of these pixels will change. */
    return sequencer_->playing() ? hold : hold_forever;
}

}  // namespace stripseq
