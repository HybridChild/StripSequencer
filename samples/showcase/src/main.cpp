/*
 * Copyright (c) 2026 Esben Dueholm Nørgaard
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* The showcase: what the library can make a strip do, one animation per press
 * of the user button.
 *
 * Unlike strip_demo, nothing here is a check. Each animation is chosen to look
 * like something, and to show one idea from the library: a stagger, a playhead
 * driven from outside, segments painted over each other, a ColorFn that never
 * repeats.
 *
 * What each animation draws is in animations.cpp, which reaches the strip only
 * through the Canvas this file hands it, and the twinkle's ColorFn has a file of
 * its own that needs nothing but the library. The frame loop and the button are
 * ../common/bench.h's.
 *
 * What is left is when things happen. That takes one thing the frame loop does
 * not have: a tick, for the animations that change on their own schedule rather
 * than the sequencer's -- the wipe changing direction, the progress value moving,
 * the alert firing. It runs on the system workqueue as the frames do, so a tick
 * can never land halfway through a render.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <stripseq/stripseq.h>

#include "animation.h"
#include "bench.h"

using namespace stripseq;
using bench::strip;

static Sequencer seq;
static Sequencer seq_b;
constinit static Canvas canvas{strip, seq, seq_b};

static size_t current;

/* An overlay goes once it has finished, as animation.h promises of seq_b. */
static void drop_finished_overlay(int64_t now) {
    if (strip.finished(seq_b, now))
        strip.remove(seq_b);
}

/* ---- The tick ----------------------------------------------------------- */

static void tick(struct k_work* work);
static K_WORK_DELAYABLE_DEFINE(tick_work, tick);

/* A tick changes what the strip shows behind the hold the last frame reported,
 * which may have been hold_forever, so it renders now rather than waiting for
 * a frame that might never come. */
static void tick(struct k_work*) {
    const Animation& a = kAnimations[current];
    a.tick(canvas, k_uptime_get());
    bench::redraw();
    k_work_reschedule(&tick_work, K_MSEC(a.tick_ms));
}

/* ---- Changing animation ------------------------------------------------- */

static void enter(size_t next) {
    k_work_cancel_delayable(&tick_work);
    strip.remove_all();

    current = next;
    printk("%u/%u: %s\n", static_cast<unsigned>(current + 1),
           static_cast<unsigned>(kAnimationCount), kAnimations[current].name);
    const Animation& a = kAnimations[current];
    a.show(canvas, k_uptime_get());
    if (a.tick)
        k_work_reschedule(&tick_work, K_MSEC(a.tick_ms));

    /* The last animation may have stopped the frame loop, so restart it. */
    bench::redraw();
}

static void advance() { enter((current + 1) % kAnimationCount); }

int main() {
    if (!bench::start({.pressed = advance, .before_frame = drop_finished_overlay}))
        return 0;

    /* The strip's, not an animation's: remove_all() leaves it as it is. */
    strip.set_brightness(kBrightness);

    printk("showcase: %u pixels, %s. The user button advances.\n",
           static_cast<unsigned>(kPixels), STRIPSEQ_WHITE_CHANNEL ? "RGBW" : "RGB");
    enter(0);
    return 0;
}
