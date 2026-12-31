# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Moving from 0.1.0

Most of what changed no longer compiles, so the compiler finds the places for you. Begin with the sequences, which every program has:

| In 0.1.0 | Now |
| --- | --- |
| `constexpr Sequence kBlink = SequenceBuilder{}` … | `constexpr auto kBlink = SequenceBuilder<2>{}` …, with the number of steps |
| `Sequence user_pulse;` as the target of `build()` | `SequenceBuf<2> user_pulse;`, the same size as its builder |
| `fade_to(c, ms, Transition::Step)` | `hold(c, ms)` |
| `.endless()` | Leave it out |
| `s.set_pixel_delay_q8(spread(3000, kPixels))` | `s.spread(3000)` |
| `s.set_offset_fn(mirrored)` | A negative `pixel_delay` |
| `seq.load(timebase); seq.play(now);` | `seq.play(now);` |
| `strip.clear()` | `strip.remove_all()` |
| `strip.drop_finished(now)` | `if (strip.finished(seq, now)) strip.remove(seq);` for each overlay |
| `strip.segment(0) = Segment(0, 15, seq)` | `strip.remove(seq)`, then `strip.add(Segment(0, 15, seq))`, which puts it on top |
| `Color{r, g, b}` | `Color::rgb(r, g, b)` |
| `CONFIG_STRIPSEQ_MAX_STEPS`, `CONFIG_STRIPSEQ_GAMMA` | Delete the line |

These still compile and do something else, so look for them yourself:

- **A negative `pixel_delay`** on a finite sequence, such as a wipe, now starts at the far end and runs its full length.
- **`Strip::add()`** returns `true` for a segment that runs past the end of the strip, and clips it. Only a full list returns `false`.
- **`STRIPSEQ_GAMMA=0`** in a CMake build has no effect. Colors chosen for linear output come out darker.
- **A `ColorFn` on a sequencer with nothing loaded** gets a playhead that runs while the sequencer plays, where it used to get 0.

### Breaking

- **Gamma correction is always applied**, and is no longer a build option. Linear output is a [non-goal](docs/DESIGN.md#non-goals).
- **Each sequence is stored at its own size**, so one of two steps takes 44 bytes rather than 116, or 56 rather than 152 in RGBW. The builder is told how many steps to make room for, `SequenceBuilder<2>{}`, and what it builds is a `SequenceBuf<2>`. A `Sequence` now refers to one of any size: declare constants `constexpr auto`, and pass a `Sequence` by value.
- `STRIPSEQ_MAX_STEPS` and `CONFIG_STRIPSEQ_MAX_STEPS` are gone. `TooManySteps` counts against the builder's own capacity.
- `Sequencer::sequence()` returns a `Sequence` by value.
- **A segment on a strip is known by its sequencer.** `Strip::remove(seq)` takes out every segment `seq` drives, and `Strip::finished(seq, now)` says whether they are done, so an overlay can end over an animation that stays. They replace `segment()`, `segment_count()`, `remove(index)`, `drop_finished()`, `Segment::drives()` and `Segment::finished()`. In the frame loop, write `if (strip.finished(seq, now)) strip.remove(seq);` for each overlay that should go. To change a segment, remove it and add another.
- `Strip::add()` clips a segment that runs past the end of the strip rather than refusing it, and returns `false` only when the list is full.
- `Strip::clear()` is now `Strip::remove_all()`, since it empties the list and leaves the LEDs as they are until the next `render()`.
- `Segment` can no longer be default-constructed, so every segment has a sequencer.
- **A negative `pixel_delay` is the mirror image of the positive one.** The last pixel leads and pixel 0 is the furthest behind, so a wipe at −30 ms runs from the far end and takes as long as one at 30 ms, where it used to start almost finished. An endless animation runs the way it did, at another point in its loop.
- **`OffsetFn` and `set_offset_fn()` are gone**, which takes a segment from 20 bytes to 16. A mirror is a negative `pixel_delay`. An offset of any other kind goes in a `ColorFn`, which asks its sequence about a different playhead: `return kTwinkle.at(playhead_ms - offset);`. `ColorFn` is now the one place to plug in.
- **`spread()` is a method of the segment**, which knows its own pixel count: write `s.spread(3000)` for `s.set_pixel_delay_q8(spread(3000, kPixels))`. `set_pixel_delay_q8()` is gone, so every delay is in milliseconds, and one with a fraction is given as a total to spread.
- **`timebase` is gone.** The playhead of a sequencer with nothing loaded now runs while it plays, where it used to stay at 0, so `seq.play(now())` is all a `ColorFn` that draws from time alone needs. Call `seq.load(no_sequence)` first if something was loaded.
- `set_pixel_delay()` clamps a delay too large to stagger rather than refusing it, and returns nothing.
- **`Strip::brightness()` and `SequenceBuilder::endless()` are gone.** Your code chose the brightness, so keep the number there if you need to read it back. A sequence is endless whenever `repeat()` is left out.
- `Sequence::loop_duration_ms()` and `total_duration_ms()` are private. `at()` says what a sequence shows and for how long.
- `Step` is no longer part of the API. `fade_to()` and `hold()` are how steps are made.
- **`Transition::Step` is gone**, so a transition is always a curve. Write `hold(c, ms)` for `fade_to(c, ms, Transition::Step)`.
- `Strip` and `Sequencer` cannot be copied. A function that took one by value compiled, and what it did to the copy was lost: take a reference.
- `Color{255, 0, 0}` does not compile. It read as full red and showed black, since a channel has sixteen bits: write `Color::rgb8(255, 0, 0)`. `Color{}` is still black.
- **An application built with other settings than the library no longer links.** It used to link and write past the pixel buffer, or show black. The settings are now an inline namespace, so `stripseq::Strip` is also `stripseq::rgb_4_segments::Strip`, and the linker names the ones the application was built with. Include a header rather than declaring `namespace stripseq { class Strip; }` yourself, and define `STRIPSEQ_MAX_SEGMENTS` as a plain number.

### Added

- `samples/blink`, the smallest complete Zephyr application, to start your own from.
- `samples/flame`, a whole fire drawn from each pixel's height and the time alone. It was one of the showcase's animations.
- Board overlays for the Nucleo-U083RC, for every sample, and for the Nucleo-F072RB and Nucleo-F401RE, for `strip_demo`.
- A patch for Zephyr's STM32 SPI driver, applied with `west patch`, without which the first pixel shows a stray green bit on the Nucleo-U083RC and Nucleo-F072RB. `zephyr/patches.yml` says how to apply it.
- `scripts/twister.sh`, which builds every sample on every board it supports.
- `scripts/ci-local`, which runs everything CI runs, or only the steps you name.
- `reports/`, with the library's footprint and the cycles a frame takes, at each release.

### Changed

- The cookbook is part of [FEATURES.md](docs/FEATURES.md), with new recipes for a solid color, for fading to a new color and for a single LED.
- The samples build against Zephyr v4.5.0.
- Drawing a frame takes up to 3% longer on a Cortex-M0, and 4 to 8% longer on a Cortex-M7. For 60 pixels that is at most 43 µs at 48 MHz, and 3 µs at 480 MHz.

## [0.1.0] - 2026-10-18

Initial public release.

[Unreleased]: https://github.com/HybridChild/StripSequencer/compare/v0.1.0...HEAD
[0.1.0]: https://github.com/HybridChild/StripSequencer/releases/tag/v0.1.0
