/* The code of README.md and docs/FEATURES.md, compiled and run.
 *
 * Nothing in here is a copy. cmake/stripseq_docs.cmake writes the C++ blocks of
 * each document to a file of its own, and this one includes both, so what the
 * tests run is what a reader copies. The script says how it turns a block into
 * code: the statements under a heading become a function named after it, such as
 * run_comet().
 *
 * The harness supplies only what the documents leave to the reader, such as a
 * now(), which here reads a fake clock. The recipes share the one seq and strip,
 * so every test case begins with begin(), which removes every segment and puts
 * the clock back at its origin. No SUBCASE appears below: doctest re-runs a test
 * case from the top for each one, and a recipe's add() would then run twice.
 *
 * Each recipe is checked twice over. Property assertions compare frames with
 * each other, or with the recipe's own arithmetic, so they hold in every
 * variant and say what broke. A golden hash per recipe then pins the exact
 * bytes and holds over a table of timestamps, one table of hashes per
 * behavioral configuration.
 */

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>   /* range-for over a braced list; gcc insists */
#include <type_traits>

#include <stripseq/stripseq.h>

#include "support.h"

/* ------------------------------------------------------------------------ */
/* The documents                                                            */
/* ------------------------------------------------------------------------ */

namespace {

/* A second before 2^32 ms, so every table of timestamps below crosses the
 * point where a uint32_t reading would wrap. A narrowing anywhere between
 * now() and the playhead cancels out of any difference taken on one side of
 * it; across it, the narrowing is a 2^32 ms jump mid-recipe. */
constexpr int64_t kOrigin = (int64_t{1} << 32) - 1000;

int64_t clock_ms = kOrigin;

/* What the documents call and leave to the reader. */
int64_t now() { return clock_ms; }
void send_to_strip(const uint8_t*, size_t) {}
void wait_for_event() {}
void sleep_ms(uint32_t) {}

uint8_t pwm[3];
void set_pwm(uint8_t r, uint8_t g, uint8_t b) {
    pwm[0] = r;
    pwm[1] = g;
    pwm[2] = b;
}

}  // namespace

/* A namespace each, since both declare a buffer, a seq and a strip. */
namespace readme {
#include "readme.inc"
}

namespace features {
#include "features.inc"
}

using namespace features;

/* The declaration the guide shows is the library's own. */
static_assert(std::is_same_v<features::ColorFn, stripseq::ColorFn>);

/* ------------------------------------------------------------------------ */
/* The harness                                                              */
/* ------------------------------------------------------------------------ */

static constexpr size_t kBytes = sizeof(buffer);

/* Every test case starts here: an empty strip, and the clock at its origin.
 * load() resets a sequencer, so nothing else carries over between recipes. */
static void begin() {
    strip.remove_all();
    clock_ms = kOrigin;
}

/* Moves the clock to `offset` ms after the origin and renders there. */
static uint32_t render_at(int64_t offset) {
    clock_ms = kOrigin + offset;
    return strip.render(now());
}

static void copy_frame(uint8_t (&to)[kBytes]) {
    for (size_t k = 0; k < kBytes; ++k)
        to[k] = buffer[k];
}

/* Whether pixel i of frame a holds the same bytes as pixel j of frame b. */
static bool same_pixel(const uint8_t* a, uint16_t i, const uint8_t* b, uint16_t j) {
    return same_bytes(a + size_t{i} * Strip::bytes_per_pixel,
                      b + size_t{j} * Strip::bytes_per_pixel, Strip::bytes_per_pixel);
}

/* Whether every channel of pixel i in frame a is no brighter than pixel j in
 * frame b. Per byte, so it holds whatever the channel count is. */
static bool no_brighter(const uint8_t* a, uint16_t i, const uint8_t* b, uint16_t j) {
    for (size_t k = 0; k < Strip::bytes_per_pixel; ++k)
        if (a[size_t{i} * Strip::bytes_per_pixel + k] > b[size_t{j} * Strip::bytes_per_pixel + k])
            return false;
    return true;
}

static bool all_pixels_alike() {
    for (uint16_t i = 1; i < kPixels; ++i)
        if (!same_pixel(buffer, i, buffer, 0))
            return false;
    return true;
}

