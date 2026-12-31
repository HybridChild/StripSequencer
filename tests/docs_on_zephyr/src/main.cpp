/* The code of docs/FEATURES.md in a Zephyr application: all of it, so that the
 * blocks under "On Zephyr" find what the sections before them define.
 * tests/docs.cpp says how a document becomes a file to include, and runs it.
 */

#include <zephyr/kernel.h>

#include <stripseq/stripseq.h>

#include <stripseq/zephyr/led_strip.h>

namespace {

/* What the guide leaves to the reader. */
int64_t now() { return k_uptime_get(); }
void set_pwm(uint8_t, uint8_t, uint8_t) {}

}  // namespace

namespace features {
#include "features.inc"
}

int main() {
    features::start_background();
    features::raise_alert();
    k_work_submit(&features::next_work);
    return 0;
}
