# What must not build: an invalid sequence given to build_const(), a capacity
# out of range, mistakes the types refuse, such as copying a strip, an
# application whose settings are not the library's, and a strip that the Zephyr
# adapter cannot drive as described. A test case cannot reach any of them,
# because a file that fails to build cannot also be the file that runs the
# check.
#
# So the checks run at configure time instead. try_compile builds a probe from
# tests/compile_fail/ once per mistake and reports whether it built; one that
# builds when it should not stops the configure.
#
#   stripseq_check_build_const()      # once each, from the tests block
#   stripseq_check_config_range()
#   stripseq_check_misuse()
#   stripseq_check_settings()
#   stripseq_check_zephyr_adapter()

# Captured here: inside a function, CMAKE_CURRENT_LIST_DIR is the caller's.
set(_stripseq_compile_fail_dir ${CMAKE_CURRENT_LIST_DIR}/../tests/compile_fail)

# stripseq_probe(<probe> <expect> [LINK] [INCLUDES <dir>...] <definition>...)
#
# Compiles tests/compile_fail/<probe> with the definitions, and with LINK links
# it into a program with the library's sources. INCLUDES adds to the library's
# own include directory, and comes last. Given an empty <expect> it must
# build. Otherwise it must fail, and the compiler's output
# must match <expect>, because failing is not enough on its own: a probe broken
# for some unrelated reason -- a missing include, a typo -- fails too, and would
# pass silently. For the same reason every probe has a case that must build,
# which catches one that cannot build at all.
function(stripseq_probe probe expect)
    cmake_parse_arguments(PARSE_ARGV 2 _probe "LINK" "" "INCLUDES")

    # Without LINK a probe has no main(), and stops at the compiler. The target
    # type is local to this function, so it reaches no other try_compile in the
    # build.
    set(_sources ${_stripseq_compile_fail_dir}/${probe})
    if(_probe_LINK)
        set(CMAKE_TRY_COMPILE_TARGET_TYPE EXECUTABLE)
        list(APPEND _sources ${STRIPSEQ_SOURCES})
        set(_build link)
        set(_built linked)
    else()
        set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
        set(_build compile)
        set(_built compiled)
    endif()

    set(_definitions ${_probe_UNPARSED_ARGUMENTS})
    list(JOIN _definitions " " _case)
    list(TRANSFORM _definitions PREPEND -D)
    string(MAKE_C_IDENTIFIER "${probe}_${_case}" _dir)

    # A bare try_compile, never check_cxx_source_compiles: the check_*()
    # modules skip any check whose result is already in the cache, so this one
    # would run once per build tree and report that first answer forever,
    # whatever the headers became. try_compile itself always compiles; it only
    # records the result, as an INTERNAL cache entry that each case overwrites.
    try_compile(_ok
        ${CMAKE_CURRENT_BINARY_DIR}/compile_fail/${_dir}
        SOURCES ${_sources}
        CMAKE_FLAGS "-DINCLUDE_DIRECTORIES=${STRIPSEQ_INCLUDE_DIR};${_probe_INCLUDES}"
        COMPILE_DEFINITIONS ${_definitions}
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
        OUTPUT_VARIABLE _output)

    if(expect STREQUAL "")
        if(NOT _ok)
            message(FATAL_ERROR
                "${probe} must ${_build} with ${_case}, and does not:\n${_output}")
        endif()
    elseif(_ok)
        message(FATAL_ERROR
            "${probe} ${_built} with ${_case}; expected an error over \"${expect}\".")
    elseif(NOT _output MATCHES "${expect}")
        message(FATAL_ERROR
            "${probe} failed to ${_build} with ${_case}, but not over "
            "\"${expect}\":\n${_output}")
    endif()
endfunction()

# A configure-time check runs only when CMake configures, and an edit to a
# header is not something CMake configures for: the build recompiles the tests
# and runs no probe. Listing what a probe compiles as configure dependencies
# makes the next build after any edit to them reconfigure, and so re-run every
# probe. The list is the probe and every header it reaches; a new include in
# one of those headers belongs in the callers' lists too.
function(_stripseq_probe_depends probe)
    list(TRANSFORM ARGN PREPEND ${STRIPSEQ_INCLUDE_DIR}/stripseq/ OUTPUT_VARIABLE _headers)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        ${_stripseq_compile_fail_dir}/${probe} ${_headers})
endfunction()

# SequenceBuilder::build_const() refuses an invalid sequence. What each case
# must name is the function build_const() calls for its Error, or for a mistake
# the types refuse, a word every compiler uses for it.
function(stripseq_check_build_const)
    _stripseq_probe_depends(build_const.cpp sequence.h color.h arithmetic.h config.h)

    stripseq_probe(build_const.cpp "" STRIPSEQ_PROBE=0)
    stripseq_probe(build_const.cpp "sequence_has_no_steps" STRIPSEQ_PROBE=1)
    stripseq_probe(build_const.cpp "sequence_has_more_steps_than_its_capacity" STRIPSEQ_PROBE=2)
    stripseq_probe(build_const.cpp "sequence_has_a_zero_duration_fade" STRIPSEQ_PROBE=3)
    stripseq_probe(build_const.cpp "sequence_repeat_count_is_zero" STRIPSEQ_PROBE=4)
    stripseq_probe(build_const.cpp "sequence_is_endless_but_has_a_landing_color" STRIPSEQ_PROBE=5)
    stripseq_probe(build_const.cpp "sequence_is_endless_but_has_a_start_color" STRIPSEQ_PROBE=6)
    stripseq_probe(build_const.cpp "sequence_is_longer_than_2_pow_29_ms" STRIPSEQ_PROBE=7)
    stripseq_probe(build_const.cpp "sequence_is_endless_but_its_loop_is_0_ms" STRIPSEQ_PROBE=8)
    stripseq_probe(build_const.cpp "a sequence needs room for at least one step" STRIPSEQ_PROBE=9)
    stripseq_probe(build_const.cpp "narrow" STRIPSEQ_PROBE=10)

    message(STATUS "build_const() refuses every invalid sequence it was shown")