/* ------------------------------------------------------------------------ */
/* Properties                                                               */
/* ------------------------------------------------------------------------ */

TEST_CASE("Playing a sequence: four calls, and the playhead stands where the last put it") {
    begin();
    run_playing_a_sequence();
    CHECK_FALSE(seq.playing());
    CHECK(seq.playhead(now()) == 250);
}

TEST_CASE("The clock: a 32-bit tick extends across its wrap") {
    Clock64 extend;
    CHECK(extend(UINT32_MAX - 99) == int64_t{UINT32_MAX} - 99);
    CHECK(extend(UINT32_MAX) == int64_t{UINT32_MAX});
    CHECK(extend(0) == int64_t{1} << 32);
    CHECK(extend(4000) == (int64_t{1} << 32) + 4000);
}

TEST_CASE("Drawing with a function: sparkle keeps its hold, and lights about an eighth") {
    begin();
    run_drawing_with_a_function_2();

    /* 30 pixels in 200 slots of 128 ms. The picture stays as it is for the
     * whole of the hold, and is drawn from the time alone. */
    int lit = 0;
    uint8_t before[kBytes];
    for (int64_t slot = 0; slot < 200; ++slot) {
        CHECK(render_at(slot * 128) == 128);
        copy_frame(before);
        for (uint16_t i = 0; i < kPixels; ++i)
            lit += shows(buffer, i, colors::rgbwhite) ? 1 : 0;
        CHECK(render_at(slot * 128 + 127) == 1);
        CHECK(same_bytes(buffer, before, kBytes));
    }
    CHECK(lit > 600);
    CHECK(lit < 900);   /* an eighth is 750 */
}

TEST_CASE("Brightness and gamma: a channel goes dark below the brightness the guide names") {
    const struct {
        uint8_t channel, first_lit;
    } rows[] = {{255, 22}, {128, 43}, {64, 87}};
    for (const auto& row : rows) {
        uint8_t out[Strip::bytes_per_pixel];
        CAPTURE(row.channel);
        to_bytes(Color::rgb8(row.channel, 0, 0), static_cast<uint8_t>(row.first_lit - 1), out);
        CHECK(out[0] == 0);
        to_bytes(Color::rgb8(row.channel, 0, 0), row.first_lit, out);
        CHECK(out[0] > 0);
    }
}

TEST_CASE("Solid color: never drawn twice, unless someone plays it") {
    begin();
    run_solid_color();
    CHECK(render_at(0) == hold_forever);
    CHECK(all_pixels_alike());
    CHECK(shows(buffer, 0, colors::blue));

    /* What the recipe warns about: the same picture, and a wake-up a second. */
    seq.play(now());
    CHECK(render_at(0) == 1000);
    CHECK(render_at(1000) == 1000);
    CHECK(shows(buffer, 0, colors::blue));
}

TEST_CASE("Fading to a new color: each fade starts from the color that shows, and lands") {
    begin();
    run_solid_color();
    render_at(0);
    strip.remove(seq);
    run_fading_to_a_new_color();

    /* The first from the solid blue. */
    render_at(0);
    CHECK(shows(buffer, 0, colors::blue));

    /* The second from the middle of the first, without a jump. */
    uint8_t before[kBytes];
    CHECK(render_at(150) == 0);
    copy_frame(before);
    CHECK_FALSE(shows(buffer, 0, colors::blue));
    CHECK_FALSE(shows(buffer, 0, colors::green));
    show_status(colors::red);
    render_at(150);
    CHECK(same_bytes(buffer, before, kBytes));

    CHECK(render_at(449) == 0);
    CHECK(render_at(450) == hold_forever);
    CHECK(all_pixels_alike());
    CHECK(shows(buffer, 0, colors::red));
}

TEST_CASE("Blink: the whole strip alternates red and black every 500 ms") {
    begin();
    run_blink();

    for (int64_t k = 0; k < 8; ++k) {
        const Color want = k % 2 == 0 ? colors::red : colors::black;
        CHECK(render_at(k * 500) == 500);
        CHECK(all_pixels_alike());
        CHECK(shows(buffer, 0, want));

        render_at(k * 500 + 250);
        CHECK(all_pixels_alike());
        CHECK(shows(buffer, 0, want));
    }
}

