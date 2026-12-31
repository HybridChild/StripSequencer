/* Probe for stripseq_check_zephyr_adapter() in cmake/stripseq_compile_fail.cmake:
 * one translation unit, compiled once per case with STRIPSEQ_PROBE set to that
 * case's number. Every case but the first is a devicetree, a Kconfig setting or
 * a buffer that would light the wrong LEDs, and the adapter must refuse it.
 *
 * Not part of any target. It is compiled only by try_compile, which reports
 * whether it compiled and what the compiler said. The headers under
 * tests/fake_zephyr/ stand in for Zephyr's.
 */

#if STRIPSEQ_PROBE != 1         /* the application forgot the driver API */
#define CONFIG_LED_STRIP 1
#endif
#if STRIPSEQ_PROBE == 2         /* led_rgb is a byte longer than a pixel */
#define CONFIG_LED_STRIP_RGB_SCRATCH 1
#endif

#include <stripseq/zephyr/led_strip.h>

using namespace stripseq;

#if STRIPSEQ_PROBE == 4         /* no white, as for an RGB chip */
#define chip_color_mapping {LED_COLOR_ID_GREEN, LED_COLOR_ID_RED, LED_COLOR_ID_BLUE}
#elif STRIPSEQ_PROBE == 5       /* green twice, and no blue */
#define chip_color_mapping \
    {LED_COLOR_ID_GREEN, LED_COLOR_ID_RED, LED_COLOR_ID_GREEN, LED_COLOR_ID_WHITE}
#elif STRIPSEQ_PROBE == 6       /* a color the library has no channel for */
#define chip_color_mapping \
    {LED_COLOR_ID_GREEN, LED_COLOR_ID_RED, LED_COLOR_ID_BLUE, LED_COLOR_ID_AMBER}
#else
#define chip_color_mapping \
    {LED_COLOR_ID_GREEN, LED_COLOR_ID_RED, LED_COLOR_ID_BLUE, LED_COLOR_ID_WHITE}
#endif

extern const device chip;
static constexpr zephyr::LedStrip out = STRIPSEQ_LED_STRIP_DT_GET(chip);

#if STRIPSEQ_PROBE == 3         /* the last pixel would go out in part */
static uint8_t buffer[2 * Strip::bytes_per_pixel + 1];
#else
static uint8_t buffer[2 * Strip::bytes_per_pixel];
#endif

int probe() { return zephyr::update(out, buffer); }
