/* The arithmetic in stripseq/arithmetic.h, each function against the plain
 * expression it stands in for. On the host the plain one costs nothing, so it
 * is an independent answer to compare with.
 */

#include <doctest/doctest.h>

#include <cstdint>
#include <initializer_list>

#include <stripseq/arithmetic.h>

using namespace stripseq;

/* Every multiple of 65535 up to 65535^2 is a point where the quotient steps,
 * and the helper is non-decreasing, so landing on each step exactly -- k at
 * k * 65535, and still k - 1 one below it -- leaves nowhere in between for it
 * to be wrong. */
TEST_CASE("div65535 is exact on both sides of every multiple of 65535") {
    CHECK(detail::div65535(0) == 0);
    for (uint32_t k = 1; k <= 65535; ++k) {
        CAPTURE(k);
        CHECK(detail::div65535(k * 65535 - 1) == k - 1);
        CHECK(detail::div65535(k * 65535) == k);
    }
}

TEST_CASE("wrap is the mathematical modulo, for either width and up to a divisor of 2^31") {
    /* 2^31 is where doubling the remainder comes closest to leaving a uint32_t,
     * and 2^31 - 1 is odd, so no power of two divides it. */
    for (uint32_t d : {1u, 2u, 777u, 1000u, 1u << 29, (1u << 31) - 1, 1u << 31}) {
        const int64_t wide = d;
        /* Around each of these the remainder starts again, runs out of a type,
         * or changes sign. */
        for (int64_t about : {int64_t{0}, wide, -wide, 3 * wide, -3 * wide, int64_t{INT32_MIN} + 2,
                              int64_t{INT32_MAX} - 2, int64_t{UINT32_MAX}, wide << 31,
                              -(wide << 31), INT64_MIN + 2, INT64_MAX - 2}) {
            for (int64_t n = about - 2; n <= about + 1; ++n) {
                CAPTURE(d);
                CAPTURE(n);
                const auto expected = static_cast<uint32_t>(((n % wide) + wide) % wide);
                CHECK(detail::wrap(n, d) == expected);
                if (n >= INT32_MIN && n <= INT32_MAX)
                    CHECK(detail::wrap(static_cast<int32_t>(n), d) == expected);
            }
        }
    }
}
