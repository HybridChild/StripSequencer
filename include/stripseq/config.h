/*
 * Copyright (c) 2026 Esben Dueholm Nørgaard
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* The library's two settings. Define them for the library and for everything
 * that includes its headers alike, in CMake or through Kconfig: README.md,
 * "Configuration". Why they are macros is docs/DESIGN.md, "The C++ around it".
 *
 * Both are #ifndef-guarded, which is what lets zephyr/CMakeLists.txt turn
 * Kconfig into definitions with no Zephyr-aware line in include/ or src/.
 */

#ifndef STRIPSEQ_CONFIG_H_
#define STRIPSEQ_CONFIG_H_

#ifndef STRIPSEQ_MAX_SEGMENTS
#define STRIPSEQ_MAX_SEGMENTS 4     /* segments a strip can hold; sets strip size */
#endif

/* Segments are counted in uint8_t -- Strip::count_ and every loop over it -- so
 * past 255 a count wraps before it reaches the capacity, and the strip goes on
 * writing from the first slot. Zero would be an array of nothing.
 * zephyr/Kconfig states the same range; this is the check for a build that
 * defines the macro itself. */
#if STRIPSEQ_MAX_SEGMENTS < 1 || STRIPSEQ_MAX_SEGMENTS > 255
#error "STRIPSEQ_MAX_SEGMENTS must be 1..255: a strip counts its segments in a uint8_t"
#endif

#ifndef STRIPSEQ_WHITE_CHANNEL
#define STRIPSEQ_WHITE_CHANNEL 0    /* 1 adds the fourth channel everywhere */
#endif

/* The namespace everything in the library is declared in, named after the
 * settings: rgb_4_segments, or rgbw_4_segments with the white channel. Every
 * public header opens `namespace stripseq::inline STRIPSEQ_SETTINGS`. Inline,
 * so nobody writes it -- stripseq::Strip is stripseq::rgb_4_segments::Strip.
 *
 * It is there for the linker, which matches functions by name and does not know
 * that two builds disagree about the size of a Color. With the settings in
 * every name, an application built with other settings does not link.
 *
 * STRIPSEQ_MAX_SEGMENTS is pasted in as it is written, so it has to be a plain
 * number: neither (4) nor another constant's name makes a namespace. */
#define STRIPSEQ_SETTINGS_PASTE(channels, segments) channels##_##segments##_segments
#define STRIPSEQ_SETTINGS_NAME(channels, segments) STRIPSEQ_SETTINGS_PASTE(channels, segments)
#if STRIPSEQ_WHITE_CHANNEL
#define STRIPSEQ_SETTINGS STRIPSEQ_SETTINGS_NAME(rgbw, STRIPSEQ_MAX_SEGMENTS)
#else
#define STRIPSEQ_SETTINGS STRIPSEQ_SETTINGS_NAME(rgb, STRIPSEQ_MAX_SEGMENTS)
#endif

#endif  /* STRIPSEQ_CONFIG_H_ */
