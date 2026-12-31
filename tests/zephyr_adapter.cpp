/* The Zephyr module's adapter, zephyr/include/stripseq/zephyr/led_strip.h: that
 * every channel reaches the driver where the chip expects it, through the call
 * that carries it.
 *
 * Zephyr is not here. The headers under tests/fake_zephyr/ stand in for it, with
 * a driver that remembers what it was sent. That the adapter fits the real ones
 * is what building the samples shows.
 *
 * The bytes are letters, so that an order can be read: a red channel is 'r' in
 * the first pixel and 'R' in the second. What the adapter refuses to compile is
 * in tests/compile_fail/zephyr_adapter.cpp.
 */

#include <doctest/doctest.h>

#include <cstring>

/* Kconfig's, which the adapter insists on. */
#define CONFIG_LED_STRIP 1

#include <stripseq/zephyr/led_strip.h>

#include <stripseq/stripseq.h>

using namespace stripseq;

namespace {

FakeDriver driver;

#if STRIPSEQ_WHITE_CHANNEL

/* The devicetree: one node per order, each named after its order. */
#define grbw_color_mapping \
    {LED_COLOR_ID_GREEN, LED_COLOR_ID_RED, LED_COLOR_ID_BLUE, LED_COLOR_ID_WHITE}
#define rgbw_color_mapping \
    {LED_COLOR_ID_RED, LED_COLOR_ID_GREEN, LED_COLOR_ID_BLUE, LED_COLOR_ID_WHITE}
#define wbrg_color_mapping \
    {LED_COLOR_ID_WHITE, LED_COLOR_ID_BLUE, LED_COLOR_ID_RED, LED_COLOR_ID_GREEN}
const device grbw{&driver};
const device rgbw{&driver};
const device wbrg{&driver};

/* constexpr, as an application declares one: it lives in flash. */
constexpr zephyr::LedStrip grbw_strip = STRIPSEQ_LED_STRIP_DT_GET(grbw);
constexpr zephyr::LedStrip rgbw_strip = STRIPSEQ_LED_STRIP_DT_GET(rgbw);
constexpr zephyr::LedStrip wbrg_strip = STRIPSEQ_LED_STRIP_DT_GET(wbrg);

/* What the driver is sent for two pixels, given in the library's order. */
bool sends(const zephyr::LedStrip& out, const char* wire) {
    uint8_t buffer[] = {'r', 'g', 'b', 'w', 'R', 'G', 'B', 'W'};
    driver = {};
    zephyr::update(out, buffer);
    return driver.count == sizeof buffer && std::memcmp(driver.data, wire, sizeof buffer) == 0;
}

#else

const device chip{&driver};
constexpr zephyr::LedStrip grbw_strip = STRIPSEQ_LED_STRIP_DT_GET(chip);

#endif

}  // namespace

#if STRIPSEQ_WHITE_CHANNEL

TEST_CASE("on RGBW, every channel goes out where the color-mapping names it") {
    CHECK(sends(grbw_strip, "grbwGRBW"));
    CHECK(sends(rgbw_strip, "rgbwRGBW"));
    /* Not its own inverse, as a swap of two channels is: a permutation applied
     * the wrong way round passes both of the above. */
    CHECK(sends(wbrg_strip, "wbrgWBRG"));
}

TEST_CASE("on RGBW, the frame goes to update_channels(), which counts channels") {
    uint8_t buffer[3 * 4] = {};
    driver = {};
    zephyr::update(grbw_strip, buffer);
    CHECK(driver.last == DriverCall::UpdateChannels);
    CHECK(driver.count == 12);
}

#else

TEST_CASE("on RGB, the buffer goes to update_rgb() as it stands, which counts pixels") {
    uint8_t buffer[] = {'r', 'g', 'b', 'R', 'G', 'B'};
    driver = {};
    zephyr::update(grbw_strip, buffer);
    CHECK(driver.last == DriverCall::UpdateRgb);
    CHECK(driver.count == 2);
    CHECK(driver.data == buffer);
    CHECK(std::memcmp(buffer, "rgbRGB", sizeof buffer) == 0);
}

#endif

TEST_CASE("a rendered color lights its own LED in the chip") {
    uint8_t   buffer[Strip::bytes_per_pixel];
    Strip     strip(buffer);
    Sequencer seq;
    strip.add(Segment(0, 1, seq));

    /* Where green, red and blue sit: in the chip's order with a white channel,
     * and without one in led_rgb's, which the driver reorders itself. */
    const size_t red = STRIPSEQ_WHITE_CHANNEL ? 1 : 0;
    const size_t green = STRIPSEQ_WHITE_CHANNEL ? 0 : 1;
    const struct { Color color; size_t lit; } cases[] = {
        {colors::red, red},
        {colors::green, green},
        {colors::blue, 2},
#if STRIPSEQ_WHITE_CHANNEL
        {Color::rgbw(0, 0, 0, 65535), 3},
#endif
    };
    for (const auto& c : cases) {
        CAPTURE(c.lit);
        SequenceBuf<1> solid;
        REQUIRE(SequenceBuilder<1>{}.hold(c.color, 1000).build(solid) == Error::None);
        seq.load(solid);
        strip.render(0);
        zephyr::update(grbw_strip, buffer);
        for (size_t j = 0; j < sizeof buffer; ++j)
            CHECK(driver.data[j] == (j == c.lit ? 255 : 0));
    }
}

TEST_CASE("update() returns what the driver returned") {
    uint8_t buffer[Strip::bytes_per_pixel] = {};
    driver = {};
    CHECK(zephyr::update(grbw_strip, buffer) == 0);
    driver.answer = -88;
    CHECK(zephyr::update(grbw_strip, buffer) == -88);
}
