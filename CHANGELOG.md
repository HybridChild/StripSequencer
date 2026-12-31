# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Breaking

- **Gamma correction is always on**, and `STRIPSEQ_GAMMA` and `CONFIG_STRIPSEQ_GAMMA` are removed. Delete the setting from your build. If you had turned gamma off, linear output is no longer available: every color passes through the table on its way to the buffer.

### Added

- `samples/flame`, a whole fire drawn from each pixel's height and the time alone. It was one of the showcase's animations.
- Board overlays for the Nucleo-U083RC, for every sample but `frame_cost`, and for the Nucleo-F072RB and Nucleo-F401RE, for `strip_demo`.
- A patch for Zephyr's STM32 SPI driver, applied with `west patch`, without which the first pixel shows a stray green bit on the Nucleo-U083RC and Nucleo-F072RB. `zephyr/patches.yml` says how to apply it.
- `scripts/twister.sh`, which builds every sample on every board it supports.
- `reports/`, with the library's footprint at each release.

### Changed

- The samples build against Zephyr v4.5.0.

## [0.1.0] - 2026-10-18

Initial public release.

[Unreleased]: https://github.com/HybridChild/StripSequencer/compare/v0.1.0...HEAD
[0.1.0]: https://github.com/HybridChild/StripSequencer/releases/tag/v0.1.0
