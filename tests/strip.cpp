/* Strip: the segment list, the frame, and the hold folded across both.
 *
 * The cases are grouped by what the strip promises. The list is paint order,
 * and remove() takes out everything its sequencer drives and nothing else. A
 * segment that runs past the buffer is clipped to it. Rendering is a pure
 * function of the segments and the time handed in, so the same frame comes out
 * however the strip got there. Later segments win where they overlap. And
 * finished() speaks for one sequencer's segments, so an overlay can end over an
 * animation that stays.
 */

#include <doctest/doctest.h>

#include <cstdint>
#include <initializer_list>   /* range-for over a braced list; gcc insists */

#include <stripseq/config.h>
#include <stripseq/segment.h>
#include <stripseq/sequence.h>
#include <stripseq/sequencer.h>
#include <stripseq/strip.h>

#include "support.h"

using namespace stripseq;

namespace {

constexpr uint16_t kPixels = 10;
constexpr size_t kBytes = kPixels * Strip::bytes_per_pixel;

/* Steady red, so a pixel painted by it is red at any time. */
constexpr auto red = SequenceBuilder<1>{}.hold(colors::red, 1000).build_const();

/* Red for a second, then blue for a second: a hold that counts down. */
constexpr auto red_then_blue =
    SequenceBuilder<2>{}.hold(colors::red, 1000).hold(colors::blue, 1000).build_const();

/* Always mid-fade, so a hold of 0 on a playing sequencer. */
constexpr auto breathe = SequenceBuilder<2>{}
                                 .fade_to(colors::rgbwhite, 1000)
                                 .fade_to(colors::black, 1000)
                                 .build_const();

/* Finite, and over after 100 ms. */
constexpr auto flash =
    SequenceBuilder<1>{}.hold(colors::green, 100).landing_color(colors::green).repeat(1).build_const();

}  // namespace

/* ------------------------------------------------------------------------ */
/* The list                                                                  */
/* ------------------------------------------------------------------------ */

TEST_CASE("an empty strip renders black and holds forever") {
    uint8_t buffer[kBytes];
    for (uint8_t& b : buffer)
        b = 0xEE;
    Strip strip(buffer);
    CHECK(strip.brightness() == 255);
    CHECK(strip.render(0) == hold_forever);
    for (uint16_t i = 0; i < kPixels; ++i)
        CHECK(shows(buffer, i, colors::black));
}

TEST_CASE("add takes segments up to capacity, and remove makes room again") {
    uint8_t buffer[kBytes];
    Strip strip(buffer);
    CHECK(free_slots(strip) == STRIPSEQ_MAX_SEGMENTS);

    Sequencer seqs[STRIPSEQ_MAX_SEGMENTS + 1];
    for (uint8_t i = 0; i < STRIPSEQ_MAX_SEGMENTS; ++i)
        CHECK(strip.add(Segment(0, kPixels, seqs[i])));
    CHECK_FALSE(strip.add(Segment(0, kPixels, seqs[STRIPSEQ_MAX_SEGMENTS])));

    strip.remove(seqs[STRIPSEQ_MAX_SEGMENTS]);   /* the one refused, so not there */
    CHECK(free_slots(strip) == 0);
    strip.remove(seqs[0]);
    CHECK(free_slots(strip) == 1);
    strip.remove(seqs[0]);                       /* already gone */
    CHECK(free_slots(strip) == 1);
}

#if STRIPSEQ_MAX_SEGMENTS >= 4
TEST_CASE("remove takes every segment its sequencer drives, and keeps the rest in order") {
    constexpr auto green = SequenceBuilder<1>{}.hold(colors::green, 1000).build_const();
    constexpr auto blue = SequenceBuilder<1>{}.hold(colors::blue, 1000).build_const();
    Sequencer shared;
    Sequencer lower;
    Sequencer upper;
    shared.load(red);
    lower.load(green);
    upper.load(blue);

    /* The two that go are first and third, so one that stays moves down one
     * place and the other two. */
    uint8_t buffer[kBytes];
    Strip strip(buffer);
    REQUIRE(strip.add(Segment(0, kPixels, shared)));
    REQUIRE(strip.add(Segment(0, 6, lower)));
    REQUIRE(strip.add(Segment(4, 2, shared)));
    REQUIRE(strip.add(Segment(3, 4, upper)));

    strip.remove(shared);
    CHECK(free_slots(strip) == STRIPSEQ_MAX_SEGMENTS - 2);
    strip.render(0);
    for (uint16_t i = 0; i < kPixels; ++i) {
        CAPTURE(i);
        CHECK(shows(buffer, i, i < 3 ? colors::green : i < 7 ? colors::blue : colors::black));
    }
}
#endif

