/* Segment: the stagger, the ColorFn, and the finished() question.
 *
 * A segment paints only through a strip, so most cases here render a one-
 * segment strip and read the pixels back. They are grouped by what the segment
 * promises. spread() fits a span to a ring without a seam. The setters clamp a
 * delay the pixel loop could not multiply, so no pixel's playhead leaves
 * int32_t at either end of the sequencer's. A sequencer that is not playing
 * holds forever. And finished() is true exactly when the last pixel lands,
 * whichever pixel that is.
 */

#include <doctest/doctest.h>

#include <cstdint>
#include <initializer_list>   /* range-for over a braced list; gcc insists */

#include <stripseq/segment.h>
#include <stripseq/sequence.h>
#include <stripseq/sequencer.h>
#include <stripseq/strip.h>

#include "support.h"

using namespace stripseq;

namespace {

constexpr uint16_t kPixels = 10;
constexpr size_t kBytes = kPixels * Strip::bytes_per_pixel;

constexpr int64_t ms_per_day = 24 * 60 * 60 * 1000;

/* The furthest a pixel can lag: a lag in 1/256 ms has to fit in int32_t. */
constexpr int64_t largest_lag_ms = (int64_t{1} << 23) - 1;

/* The Wipe recipe's sequence: black, 200 ms of fade, then green for good. */
constexpr auto wipe = SequenceBuilder<1>{}
                              .start_color(colors::black)
                              .fade_to(colors::green, 200)
                              .landing_color(colors::green)
                              .repeat(1)
                              .build_const();

/* 777 ms a loop, which divides neither a power of two nor a day. */
constexpr auto endless_777 =
    SequenceBuilder<2>{}.hold(colors::red, 400).fade_to(colors::green, 377).build_const();

/* Finite, with start, middle and landing all different, so a pixel at either
 * end of the timeline shows which end it is at. */
constexpr auto three_colors = SequenceBuilder<1>{}
                                      .start_color(colors::blue)
                                      .fade_to(colors::red, 1000)
                                      .landing_color(colors::green)
                                      .repeat(1)
                                      .build_const();

/* Always mid-fade, so a hold of 0 everywhere on a playing sequencer. */
constexpr auto breathe = SequenceBuilder<2>{}
                                 .fade_to(colors::rgbwhite, 1000)
                                 .fade_to(colors::black, 1000)
                                 .build_const();

Sample never_still(int32_t, uint16_t, uint16_t) { return {colors::red, 0}; }
Sample always_still(int32_t, uint16_t, uint16_t) { return {colors::red, hold_forever}; }

/* What a ColorFn was called with, per index. Recorded rather than encoded in
 * the color it returns, because gamma folds small channel values together and
 * would hide a wrong argument. */
struct Call {
    bool     seen;
    int32_t  playhead_ms;
    uint16_t count;
};
constexpr uint16_t kLongest = 511;
Call calls[kLongest];

Sample recorded(int32_t playhead_ms, uint16_t index, uint16_t count) {
    if (index < kLongest)
        calls[index] = {true, playhead_ms, count};
    return {colors::green, 0};
}

/* Leaves in `calls` where each pixel of s looks when its sequencer stands at 0,
 * on a strip as long as the longest ring asked about. */
void record(Segment s) {
    static uint8_t buffer[kLongest * Strip::bytes_per_pixel];
    Strip strip(buffer);
    s.set_color_fn(recorded);
    REQUIRE(strip.add(s));
    strip.render(0);
}

/* A sequence, and what a test has to know about it that it does not say. */
struct Timeline {
    const char* name;
    Sequence    sequence;
    int64_t     loop_ms;   /* 0 if it is finite */
};
constexpr Timeline kWipe{"wipe", wipe, 0};
constexpr Timeline kThreeColors{"three_colors", three_colors, 0};
constexpr Timeline kEndless777{"endless_777", endless_777, 777};

/* What a pixel at `position` shows, worked out in int64_t rather than through
 * the narrowed playhead: modulo the loop for an endless sequence, and pinned to
 * either end of int32_t for a finite one, which is past both of its ends. */
Color shown_at(const Timeline& t, int64_t position) {
    const Sequence s = t.sequence;
    if (t.loop_ms != 0)
        return s.at(static_cast<int32_t>(((position % t.loop_ms) + t.loop_ms) % t.loop_ms)).color;
    const int64_t pinned = position > INT32_MAX ? INT32_MAX
                         : position < INT32_MIN ? INT32_MIN
                                                : position;
    return s.at(static_cast<int32_t>(pinned)).color;
}

/* Renders one segment alone on a kPixels strip into `buffer`. */
uint32_t render_alone(const Segment& s, uint8_t (&buffer)[kBytes], int64_t now_ms) {
    Strip strip(buffer);
    REQUIRE(strip.add(s));
    return strip.render(now_ms);
}

/* What Strip::finished() says of one segment alone on a kPixels strip. */
bool finished_alone(const Segment& s, const Sequencer& seq, int64_t now_ms) {
    uint8_t buffer[kBytes];
    Strip strip(buffer);
    REQUIRE(strip.add(s));
    return strip.finished(seq, now_ms);
}

/* Whether a T can be made without giving it anything. */
template <typename T>
concept made_from_nothing = requires { T(); };

}  // namespace

