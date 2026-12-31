# StripSequencer

A C++20 library that animates addressable LED strips, such as the WS2812, on microcontrollers.

[![CI](https://github.com/HybridChild/StripSequencer/actions/workflows/ci.yml/badge.svg)](https://github.com/HybridChild/StripSequencer/actions/workflows/ci.yml)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue)](https://github.com/HybridChild/StripSequencer)
[![Zephyr module](https://img.shields.io/badge/Zephyr-module-blueviolet)](zephyr/module.yml)
[![License: Apache-2.0](https://img.shields.io/badge/License-Apache_2.0-blue)](LICENSE)

## Overview

You describe an animation once, as a list of colors and how long each takes. **StripSequencer** works out what every pixel shows at any moment, writes it into a buffer you own, and tells you how long until it changes. Your driver sends the buffer to the strip.

- **One mechanism makes the common effects.** Every pixel shows the same animation, and each can lag the one before it by a fixed time. Depending on the colors and the lag, that is a blink, a comet, a rainbow, a wipe or a progress bar. For anything else, [a function of yours](docs/FEATURES.md#drawing-with-a-function) picks the colors.
- **It never drifts.** Colors are looked up from the time itself, so a frame that comes late shows what belongs there now, and animations that start together stay together.
- **The device can sleep.** `render()` returns how long the picture stays as it is, so the device knows whether to draw again at its frame rate, after *n* ms, or not until your code changes something.
- **Animations can overlap.** Lay an alert over a background, and when the alert goes, the background is where it would have been without it.
- **A mistake in an animation is a compile error** that names the mistake. An animation built from user input returns an error instead, and after that nothing can fail.

It uses no heap, no exceptions, no RTTI and no floating point. It touches no hardware and reads no clock, so an animation can be tested on a laptop. The same repository is a CMake library for any platform and a Zephyr module. [A build option](#configuration) adds support for strips with a white LED in every pixel. [DESIGN.md](docs/DESIGN.md#non-goals) says what is left out and why.

## Quick start

### In a CMake project

```cmake
include(FetchContent)
FetchContent_Declare(StripSequencer
    GIT_REPOSITORY https://github.com/HybridChild/StripSequencer.git
    GIT_TAG        main)
FetchContent_MakeAvailable(StripSequencer)

target_link_libraries(app PRIVATE StripSequencer::stripseq)
```

`add_subdirectory()` on a checkout works too. The library asks for C++20 and CMake 3.21 or later, and sets no compiler flags.

### In a Zephyr application

Add the repository to your `west.yml`:

```yaml
# under manifest: projects:
- name: stripseq
  url: https://github.com/HybridChild/StripSequencer
  revision: main
  path: modules/lib/stripseq
```

Then in `prj.conf`:

```ini
CONFIG_CPP=y
CONFIG_STD_CPP20=y
CONFIG_STRIPSEQ=y
CONFIG_LED_STRIP=y
```

Zephyr's default minimal C++ library is enough. The module also hands the buffer to Zephyr's `led_strip` driver, and [FEATURES.md](docs/FEATURES.md#on-zephyr) has the frame loop.

### Blink

Here the whole strip blinks red. The sequence `kBlink` describes the animation, the `Sequencer` plays it, the `Segment` says which pixels show it, and the `Strip` draws them into the buffer:

```cpp
#include <stripseq/stripseq.h>

using namespace stripseq;

static constexpr uint16_t kPixels = 30;

static uint8_t   buffer[kPixels * Strip::bytes_per_pixel];
static Sequencer seq;
constinit static Strip strip(buffer);   // takes the number of pixels from the buffer

// Red for 500 ms and dark for 500 ms, over and over. Checked by the compiler, stored in flash.
static constexpr auto kBlink =
    SequenceBuilder<2>{}.hold(colors::red, 500).hold(colors::black, 500).build_const();

int main() {
    seq.load(kBlink);
    seq.play(now());                        // your 64-bit millisecond clock
    strip.add(Segment(0, kPixels, seq));    // on every pixel

    for (;;) {
        const uint32_t hold = strip.render(now());
        send_to_strip(buffer, sizeof buffer);   // your driver, in the byte order of the chip

        if (hold == hold_forever)
            wait_for_event();                   // nothing changes until your code changes it
        else
            sleep_ms(hold != 0 ? hold : 16);    // 0 means a fade: about 60 Hz
    }
}
```

`now()`, `send_to_strip()`, `wait_for_event()` and `sleep_ms()` stand for your platform's own.

After a call that changes something, such as `play()` or `add()`, render again at once, because the last hold did not take the change into account. A loop that sleeps therefore needs a way to be woken.

Give the segment a [`pixel_delay`](docs/FEATURES.md#segments-and-pixel_delay), and the same red travels down the strip. The other common effects are among the [recipes](docs/FEATURES.md#recipes).

## Configuration

| CMake | Kconfig | Default | What it sets |
| --- | --- | --- | --- |
| `STRIPSEQ_MAX_SEGMENTS` | `CONFIG_STRIPSEQ_MAX_SEGMENTS` | 4 | How many segments a strip can hold, from 1 to 255. Each takes 16 bytes in every `Strip`. |
| `STRIPSEQ_WHITE_CHANNEL` | `CONFIG_STRIPSEQ_WHITE_CHANNEL` | 0 | 1 gives every color and every pixel a [white channel](docs/FEATURES.md#the-white-channel), for RGBW strips such as the SK6812. |

In CMake, set them on the library as `PUBLIC`, so that your code is compiled with the same settings:

```cmake
target_compile_definitions(stripseq PUBLIC STRIPSEQ_WHITE_CHANNEL=1)
```

If the two differ, the program does not link. An undefined `stripseq::rgbw_4_segments::Strip::render` means that your code was built with the white channel and four segments, and the library was not.

## Footprint and speed

| | RGB | RGBW |
| --- | --: | --: |
| Code and constants in flash, Cortex-M0 | 1710 B | 1730 B |
| Code and constants in flash, Cortex-M4 | 1686 B | 1696 B |
| A sequence of two steps, in flash | 44 B | 56 B |
| `Sequencer`, in RAM | 24 B | 24 B |
| `Strip` with room for four segments, in RAM | 76 B | 76 B |
| The buffer, in RAM | 3 B per pixel | 4 B per pixel |

The flash figures are for a program that uses the whole API, built with GCC 16.2 at `-Os`. Building sequences at run time adds about 200 B. A Cortex-M0 also needs up to 330 B of the compiler's own routines, mostly for division, which many programs link already. The [footprint report](reports/footprint-0.2.0.md) has the details. Nothing but the buffer grows with the length of the strip.

Drawing 60 pixels takes 0.5 to 2 ms on a Cortex-M0 at 48 MHz, and 18 to 59 µs on a Cortex-M7 at 480 MHz, depending on the animation. The [frame cost report](reports/frame-cost-0.2.0.md) has the cycles.

## Documentation

- **[FEATURES.md](docs/FEATURES.md)** - Every feature with examples, then recipes for the common effects
- **[DESIGN.md](docs/DESIGN.md)** - How the library works, and the reasons behind the design
- **[`include/stripseq/`](include/stripseq/)** - The API, with the contract of each declaration beside it
- **[CHANGELOG.md](CHANGELOG.md)** - What changed in each release, and what that asks of your code

The samples are Zephyr applications:

- **[`blink`](samples/blink/README.md)** - The smallest complete application, to start your own from
- **[`strip_demo`](samples/strip_demo/README.md)** - A check of a new board and strip, one stage at a time
- **[`showcase`](samples/showcase/README.md)** - Eleven animations, one for each press of a button
- **[`flame`](samples/flame/README.md)** - A fire, drawn by a function

## Building and testing

```sh
scripts/build.sh && scripts/test.sh            # the tests, in three configurations
scripts/build.sh gcc && scripts/test.sh gcc    # the same with GCC
scripts/cross-check.sh                         # builds for a bare-metal Cortex-M0 and M4
scripts/twister.sh                             # builds the samples in a Zephyr workspace
scripts/ci-local                               # everything CI runs, or only the steps you name
```

CI runs all of it on Ubuntu 26.04. The tests run with GCC 15 and Clang 21, then with each under the address and undefined-behavior sanitizers, and once more with CMake 3.21, the oldest supported. The bare-metal check uses Arm GCC 14.

The scripts run on Linux and macOS, and on Windows under WSL. On macOS `g++` is Apple's Clang, so set `STRIPSEQ_GCC_SUFFIX` to name a real GCC, such as `-16` for Homebrew's `g++-16`.

For VS Code, `scripts/ide-setup.sh` writes the settings that depend on your machine, and `scripts/ide-index.sh` indexes the code after the first builds.

## License

Copyright 2026 Esben Dueholm Nørgaard. Licensed under the [Apache License, Version 2.0](LICENSE), the same as Zephyr.
