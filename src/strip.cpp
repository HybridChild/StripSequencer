/*
 * Copyright (c) 2026 Esben Dueholm Nørgaard
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Strip: the segment list and the frame loop. */

#include "stripseq/strip.h"

namespace stripseq {

bool Strip::add(const Segment& s) {
    if (count_ >= STRIPSEQ_MAX_SEGMENTS)
        return false;
    segments_[count_++] = s;
    return true;
}

/* The segments that stay are moved down over those that go. Nothing reads a
 * slot past the count, so what is left in the vacated ones does not matter. */
void Strip::remove(const Sequencer& seq) {
    uint8_t kept = 0;
    for (uint8_t i = 0; i < count_; ++i)
        if (segments_[i].sequencer_ != &seq)
            segments_[kept++] = segments_[i];
    count_ = kept;
}

void Strip::remove_all() { count_ = 0; }

bool Strip::finished(const Sequencer& seq, int64_t now_ms) const {
    bool any = false;
    for (uint8_t i = 0; i < count_; ++i) {
        if (segments_[i].sequencer_ != &seq)
            continue;
        if (!segments_[i].finished(pixel_count_, now_ms))
            return false;
        any = true;
    }
    return any;
}

void Strip::set_brightness(uint8_t level) { brightness_ = level; }
uint8_t Strip::brightness() const { return brightness_; }

uint32_t Strip::render(int64_t now_ms) {
    /* A loop rather than memset, which would need <cstring>: not a freestanding
     * header in C++20, and outside the two the library includes. The
     * compiler is free to emit memset for it anyway. */
    const size_t bytes = size_t{pixel_count_} * bytes_per_pixel;
    for (size_t i = 0; i < bytes; ++i)
        buffer_[i] = 0;

    uint32_t hold = hold_forever;
    for (uint8_t i = 0; i < count_; ++i) {
        const uint32_t h = segments_[i].paint(buffer_, pixel_count_, brightness_, now_ms);
        if (h < hold)
            hold = h;
    }
    return hold;
}

}  // namespace stripseq