/* paint() and finished() follow a segment's sequencer without asking whether
 * it has one. */
static_assert(!made_from_nothing<Segment>, "every segment must be given a sequencer");
static_assert(made_from_nothing<Sequencer>, "the concept can be satisfied");

/* ------------------------------------------------------------------------ */
/* hash                                                                      */
/* ------------------------------------------------------------------------ */

/* Reference values from an independent implementation of lowbias32, so a
 * mistyped constant cannot pass by agreeing with itself. */
static_assert(hash(0) == 0);
static_assert(hash(1) == 0x688990C0u);
static_assert(hash(2) == 0xD1132181u);
static_assert(hash(0xFFFFFFFFu) == 0x6768824Au);
static_assert(hash(0xDEADBEEFu) == 0xE628C683u);

/* ------------------------------------------------------------------------ */
/* The setters, and the stagger                                              */
/* ------------------------------------------------------------------------ */

TEST_CASE("spread puts every pixel where an even division would, on a ring of up to 511") {
    /* Pixel i belongs i * total / count behind the first. Rounding the delay
     * to 1/256 ms moves it by under a millisecond this side of 512 pixels, and
     * the shift down to whole ones takes off under one more. In whole
     * milliseconds from the start, 1000 ms over 30 pixels would be 10 out at
     * the last one, which is the seam on a ring. */
    Sequencer seq;
    for (int32_t total : {1, 7, 1000, 1980, 3000, 65535, 999999, 8388607}) {
        for (uint16_t count = 1; count <= kLongest; ++count) {
            CAPTURE(total);
            CAPTURE(count);
            Segment s(0, count, seq);
            s.spread(total);
            record(s);

            /* Both sides times count, so nothing here rounds. */
            int64_t least = 0;
            int64_t most = 0;
            for (uint16_t i = 0; i < count; ++i) {
                const int64_t error =
                    -int64_t{calls[i].playhead_ms} * count - int64_t{i} * total;
                least = error < least ? error : least;
                most = error > most ? error : most;
            }
            CHECK(least > -2 * int64_t{count});
            CHECK(most < int64_t{count});
        }
    }
}

TEST_CASE("the setters replace each other's delay, and spread(d * count) is a delay of d") {
    Sequencer seq;
    for (int32_t ms : {0, 1, 30, -30, 777, -1000}) {
        CAPTURE(ms);
        Segment s(0, kPixels, seq);
        s.set_pixel_delay(5);
        s.spread(ms * kPixels);
        record(s);
        int32_t looks_at[kPixels];
        for (uint16_t i = 0; i < kPixels; ++i)
            looks_at[i] = calls[i].playhead_ms;

        s.set_pixel_delay(ms);
        record(s);
        for (uint16_t i = 0; i < kPixels; ++i) {
            CAPTURE(i);
            CHECK(calls[i].playhead_ms == looks_at[i]);
            CHECK(calls[i].playhead_ms == (ms < 0 ? (kPixels - 1 - i) * ms : -i * ms));
        }
    }
}

