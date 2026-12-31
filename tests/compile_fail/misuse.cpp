/* Probe for stripseq_check_misuse() in cmake/stripseq_compile_fail.cmake: one
 * translation unit, compiled once per case with STRIPSEQ_PROBE set to that
 * case's number. Every case but the first is a mistake that would otherwise
 * compile and do something else, and the types must refuse it.
 *
 * Not part of any target. It is compiled only by try_compile, which reports
 * whether it compiled and what the compiler said.
 */

#include <stripseq/strip.h>

using namespace stripseq;

static uint8_t   buffer[3 * Strip::bytes_per_pixel];
static Strip     strip(buffer);
static Sequencer seq;

void by_reference(Strip&, Sequencer&);
void sequencer_by_value(Sequencer);
void strip_by_value(Strip);

void probe() {
    by_reference(strip, seq);   /* in every case: the control for the copies */
#if STRIPSEQ_PROBE == 1         /* a Sequence outliving the storage it refers to */
    static constexpr Sequence s = SequenceBuilder<1>{}.hold(colors::red, 500).build_const();
    seq.load(s);
#elif STRIPSEQ_PROBE == 2       /* play() on the copy would be lost */
    sequencer_by_value(seq);
#elif STRIPSEQ_PROBE == 3
    Sequencer other;
    other = seq;
#elif STRIPSEQ_PROBE == 4       /* and so would add() */
    strip_by_value(strip);
#elif STRIPSEQ_PROBE == 5
    Strip other(buffer);
    other = strip;
#elif STRIPSEQ_PROBE == 6       /* reads as full red and shows black */
#if STRIPSEQ_WHITE_CHANNEL
    const Color red{255, 0, 0, 0};
#else
    const Color red{255, 0, 0};
#endif
    static_cast<void>(red);
#endif
}
