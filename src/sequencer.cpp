/*
 * Copyright (c) 2026 Esben Dueholm Nørgaard
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Sequencer: deriving the playhead from a clock reading. */

#include "stripseq/sequencer.h"

#include "stripseq/arithmetic.h"

namespace stripseq {

namespace {

/* How far either side of zero a finite sequence's playhead is narrowed to.
 * Exact because the builder refuses a total over 2^29 ms and no pixel lags by
 * as much as 2^23 ms, so every pixel of a playhead clamped at the top is still
 * past every total, and every pixel of one clamped at the bottom is before the
 * start and still inside int32_t. A constant rather than the sequence's own
 * total: a pixel's playhead is this one minus its stagger, so a clamp at the
 * total would leave every staggered pixel short of its landing color forever,
 * and the sequencer cannot add the stagger itself, since it does not know
 * which segments read from it. */
constexpr int64_t finite_limit_ms = int64_t{1} << 30;

/* What the playhead wraps by when the sequence is empty and has no loop of its
 * own: the longest one the builder accepts, so a ColorFn that keeps time by it
 * sees it come round as seldom as possible. */
constexpr uint32_t empty_loop_ms = uint32_t{1} << 29;

}  // namespace

void Sequencer::load(Sequence s) {
    sequence_ = s;
    anchor_ms_ = 0;
    playing_ = false;
}

void Sequencer::play(int64_t now_ms) {
    if (playing_)
        return;   /* anchor_ms_ is an instant already, not a position to start from */
    anchor_ms_ = now_ms - anchor_ms_;
    playing_ = true;
}

void Sequencer::pause(int64_t now_ms) {
    /* No guard needed: while paused, position() answers anchor_ms_ itself, so
     * pausing again changes nothing. */
    anchor_ms_ = position(now_ms);
    playing_ = false;
}

void Sequencer::seek(int32_t playhead_ms) {
    anchor_ms_ = playhead_ms;
    playing_ = false;
}

bool Sequencer::playing() const { return playing_; }

Sequence Sequencer::sequence() const { return sequence_; }

int64_t Sequencer::position(int64_t now_ms) const {
    return playing_ ? now_ms - anchor_ms_ : anchor_ms_;
}

int32_t Sequencer::playhead(int64_t now_ms) const {
    const int64_t p = position(now_ms);

    if (sequence_.endless()) {
        /* Endless: at() reads modulo the loop anyway, so this is exact. For an
         * empty sequence it answers black whatever it is asked, which leaves
         * the choice of loop free. The builder holds the loop to 2^29 ms,
         * inside what wrap() can divide by. */
        uint32_t loop = sequence_.loop_duration_ms();
        if (loop == 0)
            loop = empty_loop_ms;
        return static_cast<int32_t>(detail::wrap(p, loop));
    }

    /* Finite: clamping the answer is enough, because the difference underneath
     * is int64_t and cannot overflow on its way here. */
    const int64_t clamped = p < -finite_limit_ms ? -finite_limit_ms
                          : p > finite_limit_ms  ? finite_limit_ms
                                                 : p;
    return static_cast<int32_t>(clamped);
}

}  // namespace stripseq