TEST_CASE("the setters clamp a delay that would leave int32_t, whatever the count") {
    /* Under a negative delay pixel 0 lags by the whole stagger, so a strip of
     * one pixel shows it for a segment of any length. */
    Sequencer seq;
    uint8_t pixel[Strip::bytes_per_pixel];
    const auto furthest_lag = [&](Segment s) {
        Strip strip(pixel);
        s.set_color_fn(recorded);
        REQUIRE(strip.add(s));
        strip.render(0);
        return -int64_t{calls[0].playhead_ms};
    };

    for (uint32_t count = 2; count <= UINT16_MAX; ++count) {
        CAPTURE(count);
        const int64_t span = count - 1;
        Segment s(0, static_cast<uint16_t>(count), seq);

        const auto delay = static_cast<int32_t>(largest_lag_ms / span);
        s.set_pixel_delay(-delay + 1);
        CHECK(furthest_lag(s) == span * (delay - 1));
        for (int32_t ms : {-delay, -delay - 1, INT32_MIN}) {
            CAPTURE(ms);
            s.set_pixel_delay(ms);
            CHECK(furthest_lag(s) == span * delay);
        }

        /* A spread's last pixel stops one share short of the total. */
        const int64_t share_q8 = (largest_lag_ms * 256 + count / 2) / count;
        for (int64_t total : {-largest_lag_ms, -largest_lag_ms - 1, int64_t{INT32_MIN}}) {
            CAPTURE(total);
            s.spread(static_cast<int32_t>(total));
            CHECK(furthest_lag(s) == (span * share_q8) >> 8);
        }
    }
}

TEST_CASE("a segment of one pixel shows the playhead under any delay, and one of none is no trouble") {
    Sequencer seq;
    for (int32_t ms : {30, -30, INT32_MAX, INT32_MIN}) {
        CAPTURE(ms);
        Segment none(0, 0, seq);
        none.set_pixel_delay(ms);
        none.spread(ms);   /* which has no pixel to divide by */
        for (Call& c : calls)
            c = {};
        record(none);
        CHECK_FALSE(calls[0].seen);

        Segment one(0, 1, seq);
        one.set_pixel_delay(ms);
        record(one);
        CHECK(calls[0].playhead_ms == 0);
        one.spread(ms);
        record(one);
        CHECK(calls[0].playhead_ms == 0);
    }
}

TEST_CASE("a negative delay is the mirror image of the positive one, in every frame") {
    /* Over seven pixels, 4 ms and 100 leave a fraction for the pixel loop to
     * drop, which it has to do alike on both sides. The segment has pixels
     * either side of it, so an index counted along the strip would show. */
    constexpr uint16_t first = 2;
    constexpr uint16_t count = 7;
    for (const Timeline& timeline : {kWipe, kThreeColors, kEndless777}) {
        for (int32_t total : {4, 100, 210}) {
            CAPTURE(timeline.name);
            CAPTURE(total);
            Sequencer seq;
            seq.load(timeline.sequence);
            seq.play(0);

            Segment forward(first, count, seq);
            Segment backward(first, count, seq);
            forward.spread(total);
            backward.spread(-total);
            uint8_t a[kBytes];
            uint8_t b[kBytes];
            Strip strip_a(a);
            Strip strip_b(b);
            REQUIRE(strip_a.add(forward));
            REQUIRE(strip_b.add(backward));

            /* Long enough for the longest to land: 1000 ms, and six times 30. */
            for (int64_t t = 0; t <= 1180; ++t) {
                CAPTURE(t);
                REQUIRE(strip_a.render(t) == strip_b.render(t));
                REQUIRE(strip_a.finished(seq, t) == strip_b.finished(seq, t));
                for (uint16_t i = 0; i < count; ++i) {
                    CAPTURE(i);
                    REQUIRE(same_bytes(a + (first + i) * Strip::bytes_per_pixel,
                                       b + (first + count - 1 - i) * Strip::bytes_per_pixel,
                                       Strip::bytes_per_pixel));
                }
            }
            CHECK(strip_b.finished(seq, 1180) == (timeline.loop_ms == 0));
        }
    }
}

