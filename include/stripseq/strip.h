/*
 * Copyright (c) 2026 Esben Dueholm Nørgaard
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Strip: the segment list and the frame loop.
 *
 * The strip owns its segments; the pixel buffer is yours. Rendering is a pure
 * function of the segments and the time you hand in -- nothing accumulates
 * between frames, and there is no 16-bit shadow buffer, because that would be
 * the per-pixel state docs/DESIGN.md forbids outright.
 *
 * Note what is absent: no LED type, no driver reference, no clock object, no
 * callbacks. Everything platform-shaped lives outside.
 */

#ifndef STRIPSEQ_STRIP_H_
#define STRIPSEQ_STRIP_H_

#include <cstddef>
#include <cstdint>

#include "stripseq/config.h"
#include "stripseq/segment.h"

namespace stripseq::inline STRIPSEQ_SETTINGS {

class Strip {
public:
    /* Neutral packed layout: R,G,B[,W], one byte per channel, no padding.
     * Channel order is the platform's business, not the library's. */
    static constexpr size_t bytes_per_pixel = STRIPSEQ_WHITE_CHANNEL ? 4 : 3;

    /* The buffer's size is deduced rather than passed, and the pixel count
     * follows from it, so neither can drift from the array it describes.
     * constexpr so the object can be constinit at file scope. */
    template <size_t B>
    constexpr explicit Strip(uint8_t (&pixels)[B])
        : buffer_(pixels), pixel_count_(static_cast<uint16_t>(B / bytes_per_pixel)) {
        /* A buffer that does not divide evenly is a channel-count mismatch --
         * usually an RGB-sized buffer handed to an RGBW build, which would
         * otherwise run off the end of the last pixel. */
        static_assert(B % bytes_per_pixel == 0,
                      "Buffer size is not a whole number of pixels -- "
                      "check it against Strip::bytes_per_pixel.");
        static_assert(B / bytes_per_pixel <= UINT16_MAX,
                      "More pixels than a uint16_t index can address.");
    }

    /* Never copied: a copy would keep a list of its own and paint into the same
     * buffer, so a segment added to it would be missing from the original. Pass
     * a reference. */
    Strip(const Strip&) = delete;
    Strip& operator=(const Strip&) = delete;

    /* Puts a copy of s on top of everything already present: segments are
     * painted in the order they were added, and a later one overwrites an
     * earlier one wherever they overlap. So a background goes in first and
     * overlays after it.
     *
     * Pixels past the end of the strip are clipped, neither painted nor waited
     * for.
     *
     * Returns false if the list is full. Not [[nodiscard]]: where the number of
     * segments is fixed when the code is written, a full list is a mistake the
     * first render shows rather than a condition to handle, so placing a
     * segment is a plain statement. */
    bool add(const Segment& s);

    /* The sequencer is the handle for the segments it drives. The application
     * already holds it by name, so a segment needs no ID of its own. One
     * sequencer may drive several segments, and remove() and finished() take
     * them together.
     *
     * Removes every segment seq drives and leaves the rest in order. Having
     * none to remove is not an error, so nobody has to ask first.
     *
     * Removing a segment and adding another on the same sequencer is how one is
     * changed or resized. A segment holds no animation state, so the animation
     * carries on underneath, but the new segment goes on top: to change one
     * that has overlays, add those again after it. */
    void remove(const Sequencer& seq);

    /* Removes every segment, which is how an application switching from one
     * animation to the next starts from an empty list. The brightness is the
     * strip's, not an animation's, and stays. The buffer changes at the next
     * render(), as after any control call. */
    void remove_all();

    /* True when seq is playing a finite sequence and no pixel it drives here
     * will change again: every pixel's lookup, or its ColorFn, reports
     * hold_forever. The hold is a binding contract, so this is right for any
     * ColorFn; without one it comes a full stagger after the sequencer's own
     * playhead reaches the end.
     *
     * Narrower than "nothing here will change again" by the two conditions. A
     * sequencer that is not playing holds forever and is never finished, and
     * nor is one playing an endless sequence, so a static gradient drawn by a
     * ColorFn never is: a finite sequence is how a ColorFn says it is meant to
     * end.
     *
     * False when seq drives nothing here, so code that removes a finished
     * overlay and then reacts to its end does both once.
     *
     * Only an answer, and the strip never acts on it: a finished segment keeps
     * painting its landing color, which a wipe rests on and an alert does not
     * want, and only the caller knows which it is. */
    bool finished(const Sequencer& seq, int64_t now_ms) const;
    template <wrapping_tick T> bool finished(const Sequencer&, T) const = delete;

    void set_brightness(uint8_t level);   /* 0..255, applied during 8-bit conversion */

    /* Paints every segment into the buffer and returns when to come back: the
     * smallest hold across every pixel of every segment. 0 = call again at your
     * frame rate, n = nothing changes for n ms, hold_forever = nothing changes
     * until a control call: play(), seek(), add() and the rest. */
    uint32_t render(int64_t now_ms);
    template <wrapping_tick T> uint32_t render(T) = delete;

private:
    /* Owned outright, which is the point: there is no array to hand in, so two
     * strips cannot be pointed at the same segments.
     *
     * Never leave out the `= {}`. The slots come out the same without it, but
     * GCC 14, which Zephyr's SDK ships, then stops with an internal compiler
     * error on a constinit Strip, because Segment's default constructor is
     * private. */
    Segment  segments_[STRIPSEQ_MAX_SEGMENTS] = {};
    uint8_t  count_ = 0;
    uint8_t* buffer_ = nullptr;
    uint16_t pixel_count_ = 0;
    uint8_t  brightness_ = 255;
};

}  // namespace stripseq

#endif  /* STRIPSEQ_STRIP_H_ */
