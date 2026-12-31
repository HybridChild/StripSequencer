/*
 * Copyright (c) 2026 Esben Dueholm Nørgaard
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Sequencer: the playhead, and the one bit of state around it -- whether the
 * playhead follows the clock or stands still. Why one bit is enough is
 * docs/DESIGN.md, "The sequencer", and which calls start, stop and resume an
 * animation is docs/FEATURES.md, "Playing a sequence".
 *
 * While playing, the sequencer keeps the instant its position was 0 and derives
 * the playhead from the clock on every call. Never store a playhead and advance
 * it each frame: it would drift by every frame that comes late.
 */

#ifndef STRIPSEQ_SEQUENCER_H_
#define STRIPSEQ_SEQUENCER_H_

#include <cstdint>

#include "stripseq/sequence.h"

namespace stripseq::inline STRIPSEQ_SETTINGS {

/* A clock reading narrow enough to wrap while a device runs. Every function
 * that takes now_ms takes int64_t, and has a deleted overload for these:
 * docs/DESIGN.md, "Time". Under Zephyr use k_uptime_get(), never
 * k_uptime_get_32(). Extend any other 32-bit tick to 64 bits first, as
 * docs/FEATURES.md does in "The clock".
 *
 * A concept rather than an overload on uint32_t, for two reasons. uint32_t is
 * unsigned int on one target and unsigned long on another, so an overload on
 * either spelling lets a 32-bit tick of the other through. And as a plain
 * overload it would make play(1000) ambiguous; the concept never matches an
 * int, so a literal still reaches the int64_t overload.
 *
 * The concept tests the type by hand, because neither <type_traits> nor
 * <concepts> is among the two headers the library includes, and Zephyr's
 * minimal C++ library ships neither. An integer type is one with %=, which no
 * enum, pointer or floating-point type has; an unsigned one is one in which -1
 * converts to its largest value. The %= test comes first because it has to:
 * for a pointer, T(-1) is not a constant expression, and that is a hard error
 * rather than an unsatisfied constraint. */
template <typename T>
concept wrapping_tick = requires(T t) { t %= t; } && T(-1) > T(0) && sizeof(T) <= 4;

class Sequencer {
public:
    constexpr Sequencer() = default;

    /* Never copied: a segment refers to its sequencer, so nothing on a strip
     * would follow what is done to a copy, and a function that took one by
     * value would play it to no effect. Pass a reference. */
    Sequencer(const Sequencer&) = delete;
    Sequencer& operator=(const Sequencer&) = delete;

    /* Playhead 0, not playing. A Sequence refers to its steps rather than
     * holding them, so the SequenceBuf behind s must outlive its use, as a
     * segment's sequencer and the strip's buffer must, and a rebuild into it
     * shows on the next render. Passing build_const()'s result directly does
     * not compile; see Sequence. Unload with load(no_sequence). */
    void load(Sequence s);

    /* play:  the playhead follows the clock from wherever it stands.
     * pause: it stops following the clock and keeps its value.
     * seek:  it is set directly, and does not follow the clock until play.
     * play while playing and pause while paused change nothing, so code that
     * repeats either call to be sure never makes the playhead jump. */
    void play(int64_t now_ms);
    void pause(int64_t now_ms);
    void seek(int32_t playhead_ms);

    template <wrapping_tick T> void play(T) = delete;
    template <wrapping_tick T> void pause(T) = delete;

    bool playing() const;
    /* What a segment calls at() on, once per pixel, with that pixel's own
     * staggered playhead. The sequencer cannot do the lookup itself: it knows
     * only the unstaggered playhead. */
    Sequence sequence() const;

    /* The sequencer's position at now_ms, unstaggered, narrowed to a range any
     * stagger can be taken from inside int32_t: [0, loop) for an endless
     * sequence, [-2^30, 2^30] for a finite one. Both are exact through at(),
     * which reads an endless playhead modulo the loop and shows a finite one's
     * start color below 0 and its landing color past its total. A segment asks
     * once per render() and staggers every pixel from the answer.
     *
     * With nothing loaded it runs all the same, on a loop of 2^29 ms, so a
     * ColorFn that draws from time alone needs no sequence: play(now) is
     * enough, and the playhead counts the milliseconds since. It comes back to
     * 0 every 6.2 days, where a pattern keyed off it jumps once. */
    int32_t playhead(int64_t now_ms) const;

    template <wrapping_tick T> int32_t playhead(T) const = delete;

private:
    /* The position before narrowing. In int64_t milliseconds it cannot
     * overflow in any span a device runs for, so nothing here protects it. */
    int64_t position(int64_t now_ms) const;

    /* The one time the sequencer keeps, and playing_ says what it means:
     * playing, the clock reading at which the position is 0; otherwise, the
     * position itself. One field rather than one for each, so that neither can
     * be left out of date. */
    int64_t  anchor_ms_ = 0;
    Sequence sequence_;            /* no_sequence until something is loaded */
    bool     playing_ = false;
};

}  // namespace stripseq

#endif  /* STRIPSEQ_SEQUENCER_H_ */