TEST_CASE("the largest stagger at either end of the sequencer's range is exact") {
    /* The comparison is with int64_t arithmetic, independent of the int32_t
     * arithmetic it checks. Signed overflow wraps silently wherever UBSan is
     * not watching, and a stagger that overflowed would still paint
     * something, just not this. */
    for (const Timeline& timeline : {kEndless777, kThreeColors}) {
        for (int32_t sought : {INT32_MAX, INT32_MAX - 3, INT32_MIN, INT32_MIN + 3}) {
            for (int32_t delay : {INT32_MAX, INT32_MIN}) {   /* clamped to the largest */
                CAPTURE(timeline.name);
                CAPTURE(sought);
                CAPTURE(delay);
                Sequencer seq;
                seq.load(timeline.sequence);
                seq.seek(sought);
                Segment seg(0, kPixels, seq);
                seg.set_pixel_delay(delay);

                uint8_t buffer[kBytes];
                CHECK(render_alone(seg, buffer, 777) == hold_forever);
                for (uint16_t i = 0; i < kPixels; ++i) {
                    CAPTURE(i);
                    const int64_t lag = (delay < 0 ? kPixels - 1 - i : i) *
                                        (largest_lag_ms / (kPixels - 1));
                    CHECK(shows(buffer, i, shown_at(timeline, int64_t{sought} - lag)));
                }
            }
        }
    }
}

/* ------------------------------------------------------------------------ */
/* The ColorFn                                                               */
/* ------------------------------------------------------------------------ */

TEST_CASE("a ColorFn is asked about each pixel's own playhead, index and count") {
    /* Placed away from pixel 0, so an index counted along the strip rather
     * than the segment shows, and staggered, so the unstaggered playhead
     * shows. */
    constexpr uint16_t first = 3;
    constexpr uint16_t count = 5;
    Sequencer seq;
    seq.load(endless_777);
    seq.play(0);
    const int32_t playhead = seq.playhead(1000);

    for (int32_t delay : {30, -30}) {
        CAPTURE(delay);
        Segment s(first, count, seq);
        s.set_pixel_delay(delay);
        s.set_color_fn(recorded);

        for (Call& c : calls)
            c = {};
        uint8_t buffer[kBytes];
        CHECK(render_alone(s, buffer, 1000) == 0);

        for (uint16_t i = 0; i < kPixels; ++i) {
            CAPTURE(i);
            if (i < count) {
                REQUIRE(calls[i].seen);
                CHECK(calls[i].playhead_ms == playhead - 30 * (delay < 0 ? count - 1 - i : i));
                CHECK(calls[i].count == count);
            } else {
                CHECK_FALSE(calls[i].seen);
            }
            const bool inside = i >= first && i < first + count;
            CHECK(shows(buffer, i, inside ? colors::green : colors::black));
        }
    }
}

TEST_CASE("removing a ColorFn brings the sequence back, under the same stagger") {
    Sequencer seq;
    seq.load(endless_777);
    seq.play(0);

    Segment plain(0, kPixels, seq);
    plain.set_pixel_delay(40);
    Segment restored = plain;
    restored.set_color_fn(always_still);

    uint8_t a[kBytes];
    uint8_t b[kBytes];
    render_alone(plain, a, 300);
    render_alone(restored, b, 300);
    CHECK_FALSE(same_bytes(a, b, kBytes));

    restored.set_color_fn(nullptr);
    render_alone(restored, b, 300);
    CHECK(same_bytes(a, b, kBytes));
}

TEST_CASE("with nothing loaded, a ColorFn gets the time since play, until it wraps at 2^29 ms") {
    Sequencer seq;
    seq.play(5000);
    Segment s(0, kPixels, seq);
    s.set_color_fn(recorded);
    uint8_t buffer[kBytes];

    constexpr int64_t wrap = int64_t{1} << 29;
    for (int64_t since : {int64_t{0}, int64_t{1}, int64_t{400}, 5 * ms_per_day,
                          wrap - 1, wrap, wrap + 400, 3 * wrap + 7}) {
        CAPTURE(since);
        for (Call& c : calls)
            c = {};
        CHECK(render_alone(s, buffer, 5000 + since) == 0);
        REQUIRE(calls[0].seen);
        CHECK(calls[0].playhead_ms == since % wrap);
        CHECK_FALSE(finished_alone(s, seq, 5000 + since));
    }

    /* Without the ColorFn, the empty sequence shows, and it never changes. */
    s.set_color_fn(nullptr);
    CHECK(render_alone(s, buffer, 5000 + 1234) == hold_forever);
    CHECK_FALSE(finished_alone(s, seq, 5000 + 1234));
    for (uint16_t i = 0; i < kPixels; ++i)
        CHECK(shows(buffer, i, colors::black));
}

/* ------------------------------------------------------------------------ */
/* Holding still                                                             */
/* ------------------------------------------------------------------------ */