TEST_CASE("Breathe: black, rising to white at 1000 ms, falling to black at 2000") {
    begin();
    run_breathe();

    uint8_t previous[kBytes];
    render_at(0);
    CHECK(all_pixels_alike());
    CHECK(shows(buffer, 0, colors::black));
    copy_frame(previous);

    /* Monotonic per channel, in each direction. Deliberately not symmetric
     * about 1000 ms: progress is floored, so the rise at 1000 - t and the
     * fall at 1000 + t sample the curve at points that do not mirror. */
    for (int64_t t = 1; t <= 2000; ++t) {
        render_at(t);
        REQUIRE(all_pixels_alike());
        if (t <= 1000)
            REQUIRE(no_brighter(previous, 0, buffer, 0));
        else
            REQUIRE(no_brighter(buffer, 0, previous, 0));
        copy_frame(previous);
    }

    render_at(1000);
    CHECK(shows(buffer, 0, colors::rgbwhite));
    render_at(2000);
    CHECK(shows(buffer, 0, colors::black));

    CHECK(render_at(500) == 0);
    CHECK(render_at(1500) == 0);
}

TEST_CASE("Comet: brightness falls monotonically back from the head") {
    begin();
    run_comet();

    for (int64_t t = 0; t < 3000; t += 7) {
        render_at(t);

        /* Pixel i is at t - 16 i in the 500 ms loop. The head is the pixel
         * earliest in it; walking back from there, down the strip and round
         * to the far end, every pixel is later in the loop than the one
         * before. 29 x 16 + 36 = 500, so the walk never comes back round. */
        auto phase = [t](uint16_t i) { return ((t - 16 * int64_t{i}) % 500 + 500) % 500; };
        uint16_t head = 0;
        for (uint16_t i = 1; i < kPixels; ++i)
            if (phase(i) < phase(head))
                head = i;

        CAPTURE(t);
        CAPTURE(head);
        REQUIRE(shows(buffer, head, colors::rgbwhite));
        for (uint16_t step = 1; step < kPixels; ++step) {
            const auto here = static_cast<uint16_t>((head + kPixels - step) % kPixels);
            const auto ahead = static_cast<uint16_t>((here + 1) % kPixels);
            REQUIRE(no_brighter(buffer, here, buffer, ahead));
        }
    }
}

TEST_CASE("Rainbow cycle: each pixel shows what its predecessor showed 100 ms earlier") {
    begin();
    run_rainbow();

    /* 3000 ms over 30 pixels is exactly 100 each, so the comparison is exact,
     * and the seam on the ring obeys the same rule as every other pair. */
    uint8_t earlier[kBytes];
    for (int64_t t = 100; t < 6100; t += 13) {
        render_at(t - 100);
        copy_frame(earlier);
        render_at(t);
        CAPTURE(t);
        for (uint16_t i = 1; i < kPixels; ++i)
            REQUIRE(same_pixel(buffer, i, earlier, i - 1));
        REQUIRE(same_pixel(buffer, 0, earlier, kPixels - 1));
    }
}

TEST_CASE("Static gradient: the same frame at any time, held forever") {
    begin();
    run_static_gradient();

    uint8_t first[kBytes];
    CHECK(render_at(0) == hold_forever);
    copy_frame(first);

    CHECK(render_at(int64_t{30} * 24 * 3600 * 1000) == hold_forever);
    CHECK(same_bytes(buffer, first, kBytes));
}

TEST_CASE("Wipe: green lands pixel by pixel, and stays until its segment is removed") {
    begin();
    run_wipe();

    /* The last pixel lags 29 x 30 ms and its fade is 200. */
    constexpr int64_t landed = 200 + 29 * 30;

    for (int64_t t : {int64_t{0}, int64_t{199}, int64_t{1000}, landed - 1}) {
        clock_ms = kOrigin + t;
        CAPTURE(t);
        CHECK_FALSE(strip.finished(seq, now()));
    }

    clock_ms = kOrigin + landed;
    CHECK(strip.finished(seq, now()));
    CHECK(render_at(landed) == hold_forever);
    for (uint16_t i = 0; i < kPixels; ++i)
        CHECK(shows(buffer, i, colors::green));

    /* Still green long after, because nothing removed it. */
    CHECK(render_at(landed + 60000) == hold_forever);
    for (uint16_t i = 0; i < kPixels; ++i)
        CHECK(shows(buffer, i, colors::green));

    /* The segment is all that keeps it green. */
    strip.remove(seq);
    CHECK(render_at(landed + 60000) == hold_forever);
    for (uint16_t i = 0; i < kPixels; ++i)
        CHECK(shows(buffer, i, colors::black));
}

