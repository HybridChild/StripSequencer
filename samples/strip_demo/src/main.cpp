/*
 * Copyright (c) 2026 Esben Dueholm Nørgaard
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* The bring-up app: the library driving the bench strip through the stages
 * described in this sample's README.md. The user button advances to the next.
 *
 * The library never touches hardware or reads a clock. That side is shared with
 * the other samples, in ../common/bench.h: the strip, the frame loop and the
 * button. This file is what each stage shows, and the count of its frames.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <stripseq/stripseq.h>

#include "bench.h"

using namespace stripseq;
using bench::kPixels;
using bench::strip;

static Sequencer seq;

/* Bring-up proves wiring, timing and code paths, not light output. Brightness
 * is applied in the space colors are written in, before gamma, so 64 of 255
 * is about 3% of full light, which keeps eleven pixels at full white well
 * inside what a USB-powered bench supplies. */
static constexpr uint8_t kBrightness = 64;

/* ---- The stages --------------------------------------------------------- */

/* Each stage asks the hardware one question the one before it could not.
 * Solid colors and the gradient are loaded and never played, so they report
 * hold_forever and the frame loop stops: the frame count printed when the
 * button leaves a static stage is 1, or the hold fold is wrong. */

static constexpr auto kRed = SequenceBuilder<1>{}.hold(colors::red, 1000).build_const();

#if STRIPSEQ_WHITE_CHANNEL
/* The white die alone: the one color update_rgb() would silently zero. */
static constexpr auto kWhiteDie =
    SequenceBuilder<1>{}.hold(Color::rgbw(0, 0, 0, 65535), 1000).build_const();
#endif

static constexpr auto kBlink =
    SequenceBuilder<2>{}.hold(colors::red, 500).hold(colors::black, 500).build_const();

static constexpr auto kComet = SequenceBuilder<2>{}
    .hold(colors::rgbwhite, 50)
    .fade_to(colors::black, 450)
    .build_const();

static constexpr auto kRainbow = SequenceBuilder<6>{}
    .fade_to(Color::hsv(0x2AAA, 255, 255), 500)
    .fade_to(Color::hsv(0x5555, 255, 255), 500)
    .fade_to(Color::hsv(0x8000, 255, 255), 500)
    .fade_to(Color::hsv(0xAAAA, 255, 255), 500)
    .fade_to(Color::hsv(0xD555, 255, 255), 500)
    .fade_to(Color::hsv(0x0000, 255, 255), 500)
    .build_const();

static void show_static(Sequence s) {
    seq.load(s);
    strip.add(Segment(0, kPixels, seq));
}

static void show_red(int64_t) { show_static(kRed); }

#if STRIPSEQ_WHITE_CHANNEL
static void show_white_die(int64_t) { show_static(kWhiteDie); }
#endif

static void show_blink(int64_t now) {
    seq.load(kBlink);
    seq.play(now);
    strip.add(Segment(0, kPixels, seq));
}

/* The head runs from pixel 0 toward the far end: a positive delay makes each
 * pixel later than the one before it. */
static void show_comet(int64_t now) {
    seq.load(kComet);
    seq.play(now);
    Segment s(0, kPixels, seq);
    s.set_pixel_delay(16);
    strip.add(s);
}

/* The seam between the last pixel and the first should be as smooth as any
 * other neighbour pair, since the whole wheel is spread across the strip. */
static void show_rainbow(int64_t now) {
    seq.load(kRainbow);
    seq.play(now);
    Segment s(0, kPixels, seq);
    s.spread(3000);
    strip.add(s);
}

static void show_gradient(int64_t) {
    seq.load(kRainbow);
    Segment s(0, kPixels, seq);
    s.spread(3000);
    strip.add(s);
}

struct Stage {
    const char* name;
    void (*show)(int64_t now);
};

static constexpr Stage kStages[] = {
    {"solid red: wiring, permute, power", show_red},
#if STRIPSEQ_WHITE_CHANNEL
    {"white die only: the update_channels path", show_white_die},
#endif
    {"blink: frame loop and hold", show_blink},
    {"comet: stagger and its sign", show_comet},
    {"rainbow: HSV and the ring seam", show_rainbow},
    {"static gradient: an idle workqueue", show_gradient},
};
static constexpr size_t kStageCount = sizeof(kStages) / sizeof(kStages[0]);

static size_t   stage;
static uint32_t frames;
static int64_t  stage_start_ms;

static void count_frame(int64_t) { ++frames; }

/* ---- Stage changes ------------------------------------------------------ */

static void enter_stage(size_t next) {
    strip.remove_all();

    stage = next;
    frames = 0;
    stage_start_ms = k_uptime_get();
    printk("stage %u/%u: %s\n", static_cast<unsigned>(stage + 1),
           static_cast<unsigned>(kStageCount), kStages[stage].name);
    kStages[stage].show(stage_start_ms);

    /* A static stage stopped the frame loop, so the new one must restart it. */
    bench::redraw();
}

/* The time beside the count is what turns it into a rate: about two frames a
 * second for blink, one per 500 ms hold, and one per frame period for comet and
 * rainbow, whose holds are always 0. */
static void advance() {
    printk("  %u frames in %u ms\n", static_cast<unsigned>(frames),
           static_cast<unsigned>(k_uptime_get() - stage_start_ms));
    enter_stage((stage + 1) % kStageCount);
}

int main() {
    if (!bench::start({.pressed = advance, .before_frame = count_frame}))
        return 0;

    strip.set_brightness(kBrightness);
    printk("strip_demo: %u pixels, %s. The user button advances.\n",
           static_cast<unsigned>(kPixels), STRIPSEQ_WHITE_CHANNEL ? "RGBW" : "RGB");
    enter_stage(0);
    return 0;
}