endfunction()

# config.h refuses a capacity out of range, which a variant cannot show, since
# every variant has to build. The ends of the range must compile, and a value
# past either end must fail with the #error that names the macro.
function(stripseq_check_config_range)
    _stripseq_probe_depends(config_range.cpp config.h)

    stripseq_probe(config_range.cpp "" STRIPSEQ_MAX_SEGMENTS=1)
    stripseq_probe(config_range.cpp "" STRIPSEQ_MAX_SEGMENTS=255)
    foreach(_outside 0 256)
        stripseq_probe(config_range.cpp "STRIPSEQ_MAX_SEGMENTS must be 1..255"
            STRIPSEQ_MAX_SEGMENTS=${_outside})
    endforeach()

    message(STATUS "config.h refuses a segment capacity outside 1..255")
endfunction()

# The types refuse a use that would compile into something other than it says.
# What each case must contain is the word the compilers share for the refusal.
# Never the type's name: this repository's own path matches "Sequencer".
function(stripseq_check_misuse)
    _stripseq_probe_depends(misuse.cpp
        strip.h segment.h sequencer.h sequence.h color.h arithmetic.h config.h)

    stripseq_probe(misuse.cpp "" STRIPSEQ_PROBE=0)
    foreach(_deleted RANGE 1 5)
        stripseq_probe(misuse.cpp "deleted" STRIPSEQ_PROBE=${_deleted})
    endforeach()
    # In both builds, since the constructor each keeps private is its own. More
    # than the one word, because the output holds paths, and /private is one.
    foreach(_white 0 1)
        stripseq_probe(misuse.cpp "private (constructor|within this context)"
            STRIPSEQ_PROBE=6 STRIPSEQ_WHITE_CHANNEL=${_white})
    endforeach()

    message(STATUS "the types refuse every misuse they were shown")
endfunction()

# An application built with other settings than the library must not link. What
# the linker has to name is the namespace config.h makes of the application's
# settings, which is how the user finds out which of the two is set wrong.
function(stripseq_check_settings)
    _stripseq_probe_depends(settings.cpp stripseq.h
        strip.h segment.h sequencer.h sequence.h color.h arithmetic.h config.h)

    # The library's settings, given rather than left to config.h, so that a new
    # default there changes nothing here. The probe replaces one of them.
    set(_library STRIPSEQ_WHITE_CHANNEL=0 STRIPSEQ_MAX_SEGMENTS=4)
    stripseq_probe(settings.cpp "" LINK STRIPSEQ_PROBE=0 ${_library})
    stripseq_probe(settings.cpp "rgbw_4_segments" LINK STRIPSEQ_PROBE=1 ${_library})
    stripseq_probe(settings.cpp "rgb_2_segments" LINK STRIPSEQ_PROBE=2 ${_library})

    message(STATUS "an application with other settings than the library does not link")
endfunction()

# The Zephyr adapter refuses a devicetree, a setting or a buffer that would light
# the wrong LEDs. The first cases are the same in both builds, and the color
# mapping is read only with the white channel.
function(stripseq_check_zephyr_adapter)
    set(_module ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../zephyr/include)
    set(_fakes ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../tests/fake_zephyr)
    _stripseq_probe_depends(zephyr_adapter.cpp
        strip.h segment.h sequencer.h sequence.h color.h arithmetic.h config.h)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
        ${_module}/stripseq/zephyr/led_strip.h)

    foreach(_white 0 1)
        stripseq_probe(zephyr_adapter.cpp ""
            STRIPSEQ_PROBE=0 STRIPSEQ_WHITE_CHANNEL=${_white} INCLUDES ${_module} ${_fakes})
        stripseq_probe(zephyr_adapter.cpp "set CONFIG_LED_STRIP=y"
            STRIPSEQ_PROBE=1 STRIPSEQ_WHITE_CHANNEL=${_white} INCLUDES ${_module} ${_fakes})
        stripseq_probe(zephyr_adapter.cpp "not a whole number of pixels"
            STRIPSEQ_PROBE=3 STRIPSEQ_WHITE_CHANNEL=${_white} INCLUDES ${_module} ${_fakes})
    endforeach()
    stripseq_probe(zephyr_adapter.cpp "the buffer cannot be passed through"
        STRIPSEQ_PROBE=2 STRIPSEQ_WHITE_CHANNEL=0 INCLUDES ${_module} ${_fakes})
    stripseq_probe(zephyr_adapter.cpp "exactly as many channels as an RGBW pixel"
        STRIPSEQ_PROBE=4 STRIPSEQ_WHITE_CHANNEL=1 INCLUDES ${_module} ${_fakes})
    foreach(_mapping 5 6)
        stripseq_probe(zephyr_adapter.cpp
            "color_mapping_must_name_red_green_blue_and_white_once_each"
            STRIPSEQ_PROBE=${_mapping} STRIPSEQ_WHITE_CHANNEL=1 INCLUDES ${_module} ${_fakes})
    endforeach()

    message(STATUS "the Zephyr adapter refuses every strip it cannot drive")
endfunction()