/* Whether pixel i is part-lit: every byte that differs between black and red
 * lies strictly between the two. Its exact value moves with gamma. */
static bool part_lit(uint16_t i) {
    uint8_t dark[Strip::bytes_per_pixel];
    uint8_t lit[Strip::bytes_per_pixel];
    to_bytes(colors::black, 255, dark);
    to_bytes(colors::red, 255, lit);
    for (size_t k = 0; k < Strip::bytes_per_pixel; ++k) {
        const uint8_t b = buffer[size_t{i} * Strip::bytes_per_pixel + k];
        if (dark[k] == lit[k] ? b != dark[k] : !(dark[k] < b && b < lit[k]))
            return false;
    }
    return true;
}

TEST_CASE("Progress bar: the playhead is the value") {
    begin();
    run_progress_bar();

    set_progress(0);
    render_at(0);
    for (uint16_t i = 0; i < kPixels; ++i)
        CHECK(shows(buffer, i, colors::black));

    /* A playhead of 75: pixels 0..6 are past their fade, and pixel 7 is 5 ms
     * into its 10. */
    set_progress(25);
    render_at(0);
    for (uint16_t i = 0; i < 7; ++i)
        CHECK(shows(buffer, i, colors::red));
    CHECK(part_lit(7));
    for (uint16_t i = 8; i < kPixels; ++i)
        CHECK(shows(buffer, i, colors::black));

    /* Here the boundary falls exactly between two pixels, so none is
     * part-lit. */
    set_progress(50);
    render_at(0);
    for (uint16_t i = 0; i < 15; ++i)
        CHECK(shows(buffer, i, colors::red));
    for (uint16_t i = 15; i < kPixels; ++i)
        CHECK(shows(buffer, i, colors::black));

    set_progress(100);
    render_at(0);
    for (uint16_t i = 0; i < kPixels; ++i)
        CHECK(shows(buffer, i, colors::red));
}

TEST_CASE("Meter: green at one end, red at the other, and lit as far as the bar") {
    begin();
    run_meter();

    set_progress(100);
    CHECK(render_at(0) == hold_forever);   /* nothing is playing */
    CHECK(shows(buffer, 0, colors::green));
    CHECK(shows(buffer, kPixels - 1, colors::red));
    uint8_t full[kBytes];
    copy_frame(full);

    /* 75 of 300 ms, as for the progress bar: pixel 7 is half lit. */
    set_progress(25);
    render_at(0);
    for (uint16_t i = 0; i < 7; ++i)
        CHECK(same_pixel(buffer, i, full, i));
    CHECK(no_brighter(buffer, 7, full, 7));
    CHECK_FALSE(same_pixel(buffer, 7, full, 7));
    CHECK_FALSE(shows(buffer, 7, colors::black));
    for (uint16_t i = 8; i < kPixels; ++i)
        CHECK(shows(buffer, i, colors::black));
}

TEST_CASE("Two animations side by side: each half paints what it paints alone") {
    begin();
    run_two_animations_side_by_side();

    uint8_t alone_a[kBytes];
    uint8_t alone_b[kBytes];
    Strip scratch_a(alone_a);
    Strip scratch_b(alone_b);
    REQUIRE(scratch_a.add(Segment(0, 15, seq_a)));
    REQUIRE(scratch_b.add(Segment(15, 15, seq_b)));

    for (int64_t t = 0; t < 3000; t += 11) {
        const uint32_t hold = render_at(t);
        const uint32_t hold_a = scratch_a.render(now());
        const uint32_t hold_b = scratch_b.render(now());
        CAPTURE(t);
        CHECK(hold == (hold_a < hold_b ? hold_a : hold_b));
        for (uint16_t i = 0; i < 15; ++i) {
            REQUIRE(same_pixel(buffer, i, alone_a, i));
            REQUIRE(shows(alone_b, i, colors::black));
        }
        for (uint16_t i = 15; i < kPixels; ++i) {
            REQUIRE(same_pixel(buffer, i, alone_b, i));
            REQUIRE(shows(alone_a, i, colors::black));
        }
    }
}