TEST_CASE("a segment whose sequencer is not playing holds forever") {
    Sequencer seq;
    seq.load(breathe);

    SUBCASE("through the default lookup") {
        Segment s(0, kPixels, seq);
        uint8_t buffer[kBytes];
        CHECK(render_alone(s, buffer, 500) == hold_forever);   /* never played */
        seq.play(0);
        CHECK(render_alone(s, buffer, 500) == 0);
        seq.pause(500);
        CHECK(render_alone(s, buffer, 900) == hold_forever);   /* paused */
        seq.seek(250);
        CHECK(render_alone(s, buffer, 900) == hold_forever);   /* sought */
    }

    SUBCASE("through a ColorFn that never holds") {
        Segment s(0, kPixels, seq);
        s.set_color_fn(never_still);
        uint8_t buffer[kBytes];
        CHECK(render_alone(s, buffer, 500) == hold_forever);
        seq.play(0);
        CHECK(render_alone(s, buffer, 500) == 0);
        seq.pause(500);
        CHECK(render_alone(s, buffer, 900) == hold_forever);
    }
}

/* ------------------------------------------------------------------------ */
/* finished()                                                                */
/* ------------------------------------------------------------------------ */

TEST_CASE("finished() comes when the last pixel lands, whichever pixel that is") {
    /* The wipe lands 200 ms after a pixel's playhead reaches 0. */
    Sequencer seq;
    seq.load(wipe);
    seq.play(0);
    Segment s(0, kPixels, seq);

    SUBCASE("a positive delay: the far end lands last") {
        s.set_pixel_delay(30);
        CHECK_FALSE(finished_alone(s, seq, 200 + 9 * 30 - 1));
        CHECK(finished_alone(s, seq, 200 + 9 * 30));
    }
    SUBCASE("a negative delay: pixel 0 lands last") {
        s.set_pixel_delay(-30);
        CHECK_FALSE(finished_alone(s, seq, 200 + 9 * 30 - 1));
        CHECK(finished_alone(s, seq, 200 + 9 * 30));
    }
}

TEST_CASE("the largest stagger still finishes, after 60 days") {
    Sequencer seq;
    seq.load(wipe);
    seq.play(777777);
    for (int32_t delay : {INT32_MAX, INT32_MIN}) {
        CAPTURE(delay);
        Segment s(0, kPixels, seq);
        s.set_pixel_delay(delay);
        CHECK_FALSE(finished_alone(s, seq, 777777 + 100));
        CHECK(finished_alone(s, seq, 777777 + 60 * ms_per_day));
    }
}

TEST_CASE("finished() asks a ColorFn's holds, on a playing finite sequence only") {
    Sequencer seq;
    Segment s(0, kPixels, seq);

    SUBCASE("a ColorFn that never holds is never finished") {
        seq.load(wipe);
        seq.play(0);
        s.set_color_fn(never_still);
        CHECK_FALSE(finished_alone(s, seq, 10 * ms_per_day));
    }
    SUBCASE("one that always holds is finished on a finite sequence at once") {
        seq.load(wipe);
        seq.play(0);
        s.set_color_fn(always_still);
        CHECK(finished_alone(s, seq, 0));
    }
    SUBCASE("and never on an endless one") {
        seq.load(endless_777);
        seq.play(0);
        s.set_color_fn(always_still);
        CHECK_FALSE(finished_alone(s, seq, 0));
        CHECK_FALSE(finished_alone(s, seq, 10 * ms_per_day));
    }
}

TEST_CASE("a sequencer that is not playing is never finished") {
    /* Sought past the end, every pixel sits on the landing color and holds
     * forever -- and is holding still on purpose, so it must not be removed. */
    Sequencer seq;
    seq.load(wipe);
    seq.seek(100000);
    CHECK_FALSE(finished_alone(Segment(0, kPixels, seq), seq, 0));

    seq.play(0);
    CHECK(finished_alone(Segment(0, kPixels, seq), seq, 0));
    seq.pause(0);
    CHECK_FALSE(finished_alone(Segment(0, kPixels, seq), seq, 0));
}

TEST_CASE("an endless sequence is never finished") {
    Sequencer seq;
    seq.load(endless_777);
    seq.play(0);
    CHECK_FALSE(finished_alone(Segment(0, kPixels, seq), seq, 60 * ms_per_day));
}
