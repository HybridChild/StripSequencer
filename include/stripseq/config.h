/*
 * Copyright (c) 2026 Esben Dueholm Nørgaard
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Build-time configuration: two knobs, both overridable from the build system.
 *
 * Every macro is #ifndef-guarded, which is what lets the Zephyr module in
 * zephyr/CMakeLists.txt translate Kconfig into -D definitions without a single
 * Zephyr-aware line anywhere in include/ or src/.
 *
 * STRIPSEQ_WHITE_CHANNEL changes *compiled behaviour* rather than a constant:
 * sizeof(Color), the size of every step and Strip::bytes_per_pixel all follow
 * it. No single compiled artifact represents both settings, which is why the
 * host build compiles the whole library once for each -- see
 * cmake/stripseq_variant.cmake.
 *
 * Macros rather than template parameters. For the white channel that is
 * forced: it changes a struct's layout, which a template parameter cannot do
 * without splitting every downstream type as well.
 *
 * For the segment capacity it is a choice. Nothing holds a Strip*, so Strip<N>
 * would infect nothing. It is a macro because an unused slot costs 16 bytes
 * against a pixel buffer of hundreds, and a system has one or two strips. The
 * price is that every strip is sized alike. Sequences are the opposite case, a
 * dozen of them with one to eight steps each, which is why SequenceBuf<N> takes
 * its capacity as a parameter.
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

#endif  /* STRIPSEQ_CONFIG_H_ */
