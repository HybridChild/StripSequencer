/* What the build variants are for: the sizes and the capacity that change with
 * the configuration, checked against what the build asked for.
 *
 * The static_asserts at the top are the load-bearing part. The first set exists
 * for one specific failure: a variant whose definitions reach nobody, because
 * cmake/stripseq_variant.cmake no longer passes them on. The library and the
 * tests are then both built at the defaults. They agree, so they link, and the
 * whole suite passes under the name of a configuration that was never built.
 *
 * So the variant helper hands the *test* target a second, independent copy of
 * each definition, named STRIPSEQ_EXPECT_*, and the two are compared here. A
 * definition that reaches the library alone fails here as well, with a message
 * that says where to look, where the linker could only name what is missing.
 */

#include <doctest/doctest.h>

#include <cstdint>

#include <stripseq/stripseq.h>

using namespace stripseq;

#define STRIPSEQ_PROPAGATION_MSG \
    "The variant's definitions did not reach the tests. Check that " \
    "target_compile_definitions in cmake/stripseq_variant.cmake is PUBLIC."

#ifdef STRIPSEQ_EXPECT_WHITE_CHANNEL
static_assert(STRIPSEQ_WHITE_CHANNEL == STRIPSEQ_EXPECT_WHITE_CHANNEL, STRIPSEQ_PROPAGATION_MSG);
#endif
#ifdef STRIPSEQ_EXPECT_MAX_SEGMENTS
static_assert(STRIPSEQ_MAX_SEGMENTS == STRIPSEQ_EXPECT_MAX_SEGMENTS, STRIPSEQ_PROPAGATION_MSG);
#endif

/* And where a variant passes nothing for a knob, the value is config.h's own,
 * which nothing else checks: every test reads the macros it was compiled with,
 * so a default mistyped in config.h builds a different library that agrees
 * with itself, and the whole suite passes. These are the documented defaults,
 * written a second time. Changing one is a decision about every consumer's
 * build, and has to be made in both places. */
#define STRIPSEQ_DEFAULT_MSG \
    "config.h's default changed. If that is intended, change it here too."

#ifndef STRIPSEQ_EXPECT_WHITE_CHANNEL
static_assert(STRIPSEQ_WHITE_CHANNEL == 0, STRIPSEQ_DEFAULT_MSG);
#endif
#ifndef STRIPSEQ_EXPECT_MAX_SEGMENTS
static_assert(STRIPSEQ_MAX_SEGMENTS == 4, STRIPSEQ_DEFAULT_MSG);
#endif

/* File scope, constinit: the ground rule is that nothing in this library runs
 * before main(), and a Strip declared the way the cookbook declares one is the
 * case that would break it first. If Strip's constructor ever stops being a
 * constant expression, this line stops compiling. */
[[maybe_unused]] static uint8_t buffer[11 * Strip::bytes_per_pixel];
[[maybe_unused]] constinit static Strip strip(buffer);

/* The sizes of a Color and a step are asserted beside their declarations; the
 * bytes a pixel takes in the buffer is the size the headers leave unchecked. */
TEST_CASE("a pixel takes four bytes with the white channel and three without") {
    CHECK(Strip::bytes_per_pixel == (STRIPSEQ_WHITE_CHANNEL ? 4u : 3u));
}
