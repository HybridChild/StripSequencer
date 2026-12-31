/*
 * Copyright (c) 2026 Esben Dueholm Nørgaard
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* The flame: a whole fire on the strip, drawn by a ColorFn with no heat array.
 *
 * The fire itself is in flame.cpp, which needs nothing but the library. This file
 * puts it on the strip, and steps to the next fire's colors when the user button
 * is pressed. The frame loop and the button are ../common/bench.h's. Every pixel
 * of a fire is mid-change, so the hold is always 0 and the loop simply runs at
 * the frame rate.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <stripseq/stripseq.h>

#include "bench.h"
#include "flame.h"

using namespace stripseq;
using bench::kPixels;
using bench::strip;

static Sequencer seq;

/* The fire keeps burning through a change: the segment is replaced by one with
 * the next ColorFn, and the sequencer's playhead runs on underneath, so the
 * flame's shape carries straight over into the new colors. After the
 * fires come the swatches, which hold forever, so a change renders at once
 * rather than waiting on a frame that is not coming. */
static constexpr size_t kShowCount = kFlameCount + kSwatchCount;
static size_t current;

static const Flame& entry(size_t which) {
    return which < kFlameCount ? flames[which] : swatches[which - kFlameCount];
}

static void show(size_t which) {
    current = which;
    Segment s(0, kPixels, seq);
    s.set_color_fn(entry(current).draw);
    strip.remove(seq);
    strip.add(s);
    strip.set_brightness(entry(current).brightness);
    printk("%s %u/%u: %s\n", current < kFlameCount ? "fire" : "swatch",
           static_cast<unsigned>(current + 1), static_cast<unsigned>(kShowCount),
           entry(current).name);
    bench::redraw();
}

static void advance() { show((current + 1) % kShowCount); }

int main() {
    if (!bench::start({.pressed = advance}))
        return 0;

    printk("flame: %u pixels, %s. Pixel 0 is the base. The user button changes "
           "the colors.\n",
           static_cast<unsigned>(kPixels), STRIPSEQ_WHITE_CHANNEL ? "RGBW" : "RGB");

    /* The fire is drawn from time alone, so its sequencer has nothing loaded:
     * the playhead it hands the fire counts milliseconds since play(). */
    seq.play(k_uptime_get());
    show(0);
    return 0;
}
