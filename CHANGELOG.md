# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Breaking

Most of these stop the build where your code has to change. The compiler does not catch a negative `pixel_delay`, the new meaning of what `Strip::add()` returns, `STRIPSEQ_GAMMA=0` in a CMake build, or a `ColorFn` that relies on the playhead staying at 0 with nothing loaded, so look for those yourself.

- Gamma correction is always applied. `STRIPSEQ_GAMMA` and `CONFIG_STRIPSEQ_GAMMA` are gone.
- Each sequence is stored at its own size. The builder is told how many steps to make room for, `SequenceBuilder<2>{}`, and what it builds is a `SequenceBuf<2>`. `STRIPSEQ_MAX_STEPS` and `CONFIG_STRIPSEQ_MAX_STEPS` are gone.
- A `Sequence` refers to a sequence of any size. Declare constants `constexpr auto`, and pass a `Sequence` by value, as `Sequencer::sequence()` now returns it.
- A segment on a strip is known by its sequencer. `Strip::remove(seq)` and `Strip::finished(seq, now)` replace `segment()`, `segment_count()`, `remove(index)`, `drop_finished()`, `Segment::drives()` and `Segment::finished()`.
- `Strip::add()` clips a segment that runs past the end of the strip, and returns `false` only when the list is full.
- `Strip::clear()` is now `Strip::remove_all()`.
- A negative `pixel_delay` is the mirror image of the positive one, so a wipe runs its full length from the far end.
- `OffsetFn` and `set_offset_fn()` are gone. Use a negative `pixel_delay` for a mirror, and a `ColorFn` for any other offset.
- `spread()` is a method of `Segment`: `s.spread(3000)`. `set_pixel_delay_q8()` is gone.
- `set_pixel_delay()` clamps a delay that is too large, and returns nothing.
- `timebase` is gone. The playhead of a sequencer with nothing loaded runs while it plays.
- `Transition::Step` is gone. Use `hold(c, ms)`.
- `SequenceBuilder::endless()` is gone. A sequence is endless unless `repeat()` says otherwise.
- `Strip::brightness()`, `Step`, `Sequence::loop_duration_ms()` and `Sequence::total_duration_ms()` are no longer part of the API.
- `Strip` and `Sequencer` cannot be copied, and `Segment` cannot be default-constructed.
- `Color{r, g, b}` does not compile. Use `Color::rgb(r, g, b)`, or `Color::rgb8(r, g, b)` for 8-bit channels.
- An application built with other settings than the library no longer links. `STRIPSEQ_MAX_SEGMENTS` must be a plain number.

### Added

- `samples/blink`, the smallest complete Zephyr application, and `samples/flame`, a fire drawn from a `ColorFn`.
- Board overlays for the Nucleo-U083RC, for every sample, and for the Nucleo-F072RB and Nucleo-F401RE, for `strip_demo`.
- A patch for Zephyr's STM32 SPI driver, which removes a stray green bit from the first pixel on the Nucleo-U083RC and Nucleo-F072RB. `zephyr/patches.yml` says how to apply it.
- `scripts/twister.sh`, which builds every sample on every board it supports, and `scripts/ci-local`, which runs everything CI runs.
- `reports/`, with the library's footprint and the cycles a frame takes, at each release.

### Changed

- The cookbook is part of [FEATURES.md](docs/FEATURES.md), with new recipes for a solid color, for fading to a new color and for a single LED.
- The samples build against Zephyr v4.5.0.
- Drawing a frame takes up to 3% longer on a Cortex-M0, and 4 to 8% longer on a Cortex-M7.

## [0.1.0] - 2026-10-18

Initial public release.

[Unreleased]: https://github.com/HybridChild/StripSequencer/compare/v0.1.0...HEAD
[0.1.0]: https://github.com/HybridChild/StripSequencer/releases/tag/v0.1.0
