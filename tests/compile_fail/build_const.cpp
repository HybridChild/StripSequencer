/* Probe for cmake/stripseq_compile_fail.cmake: one translation unit, compiled
 * once per case with STRIPSEQ_PROBE set to that case's number. Every case but
 * the first must be refused: a sequence that breaks one of build_const()'s
 * rules, a capacity out of range, or a Sequence made from a temporary.
 *
 * Not part of any target. It is compiled only by try_compile, which reports
 * whether it compiled and what the compiler said.
 */

#include <stripseq/sequence.h>

using namespace stripseq;

#if STRIPSEQ_PROBE == 0   /* the control: the probe itself compiles */
constexpr auto probe = SequenceBuilder<1>{}.hold(colors::red, 500).build_const();
#elif STRIPSEQ_PROBE == 1
constexpr auto probe = SequenceBuilder<1>{}.build_const();
#elif STRIPSEQ_PROBE == 2   /* one step more than there is room for */
constexpr auto probe =
    SequenceBuilder<2>{}.hold(colors::red, 10).hold(colors::red, 10).hold(colors::red, 10).build_const();
#elif STRIPSEQ_PROBE == 3
constexpr auto probe = SequenceBuilder<1>{}.fade_to(colors::red, 0).build_const();
#elif STRIPSEQ_PROBE == 4
constexpr auto probe = SequenceBuilder<1>{}.hold(colors::red, 10).repeat(0).build_const();
#elif STRIPSEQ_PROBE == 5
constexpr auto probe =
    SequenceBuilder<1>{}.hold(colors::red, 10).landing_color(colors::black).build_const();
#elif STRIPSEQ_PROBE == 6
constexpr auto probe =
    SequenceBuilder<1>{}.hold(colors::red, 10).start_color(colors::black).build_const();
#elif STRIPSEQ_PROBE == 7
constexpr auto probe = SequenceBuilder<1>{}.hold(colors::red, (1u << 29) + 1).build_const();
#elif STRIPSEQ_PROBE == 8
constexpr auto probe = SequenceBuilder<1>{}.hold(colors::red, 0).build_const();
#elif STRIPSEQ_PROBE == 9
constexpr auto probe = SequenceBuilder<0>{}.build_const();
#elif STRIPSEQ_PROBE == 10   /* steps are counted in a uint8_t */
constexpr auto probe = SequenceBuilder<256>{}.hold(colors::red, 500).build_const();
#elif STRIPSEQ_PROBE == 11   /* a Sequence outliving the storage it refers to */
constexpr Sequence probe = SequenceBuilder<1>{}.hold(colors::red, 500).build_const();
#endif