TEST_CASE("Two halves converging: a reflection, moving one pixel toward the center every 20 ms") {
    begin();
    run_two_halves_converging();

    uint8_t before[kBytes];
    for (int64_t t = 0; t < 3000; t += 13) {
        render_at(t);
        copy_frame(before);
        render_at(t + 20);
        CAPTURE(t);
        for (uint16_t k = 0; k < 14; ++k)
            REQUIRE(same_pixel(buffer, k + 1, before, k));
        for (uint16_t i = 0; i < 15; ++i)
            REQUIRE(same_pixel(buffer, i, buffer, kPixels - 1 - i));
    }
}

TEST_CASE("Twinkle: thirty distinct phases, all inside the loop") {
    begin();
    run_twinkle();

    /* White for one instant in each loop, so a loop is 1980 ms. */
    REQUIRE(kTwinkle.at(80).color == colors::rgbwhite);
    REQUIRE(kTwinkle.at(80 + 1980).color == colors::rgbwhite);
    int32_t offsets[kPixels];
    for (uint16_t i = 0; i < kPixels; ++i) {
        offsets[i] = static_cast<int32_t>(hash(i) % 1980);
        for (uint16_t j = 0; j < i; ++j)
            CHECK(offsets[i] != offsets[j]);
    }

    /* Distinct is not enough: a multiplicative hash reduced by % gives thirty
     * distinct offsets whose neighbors sit one of only two distances apart,
     * and the strip fires as a chase. Unrelated phases make nearly every
     * neighbor's distance its own. */
    int32_t steps[kPixels - 1];
    int distinct_steps = 0;
    for (uint16_t i = 0; i + 1 < kPixels; ++i) {
        steps[i] = (offsets[i + 1] - offsets[i] + 1980) % 1980;
        bool seen = false;
        for (uint16_t j = 0; j < i; ++j)
            seen = seen || steps[j] == steps[i];
        distinct_steps += seen ? 0 : 1;
    }
    CHECK(distinct_steps >= 25);

    /* And the strip paints them: pixel 0's offset is 0, so pixel i shows now
     * what pixel 0 showed offsets[i] ms ago. */
    REQUIRE(offsets[0] == 0);
    uint8_t earlier[kBytes];
    for (int64_t t = 2000; t < 6000; t += 97) {
        render_at(t);
        uint8_t now_frame[kBytes];
        copy_frame(now_frame);
        CAPTURE(t);
        for (uint16_t i = 1; i < kPixels; ++i) {
            render_at(t - offsets[i]);
            copy_frame(earlier);
            REQUIRE(same_pixel(now_frame, i, earlier, 0));
        }
    }
}

/* The breathe painted alone, on a strip of its own, at the current now(). */
static void render_breathe_alone(uint8_t (&into)[kBytes]) {
    Strip scratch(into);
    REQUIRE(scratch.add(Segment(0, kPixels, background_seq)));
    scratch.render(now());
}

TEST_CASE("Alert over a background: the breathe resumes where it would have been") {
    begin();
    start_background();
    render_at(400);
    raise_alert();

    /* While the alert runs it covers the breathe entirely. */
    render_at(400 + 60);
    for (uint16_t i = 0; i < kPixels; ++i)
        CHECK(shows(buffer, i, colors::red));

    /* It ends on 120 ms of black, which covers the breathe to the last. */
    uint8_t alone[kBytes];
    clock_ms = kOrigin + 400 + 719;
    run_alert_over_a_background_2();
    render_at(400 + 719);
    render_breathe_alone(alone);
    CHECK(shows(buffer, 0, colors::black));
    CHECK_FALSE(same_bytes(buffer, alone, kBytes));

    clock_ms = kOrigin + 400 + 720;
    run_alert_over_a_background_2();
    for (int64_t t = 400 + 720; t < 7000; t += 41) {
        render_at(t);
        render_breathe_alone(alone);
        CAPTURE(t);
        REQUIRE(same_bytes(buffer, alone, kBytes));
    }
}

