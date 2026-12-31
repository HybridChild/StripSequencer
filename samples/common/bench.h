/*
 * Copyright (c) 2026 Esben Dueholm Nørgaard
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* What the button-driven samples share: the strip, the frame loop that draws
 * it, and the user button. A sample adds its sequences, and what a press does.
 *
 *   int main() {
 *       if (bench::start({.pressed = next}))
 *           show_the_first_thing();
 *       return 0;
 *   }
 *
 * This is the platform side of an application, which the library leaves out. To
 * start one of your own, copy samples/blink instead: its frame loop is this one,
 * in a single file and without the button.
 *
 * The frames and the callbacks run on the system workqueue, which serialises its
 * work items: a press can never land halfway through a render, so nothing here
 * locks. A sample's own work belongs there too.
 */

#ifndef SAMPLES_COMMON_BENCH_H_
#define SAMPLES_COMMON_BENCH_H_

#include <cstdint>

#include <zephyr/devicetree.h>

#include <stripseq/stripseq.h>

namespace bench {

/* The strip's length, from the devicetree. */
inline constexpr uint16_t kPixels = DT_PROP(DT_ALIAS(led_strip), chain_length);

/* The strip, with a buffer behind it that goes out after every render. */
extern stripseq::Strip strip;

struct Callbacks {
    /* The user button was pressed. */
    void (*pressed)();
    /* A frame is about to be drawn for `now`: the place to take away an overlay
     * that has finished. */
    void (*before_frame)(int64_t now) = nullptr;
};

/* Checks the strip's device and the button, and starts listening to the button.
 * Returns false if either is missing, having said which on the console. */
bool start(const Callbacks& callbacks);

/* Draws at once, and from then on as each frame's hold asks. Call it after any
 * change to what the strip shows: the last hold did not know about the change,
 * and may have been hold_forever, which stops the loop. */
void redraw();

}  // namespace bench

#endif  /* SAMPLES_COMMON_BENCH_H_ */
