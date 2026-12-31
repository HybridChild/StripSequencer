# StripSequencer -- a standalone, OS-agnostic C++20 library for animating
# WS2812-style LED strips. See docs/DESIGN.md for the mechanism.
#
# 3.21 is the version that introduced PROJECT_IS_TOP_LEVEL, which everything
# below uses to keep our own build settings out of a consumer's build.
cmake_minimum_required(VERSION 3.21)

project(StripSequencer VERSION 0.1.0 LANGUAGES CXX)

include(${CMAKE_CURRENT_LIST_DIR}/cmake/sources.cmake)

# These seed each target's properties at the moment the target is created, so
# they must come before the first add_library -- set any later, they silently
# miss every target defined above them.
if(PROJECT_IS_TOP_LEVEL)
    set(CMAKE_CXX_EXTENSIONS OFF)              # -std=c++20, not -std=gnu++20
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)      # for clangd
endif()

# ---------------------------------------------------------------------------
# The canonical library
#
# Built with no definitions at all, so a consumer gets config.h's declared
# defaults and can override them from its own build. The three variants below
# are test scaffolding and are deliberately not what gets exported: aliasing one
# of them would quietly push that variant's PUBLIC definitions onto every
# consumer, pinning their configuration from inside the library.
# ---------------------------------------------------------------------------

add_library(stripseq STATIC ${STRIPSEQ_SOURCES})
add_library(StripSequencer::stripseq ALIAS stripseq)

target_include_directories(stripseq PUBLIC ${STRIPSEQ_INCLUDE_DIR})

# A requirement, not a flag: CMake reconciles it with whatever the consumer
# already asked for. This is the only thing the library says about the
# toolchain -- Zephyr owns the compiler, the standard library, the optimisation
# level and the warning set for anything built inside it.
#
# C++20 rather than 17 for two things. consteval is what makes an invalid
# sequence known at compile time a compile error, through build_const(); and
# constinit is what lets a Strip sit at file scope with no constructor running
# before main. Under 17 the first falls back to a runtime check and the second
# to a dynamic initialiser.
target_compile_features(stripseq PUBLIC cxx_std_20)

# ---------------------------------------------------------------------------
# Everything below shapes *our* build only
# ---------------------------------------------------------------------------

if(PROJECT_IS_TOP_LEVEL)
    # -Wconversion because the arithmetic is deliberately narrow -- uint8_t
    # channels, uint16_t pixel indices, int32_t delays -- and a narrowing the
    # author did not mean is exactly the bug the golden hashes catch only if a
    # test happens to reach it. Every intended narrowing is a visible cast.
    #
    # -Wsign-conversion spelled out because gcc's -Wconversion leaves signedness
    # out in C++ while clang's includes it; without it the two compilers in the
    # matrix would enforce different rules.
    #
    # -Wundef because the configuration is read with #if: a misspelled
    # `#if STRIPSEQ_WHITE_CHANEL` is 0, and quietly compiles the other variant.
    set(STRIPSEQ_WARNINGS -Wall -Wextra -Wpedantic -Wshadow
        -Wconversion -Wsign-conversion -Wundef)

    target_compile_options(stripseq PRIVATE ${STRIPSEQ_WARNINGS})
endif()

option(STRIPSEQ_BUILD_TESTS "Build the host test suite" ${PROJECT_IS_TOP_LEVEL})

if(STRIPSEQ_BUILD_TESTS)
    # doctest: installed copy first, fetched only if there is not one. The
    # installed path needs no network and no build; the fetched path pins an
    # exact tag. CI has no doctest installed, so both stay exercised.
    #
    # doctestConfig.cmake appends its own directory to CMAKE_MODULE_PATH, which
    # is why a single include(doctest) serves both paths.
    find_package(doctest 2.5 QUIET)
    if(NOT doctest_FOUND)
        include(FetchContent)
        FetchContent_Declare(doctest
            GIT_REPOSITORY https://github.com/doctest/doctest.git
            GIT_TAG        v2.5.3
            GIT_SHALLOW    TRUE)
        FetchContent_MakeAvailable(doctest)
        list(APPEND CMAKE_MODULE_PATH ${doctest_SOURCE_DIR}/scripts/cmake)
    endif()
    include(doctest)   # doctest_discover_tests

    enable_testing()

    # Not in cmake/sources.cmake: that file is shared with the Zephyr build,
    # which must never see the tests.
    set(STRIPSEQ_TEST_SOURCES
        ${CMAKE_CURRENT_LIST_DIR}/tests/doctest_main.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/layout.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/arithmetic.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/color.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/convert.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/sequence.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/fuzz.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/sequencer.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/segment.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/strip.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/zephyr_adapter.cpp
        ${CMAKE_CURRENT_LIST_DIR}/tests/docs.cpp)

    # On this one file, so that nothing else here can include a Zephyr header,
    # real or fake.
    set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/tests/zephyr_adapter.cpp
        PROPERTIES INCLUDE_DIRECTORIES
        "${CMAKE_CURRENT_LIST_DIR}/zephyr/include;${CMAKE_CURRENT_LIST_DIR}/tests/fake_zephyr")

    include(${CMAKE_CURRENT_LIST_DIR}/cmake/stripseq_variant.cmake)
    include(${CMAKE_CURRENT_LIST_DIR}/cmake/stripseq_compile_fail.cmake)
    include(${CMAKE_CURRENT_LIST_DIR}/cmake/stripseq_docs.cmake)
    include(${CMAKE_CURRENT_LIST_DIR}/cmake/stripseq_spdx_check.cmake)

    # The tests that must fail to build, run here at configure time; see the
    # file for why they cannot be test cases.
    stripseq_check_build_const()
    stripseq_check_config_range()
    stripseq_check_misuse()
    stripseq_check_settings()
    stripseq_check_zephyr_adapter()

    # The C++ of the two documents, for tests/docs.cpp to include.
    stripseq_compile_docs(tests/docs.cpp README.md docs/FEATURES.md)

    # That every library and sample source carries its copyright and licence
    # header; see the file for why those and no others.
    stripseq_add_spdx_check()

    # Three, not two. The one behavioural macro has two settings, and `default`
    # is one of them -- called with no definitions at all, so that config.h's
    # #ifndef values are exercised *as* the defaults. Each of the others passes
    # only its deviations, for the same reason. The third is `tight`: the
    # segment capacity is a plain constant and does not need a variant for every
    # combination, but one cheap variant catches anything that quietly assumes
    # 4, such as a test with a hardcoded segment count. Its value is the most a
    # recipe in FEATURES.md needs, an alert over a background, so the recipes run
    # there exactly at capacity rather than not at all.
    stripseq_add_variant(default)
    stripseq_add_variant(rgbw   STRIPSEQ_WHITE_CHANNEL=1)
    stripseq_add_variant(tight  STRIPSEQ_MAX_SEGMENTS=2)
endif()