TEST_CASE("Alert over a background: cancel_alert removes it early and leaves the breathe") {
    begin();
    start_background();
    render_at(400);
    raise_alert();

    clock_ms = kOrigin + 400 + 300;
    cancel_alert();

    uint8_t alone[kBytes];
    render_at(400 + 300);
    render_breathe_alone(alone);
    CHECK(same_bytes(buffer, alone, kBytes));
}

TEST_CASE("Alert over a background: raising it again restarts it rather than stacking") {
    begin();
    start_background();
    render_at(400);
    raise_alert();

    clock_ms = kOrigin + 400 + 300;
    raise_alert();
    CHECK(free_slots(strip) == STRIPSEQ_MAX_SEGMENTS - 2);   /* the breathe and one alert */

    /* Restarted at 700, so it runs a full 720 ms from there, well past where
     * the first raise would have ended. */
    uint8_t alone[kBytes];
    clock_ms = kOrigin + 700 + 719;
    run_alert_over_a_background_2();
    render_at(700 + 719);
    CHECK(shows(buffer, 0, colors::black));

    clock_ms = kOrigin + 700 + 720;
    run_alert_over_a_background_2();
    render_at(700 + 720);
    render_breathe_alone(alone);
    CHECK(same_bytes(buffer, alone, kBytes));
}

TEST_CASE("A single LED: what it shows is what a strip would") {
    begin();
    run_a_single_led();
    run_breathe();
    for (int64_t t = 0; t <= 2000; t += 50) {
        const uint32_t hold = render_at(t);
        run_a_single_led_2();
        CHECK(led.render(now()) == hold);
        CHECK(pwm[0] == buffer[0]);
        CHECK(pwm[1] == buffer[1]);
        CHECK(pwm[2] == buffer[2]);
    }
}

/* ------------------------------------------------------------------------ */
/* Golden hashes                                                            */
/* ------------------------------------------------------------------------ */

