/*
 * Copyright (c) 2026 Esben Dueholm Nørgaard
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* A whole application in one file: the strip blinks red. Copy it to start one of
 * your own, and see this sample's README.md for what to change. */

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <stripseq/stripseq.h>

#include <stripseq/zephyr/led_strip.h>

using namespace stripseq;

#define STRIP_NODE DT_ALIAS(led_strip)

static constexpr uint16_t kPixels = DT_PROP(STRIP_NODE, chain_length);
static constexpr zephyr::LedStrip out = STRIPSEQ_LED_STRIP_DT_GET(STRIP_NODE);

static uint8_t   buffer[kPixels * Strip::bytes_per_pixel];
static Sequencer seq;
constinit static Strip strip(buffer);

static constexpr auto kBlink =
    SequenceBuilder<2>{}.hold(colors::red, 500).hold(colors::black, 500).build_const();

/* Draws a frame, sends it, and comes back when the picture is about to change. */
static void frame(struct k_work*);
static K_WORK_DELAYABLE_DEFINE(frame_work, frame);

static void frame(struct k_work*) {
    const uint32_t hold = strip.render(k_uptime_get());

    const int err = zephyr::update(out, buffer);
    if (err)
        printk("strip update failed: %d\n", err);

    if (hold != hold_forever)
        k_work_reschedule(&frame_work, K_MSEC(hold != 0 ? hold : 16));   /* 0: a fade, at 60 Hz */
}

int main() {
    if (!device_is_ready(out.dev)) {
        printk("LED strip %s is not ready\n", out.dev->name);
        return 0;
    }

    strip.set_brightness(64);   /* about 3% of full light, easy on a USB port */
    strip.add(Segment(0, kPixels, seq));
    seq.load(kBlink);
    seq.play(k_uptime_get());
    k_work_reschedule(&frame_work, K_NO_WAIT);
    return 0;
}