TEST_CASE("clear empties a full list, keeps the brightness, and frees every slot") {
    uint8_t buffer[kBytes];
    Strip strip(buffer);
    Sequencer seqs[STRIPSEQ_MAX_SEGMENTS];
    for (Sequencer& s : seqs) {
        s.load(red);
        s.seek(0);
    }

    for (uint8_t i = 0; i < STRIPSEQ_MAX_SEGMENTS; ++i)
        REQUIRE(strip.add(Segment(0, kPixels, seqs[i])));
    strip.set_brightness(100);
    strip.clear();

    CHECK(free_slots(strip) == STRIPSEQ_MAX_SEGMENTS);
    CHECK(strip.brightness() == 100);
    CHECK(strip.render(0) == hold_forever);
    for (uint16_t i = 0; i < kPixels; ++i)
        CHECK(shows(buffer, i, colors::black));

    strip.clear();   /* nothing to remove is not an error */
    CHECK(free_slots(strip) == STRIPSEQ_MAX_SEGMENTS);
}

TEST_CASE("a default-constructed segment in the list paints nothing") {
    uint8_t buffer[kBytes];
    Strip strip(buffer);
    REQUIRE(strip.add(Segment()));
    CHECK(strip.render(0) == hold_forever);
    for (uint16_t i = 0; i < kPixels; ++i)
        CHECK(shows(buffer, i, colors::black));
}

/* ------------------------------------------------------------------------ */
/* Clipping                                                                  */
/* ------------------------------------------------------------------------ */

TEST_CASE("a segment that runs past the end paints its visible part only") {
    /* Bytes after the buffer, to catch a write past it. A struct of byte
     * arrays has no padding, so the guard sits directly behind the pixels. */
    struct {
        uint8_t pixels[kBytes];
        uint8_t guard[16];
    } memory;
    for (uint8_t& b : memory.guard)
        b = 0xA5;

    Strip strip(memory.pixels);
    Sequencer seq;
    seq.load(red_then_blue);
    seq.play(0);

    SUBCASE("overhanging: the visible pixels paint, and only they set the hold") {
        /* Pixel i looks 100 i ms ahead. At 50 ms the four visible pixels, at
         * 50..350, next change in 650 ms; the four past the end would change
         * sooner, the last of them at 750 in 250 ms. */
        Segment overhanging(6, 8, seq);
        REQUIRE(overhanging.set_pixel_delay(-100));
        REQUIRE(strip.add(overhanging));

        CHECK(strip.render(50) == 650);
        for (uint16_t i = 0; i < 6; ++i)
            CHECK(shows(memory.pixels, i, colors::black));
        for (uint16_t i = 6; i < kPixels; ++i)
            CHECK(shows(memory.pixels, i, colors::red));
    }
    SUBCASE("wholly off the strip: nothing painted, and no reason to come back") {
        /* Starting at the end leaves no room. Starting past it is the case
         * that needs care: pixel_count - first wraps in uint16_t, and the room
         * it computes would aim the writes into the guard. The last one ends at
         * 65538, which a uint16_t sum wraps to 2, back on the strip. */
        seq.load(breathe);
        seq.play(0);
        for (uint16_t first : {kPixels, uint16_t{kPixels + 1}, uint16_t{65535}}) {
            CAPTURE(first);
            strip.remove(seq);
            REQUIRE(strip.add(Segment(first, 3, seq)));
            CHECK(strip.render(500) == hold_forever);
            for (uint16_t i = 0; i < kPixels; ++i)
                CHECK(shows(memory.pixels, i, colors::black));
        }
    }

    for (uint8_t b : memory.guard)
        CHECK(b == 0xA5);
}

/* ------------------------------------------------------------------------ */
/* The frame                                                                 */
/* ------------------------------------------------------------------------ */

