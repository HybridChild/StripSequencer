/* An application whose settings may differ from the library's, built by
 * stripseq_check_settings() in cmake/stripseq_compile_fail.cmake. The command
 * line gives this file and the library's sources the same settings: RGB, and
 * four segments. Case 0 keeps them and must link. Each of the others replaces
 * one, in this file alone, and must not.
 */

#if STRIPSEQ_PROBE == 1         /* a Color of eight bytes, for a library that reads six */
#undef STRIPSEQ_WHITE_CHANNEL
#define STRIPSEQ_WHITE_CHANNEL 1
#elif STRIPSEQ_PROBE == 2       /* a Strip with room for two segments, not four */
#undef STRIPSEQ_MAX_SEGMENTS
#define STRIPSEQ_MAX_SEGMENTS 2
#endif

#include <stripseq/stripseq.h>

using namespace stripseq;

static uint8_t buffer[4 * Strip::bytes_per_pixel];

/* color.h is in the settings' namespace like the rest. Named here because the
 * linker would not miss it: no function this file calls takes a Color. */
[[maybe_unused]] static stripseq::STRIPSEQ_SETTINGS::Color color;

int main() {
    Strip strip(buffer);
    strip.render(0);
    return buffer[0];
}