namespace {

/* Offsets from the origin, in rendering order. They cross 1000 ms -- the
 * 2^32 point -- and they include the edges the recipes care about: Blink's
 * 500s, Comet's 50, Wipe's 1070, the alert's 720 after it is raised at 500,
 * and a day later for whatever holds forever. */
constexpr int64_t kTimestamps[] = {
    0,    1,    16,   49,   50,   99,   100,  250,  499,  500,  501,  719,
    720,  999,  1000, 1001, 1069, 1070, 1219, 1220, 1500, 1980, 2000, 2999,
    3000, 4500, 6000, int64_t{24} * 3600 * 1000,
};

constexpr uint32_t kFnvBasis = 2166136261u;
constexpr uint32_t kFnvPrime = 16777619u;

uint32_t fnv1a(uint32_t h, uint8_t byte) { return (h ^ byte) * kFnvPrime; }

void raise_alert_at_500(size_t /*frame*/, int64_t offset) {
    if (offset == 500)
        raise_alert();
    run_alert_over_a_background_2();
}

/* In the middle of the first fade, whose own color is where this one starts. */
void show_red_at_100(size_t /*frame*/, int64_t offset) {
    if (offset == 100)
        show_status(colors::red);
}

/* The Progress bar's sequencer is never played, so the timestamps alone would
 * hash one black frame over and over. Its value is what moves it: the frames
 * walk these percentages instead, which put the boundary inside a pixel and
 * exactly between two. */
constexpr uint8_t kPercents[] = {0, 1, 3, 25, 33, 50, 67, 99, 100};

void walk_progress(size_t frame, int64_t /*offset*/) {
    set_progress(kPercents[frame % (sizeof(kPercents) / sizeof(kPercents[0]))]);
}

struct Recipe {
    const char* name;
    void (*start)();                 /* begin() has run and now() is the origin */
    void (*before_frame)(size_t frame, int64_t offset);   /* may be null */
};

constexpr Recipe kRecipes[] = {
    {"Solid color",                 run_solid_color,                 nullptr},
    {"Fading to a new color",       run_fading_to_a_new_color,       show_red_at_100},
    {"Blink",                       run_blink,                       nullptr},
    {"Breathe",                     run_breathe,                     nullptr},
    {"Comet",                       run_comet,                       nullptr},
    {"Rainbow",                     run_rainbow,                     nullptr},
    {"Static gradient",             run_static_gradient,             nullptr},
    {"Wipe",                        run_wipe,                        nullptr},
    {"Progress bar",                run_progress_bar,                walk_progress},
    {"Meter",                       run_meter,                       walk_progress},
    {"Twinkle",                     run_twinkle,                     nullptr},
    {"Two animations side by side", run_two_animations_side_by_side, nullptr},
    {"Two halves converging",       run_two_halves_converging,       nullptr},
    {"Alert over a background",     start_background,                raise_alert_at_500},
};

constexpr size_t kRecipeCount = sizeof(kRecipes) / sizeof(kRecipes[0]);

/* FNV-1a over every frame's bytes and the hold render() returned, in
 * timestamp order, so a drifting hold is caught as surely as a drifting
 * color. */
uint32_t golden_hash(const Recipe& recipe) {
    begin();
    recipe.start();
    uint32_t h = kFnvBasis;
    size_t frame = 0;
    for (int64_t offset : kTimestamps) {
        clock_ms = kOrigin + offset;
        if (recipe.before_frame)
            recipe.before_frame(frame, offset);
        ++frame;
        const uint32_t hold = strip.render(now());
        for (size_t k = 0; k < kBytes; ++k)
            h = fnv1a(h, buffer[k]);
        for (int shift = 0; shift < 32; shift += 8)
            h = fnv1a(h, static_cast<uint8_t>(hold >> shift));
    }
    return h;
}

/* One table per channel count. tight has no table of its own: a capacity has
 * no business reaching the output, so it must match the default's. Regenerate
 * deliberately, with the skipped case below, and review the diff. */
#if !STRIPSEQ_WHITE_CHANNEL
constexpr uint32_t kGolden[] = {
    0x5DA56C8Du,  /* Solid color */
    0x0032418Fu,  /* Fading to a new color */
    0x2E7AF85Du,  /* Blink */
    0x6D65D87Fu,  /* Breathe */
    0x47EB87BCu,  /* Comet */
    0x1B564ABFu,  /* Rainbow */
    0x16368FF5u,  /* Static gradient */
    0x36B89F90u,  /* Wipe */
    0x485069ECu,  /* Progress bar */
    0xC085F950u,  /* Meter */
    0x49A0F6BFu,  /* Twinkle */
    0x2BE780C7u,  /* Two animations side by side */
    0xCE36F069u,  /* Two halves converging */
    0xF6536567u,  /* Alert over a background */
};
#else
constexpr uint32_t kGolden[] = {
    0x179CAED5u,  /* Solid color */
    0x76B96979u,  /* Fading to a new color */
    0x6B34857Fu,  /* Blink */
    0x708BDB15u,  /* Breathe */
    0xAE9C2180u,  /* Comet */
    0x453F37AFu,  /* Rainbow */
    0xDC6FC5A5u,  /* Static gradient */
    0xE4FFEE26u,  /* Wipe */
    0x9F3FF124u,  /* Progress bar */
    0x558B90C0u,  /* Meter */
    0x9BFC22C7u,  /* Twinkle */
    0xEFD09AE5u,  /* Two animations side by side */
    0x0EDAA2A5u,  /* Two halves converging */
    0xF2C98435u,  /* Alert over a background */
};
#endif

static_assert(sizeof(kGolden) / sizeof(kGolden[0]) == kRecipeCount,
              "one golden hash per recipe");

}  // namespace

TEST_CASE("every recipe matches its golden hash") {
    for (const Recipe& recipe : kRecipes) {
        INFO(recipe.name);
        CHECK(golden_hash(recipe) == kGolden[&recipe - kRecipes]);
    }
}

/* Prints this variant's table as source, to paste over the matching one
 * above. Run in default and in rgbw:
 *
 *   build/tests_default -tc='print the golden hashes' --no-skip
 */
TEST_CASE("print the golden hashes" * doctest::skip()) {
    std::printf("#if %sSTRIPSEQ_WHITE_CHANNEL\n", STRIPSEQ_WHITE_CHANNEL ? "" : "!");
    std::printf("constexpr uint32_t kGolden[] = {\n");
    for (const Recipe& recipe : kRecipes)
        std::printf("    0x%08Xu,  /* %s */\n", static_cast<unsigned>(golden_hash(recipe)),
                    recipe.name);
    std::printf("};\n");
}