TEST_CASE("later segments overwrite earlier ones where they overlap") {
    constexpr auto green = SequenceBuilder<1>{}.hold(colors::green, 1000).build_const();
    Sequencer under;
    Sequencer over;
    under.load(red);
    over.load(green);
    under.play(0);
    over.play(0);

    uint8_t buffer[kBytes];
    Strip strip(buffer);

    SUBCASE("background first, overlay on top") {
        REQUIRE(strip.add(Segment(0, kPixels, under)));
        REQUIRE(strip.add(Segment(3, 4, over)));
        strip.render(10);
        for (uint16_t i = 0; i < kPixels; ++i) {
            CAPTURE(i);
            CHECK(shows(buffer, i, i >= 3 && i < 7 ? colors::green : colors::red));
        }
    }
    SUBCASE("the same two the other way round: the background covers it") {
        REQUIRE(strip.add(Segment(3, 4, over)));
        REQUIRE(strip.add(Segment(0, kPixels, under)));
        strip.render(10);
        for (uint16_t i = 0; i < kPixels; ++i)
            CHECK(shows(buffer, i, colors::red));
    }
}

TEST_CASE("the hold is the smallest across every pixel") {
    /* At 50 ms, pixel i looks 100 i ms behind: pixel 0 at 50 has 950 ms of red
     * left, and pixels 1 to 4 have wrapped into the blue at 1950, 1850, 1750
     * and 1650. The smallest is pixel 1's, in the middle of the segment. */
    Sequencer seq;
    seq.load(red_then_blue);
    seq.play(0);
    Segment s(0, 5, seq);
    REQUIRE(s.set_pixel_delay(100));

    uint8_t buffer[kBytes];
    Strip strip(buffer);
    REQUIRE(strip.add(s));
    CHECK(strip.render(50) == 50);
}

TEST_CASE("the hold is the smallest across every segment") {
    Sequencer a;
    Sequencer b;
    a.load(red_then_blue);
    b.load(red_then_blue);
    a.play(0);      /* at 300: 700 ms left of red */
    b.play(-400);   /* at 300: 300 ms left */

    uint8_t buffer[kBytes];
    Strip strip(buffer);
    REQUIRE(strip.add(Segment(0, 5, a)));
    CHECK(strip.render(300) == 700);
    REQUIRE(strip.add(Segment(5, 5, b)));
    CHECK(strip.render(300) == 300);
}

TEST_CASE("brightness is applied as each pixel is converted") {
    Sequencer seq;
    seq.load(red);
    seq.play(0);
    uint8_t buffer[kBytes];
    Strip strip(buffer);
    REQUIRE(strip.add(Segment(0, kPixels, seq)));
    strip.set_brightness(128);
    CHECK(strip.brightness() == 128);
    strip.render(0);
    for (uint16_t i = 0; i < kPixels; ++i)
        CHECK(shows(buffer, i, colors::red, 128));
}

TEST_CASE("rendering is stateless: the same segments and time give the same frame") {
    Sequencer under;
    Sequencer over;
    Sequencer spare;
    under.load(breathe);
    over.load(red_then_blue);
    spare.load(red);
    under.play(0);
    over.play(0);
    spare.play(0);

    Segment background(0, kPixels, under);
    REQUIRE(background.set_pixel_delay(25));
    Segment overlay(2, 5, over);
    REQUIRE(overlay.set_pixel_delay(-150));

    /* Built directly. */
    uint8_t a[kBytes];
    Strip direct(a);
    REQUIRE(direct.add(background));
    REQUIRE(direct.add(overlay));
    direct.set_brightness(100);

    /* Built the long way round: rendered at other times, a segment added and
     * removed, the brightness changed twice, a segment replaced. */
    uint8_t b[kBytes];
    Strip roundabout(b);
    roundabout.set_brightness(7);
    roundabout.render(5000);
    REQUIRE(roundabout.add(background));
    roundabout.render(17);
    REQUIRE(roundabout.add(Segment(0, kPixels, spare)));
    roundabout.render(800);
    roundabout.remove(spare);
    REQUIRE(roundabout.add(Segment(0, 1, over)));
    roundabout.remove(over);
    REQUIRE(roundabout.add(overlay));
    roundabout.set_brightness(100);
    roundabout.render(123456);

    /* Out of order, and back to a time already shown. */
    for (int64_t now : {640, 0, 70000, 1999, 640}) {
        CAPTURE(now);
        CHECK(direct.render(now) == roundabout.render(now));
        CHECK(same_bytes(a, b, kBytes));
    }
}

/* ------------------------------------------------------------------------ */
/* Finishing                                                                 */
/* ------------------------------------------------------------------------ */

TEST_CASE("an alert ends over a landed wipe without blanking it") {
    /* Both are finite and both finish. Only the alert is removed, because the
     * strip answers for one sequencer at a time. */
    constexpr auto wipe = SequenceBuilder<1>{}
                              .start_color(colors::black)
                              .fade_to(colors::green, 200)
                              .landing_color(colors::green)
                              .repeat(1)
                              .build_const();
    constexpr auto alert =
        SequenceBuilder<2>{}.hold(colors::red, 100).hold(colors::black, 100).repeat(3).build_const();

    Sequencer wipe_seq;
    Sequencer alert_seq;
    wipe_seq.load(wipe);
    wipe_seq.play(0);

    uint8_t buffer[kBytes];
    Strip strip(buffer);
    Segment staggered(0, kPixels, wipe_seq);
    REQUIRE(staggered.set_pixel_delay(30));
    REQUIRE(strip.add(staggered));

    /* The last pixel lands 9 x 30 ms after the first's 200. */
    CHECK_FALSE(strip.finished(wipe_seq, 469));
    CHECK(strip.finished(wipe_seq, 470));

    alert_seq.load(alert);
    alert_seq.play(1000);
    REQUIRE(strip.add(Segment(0, kPixels, alert_seq)));
    strip.render(1000);
    for (uint16_t i = 0; i < kPixels; ++i)
        CHECK(shows(buffer, i, colors::red));

    CHECK_FALSE(strip.finished(alert_seq, 1599));
    REQUIRE(strip.finished(alert_seq, 1600));
    strip.remove(alert_seq);

    CHECK(strip.render(1600) == hold_forever);
    for (uint16_t i = 0; i < kPixels; ++i)
        CHECK(shows(buffer, i, colors::green));
}

TEST_CASE("finished waits for every segment its sequencer drives") {
    /* One segment lands at 100 and the other a stagger of 4 x 50 later, so
     * the answer cannot come from whichever is asked first. */
    Sequencer seq;
    seq.load(flash);
    seq.play(0);
    const Segment together(0, 5, seq);
    Segment staggered(5, 5, seq);
    REQUIRE(staggered.set_pixel_delay(50));

    uint8_t buffer[kBytes];
    Strip strip(buffer);
    SUBCASE("the later one added last") {
        REQUIRE(strip.add(together));
        REQUIRE(strip.add(staggered));
    }
    SUBCASE("the later one added first") {
        REQUIRE(strip.add(staggered));
        REQUIRE(strip.add(together));
    }
    CHECK_FALSE(strip.finished(seq, 100));
    CHECK_FALSE(strip.finished(seq, 299));
    CHECK(strip.finished(seq, 300));
}

TEST_CASE("a sequencer that drives nothing on the strip has not finished there") {
    /* Its sequence is over, so the answer is about the strip. */
    Sequencer seq;
    seq.load(flash);
    seq.play(0);
    Sequencer other;
    other.load(breathe);
    other.play(0);

    uint8_t buffer[kBytes];
    Strip strip(buffer);
    CHECK_FALSE(strip.finished(seq, 1000));
    REQUIRE(strip.add(Segment(0, kPixels, other)));
    CHECK_FALSE(strip.finished(seq, 1000));

    REQUIRE(strip.add(Segment(0, kPixels, seq)));
    CHECK(strip.finished(seq, 1000));
    strip.remove(seq);
    CHECK_FALSE(strip.finished(seq, 1000));
}

TEST_CASE("a clipped segment finishes by the time its last visible pixel stops the loop") {
    /* A frame loop that sleeps exactly as long as render() says, and stops on
     * hold_forever. Pixels 4 to 9 of the segment are past the end, and would
     * land later than anything render() can see: were they waited for, the
     * loop would stop with the segment still there. */
    Sequencer seq;
    seq.load(flash);
    seq.play(0);
    Segment overhanging(6, 10, seq);
    REQUIRE(overhanging.set_pixel_delay(50));

    uint8_t buffer[kBytes];
    Strip strip(buffer);
    REQUIRE(strip.add(overhanging));

    int64_t now = 0;
    while (!strip.finished(seq, now)) {
        const uint32_t hold = strip.render(now);
        CAPTURE(now);
        REQUIRE(hold != hold_forever);
        now += hold != 0 ? hold : 1;
    }
    CHECK(now == 100 + 3 * 50);
}
