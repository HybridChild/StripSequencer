# CLAUDE.md

**StripSequencer** is an OS-agnostic C++20 library for animating WS2812-style LED strips: a standalone CMake library that a Zephyr module wraps.

## Stop and ask when something is unclear

**Ask rather than pick an interpretation and carry on.** That covers ambiguity in the design, a case it does not cover, and anything that looks wrong — including a recorded decision that turns out not to survive contact with a change. Say what is unclear, give the concrete options and what each costs, and recommend one.

Asking is cheap here and guessing is not. An unexamined assumption does not just risk being wrong; it hardens fast, becoming code, then precedent, then something later work quietly builds on.

This is not licence to stop at every fork. Do everything that does not depend on the answer first, then ask once, with the question narrowed to what actually blocks.

## Where things are explained

Each fact has one home. Correct it there, and point to it from everywhere else, this file included.

| Source | Holds | Read it before |
| --- | --- | --- |
| [`docs/DESIGN.md`](docs/DESIGN.md) | The mechanism, the priorities, the non-goals with the rule for what belongs in the library, and the decisions with their prices | changing behavior, adding a feature, or assessing the library |
| [`docs/FEATURES.md`](docs/FEATURES.md) | How the API is used, then the recipes | writing a sample, a recipe or anything else that calls the library |
| The comment beside a declaration or definition | Its contract, and the reasons that concern it alone | changing it |
| The comments in `CMakeLists.txt`, `cmake/`, `zephyr/`, and a sample's overlay and `prj.conf` | Why the build and the board are set up this way, and what was verified against the driver source | changing them, or deriving a driver's behavior again |
| [`samples/strip_demo/README.md`](samples/strip_demo/README.md) | The boards, and the order to look in when the hardware disagrees with the host | working at the bench |
| [`reports/`](reports/) | Flash and object sizes for each release, and the cycles a frame takes, measured on the bench | making a claim about size or speed |
| [`README.md`](README.md) | What the library is for, one complete example, the settings, headline numbers | |
| [`CHANGELOG.md`](CHANGELOG.md) | User-visible changes, under `[Unreleased]` until a release | finishing a user-visible change |

**A reason that concerns one declaration stays in the comment beside it. A reason that shapes the library goes to DESIGN.md**, as a choice, its reason and its price, and the comment points there. When something is decided, record it in the one of these it belongs to. Don't start a decision log.

## Ground rules

These hold for every change. DESIGN.md gives the reasons.

- **There is no per-pixel state inside the library, ever.** Every frame is made from the time alone.
- **The library never sets a toolchain flag.** The core target states `cxx_std_20` as a compile feature and nothing else. Warnings are applied only when `PROJECT_IS_TOP_LEVEL`, so they shape our own builds and never a consumer's.
- **No heap, exceptions, RTTI or Zephyr in the core, and no floating point anywhere in the library**, not even at compile time. Tests may use `double` as an independent oracle.
- **No dynamic initialization at file scope, and no function-local statics**, whose guard calls `__cxa_guard_acquire`. Every table is `constexpr` or a `const` array in flash.
- **Only `<cstdint>` and `<cstddef>`.** Where a `min` is wanted, write it.
- **Every change ends green**: all three variants (`default`, `rgbw`, `tight`) on gcc and clang, the cross-check for both cores, and `scripts/twister.sh`, which builds every sample on every board and in every configuration its `sample.yaml` names, and the code of FEATURES.md.

`scripts/cross-check.sh` enforces the two headers, the initialization rule and an allowlist of the run-time helpers each object may call.

## Commands

```sh
scripts/build.sh && scripts/test.sh            # all three variants with the default compiler, in seconds
scripts/build.sh gcc && scripts/test.sh gcc    # with GCC; on macOS, set STRIPSEQ_GCC_SUFFIX=-16 for Homebrew's
scripts/cross-check.sh                         # bare-metal Cortex-M0 and M4
scripts/twister.sh                             # Zephyr; ZEPHYR_WORKSPACE points it at a workspace
scripts/ci-local                               # all of the above as CI runs it, and the sanitizers; or name the steps
tools/footprint/footprint.sh                   # flash and object sizes
tools/frame_cost/frame_cost.sh                 # cycles per frame, on the board attached; -b names another
scripts/clean.sh                               # delete every build tree; -n lists them and deletes nothing
```

**Don't let old build trees pile up.** Each preset, CI step, sample and board has a `build-*` tree of its own. When work is finished and trees nobody needs are lying around, run `scripts/clean.sh`. It takes all of them, so rebuild before the next `scripts/test.sh`, `scripts/sample-flash.sh` or `scripts/ide-index.sh`.

The figures in README.md are copied by hand from the reports, so a change that moves them reruns the tool and updates both.

## Writing code against the API

FEATURES.md is the reference. The mistakes most easily made:

- After a control call, such as `play()`, `seek()`, `add()` or `set_brightness()`, render again at once. The last hold did not know about the call.
- A steady color is loaded and never played. If it plays, the device wakes at the end of every step to draw the same thing.
- A `ColorFn` whose color may still change returns 0, or the time until it does. `hold_forever` means never again, and the strip adds the paused case by itself.
- A `ColorFn`'s `index` counts from the start of its segment, not of the strip.
- Time is an `int64_t` that never wraps. Casting a 32-bit tick to `int64_t` compiles, and every animation jumps after 49.7 days: extend it, as FEATURES.md does in "The clock".
- The buffer holds red, green, blue and white, in that order. The chip's order is the driver code's business.
- Keep what `build_const()` returns in a `constexpr auto`. A `Sequence` only refers to it.
- A segment that is removed and added again goes on top, so add its overlays again after it.

## Tests

- `tests/` has one file per area, and every file is compiled once for each variant. A case that needs the white channel or more than two segments guards itself with the setting.
- The C++ blocks of README.md and FEATURES.md are the acceptance criteria. `cmake/stripseq_docs.cmake` extracts them, `tests/docs.cpp` compiles and runs them, and `tests/docs_on_zephyr` compiles the section on Zephyr. A block may use only what an earlier block defines.
- **If a recipe turns awkward, that is a finding about the API**, not a reason to hide it in the test. If Blink takes more than describing the sequence and loading, starting and placing it, something is wrong upstream.
- A golden hash pins the frames of each recipe. One that changes is a bug, unless the change is meant to alter what a strip shows.
- What must not compile or link is tested by a probe in `tests/compile_fail/`, run when CMake configures.

## The guides in `notes/`

`docs/` and the code record what *this* project decided; **`notes/` teaches the concept behind it**, from first principles, using this repo as the running example. A guide should be readable by someone who has never seen this project. When a change touches something a guide explains, update the guide along with it. Git ignores the folder, so a clone does not have it, and a commit never shows whether a guide was updated.

The guides follow a shared skeleton, and an edit keeps it: an opening roadmap, numbered concept sections each building on the last, a synthesis where there is one, a **lab** of numbered exercises with commands, expected output and a **Proves:** line, then the model in one paragraph and where to go next. Cross-reference by `§` within a guide and by name across them. Cite this repo by function name, and Zephyr by `file:line` against v4.5.0. Keep `notes/README.md` current as the index — reading order, dependencies, and what each guide assumes.

## Bench hardware

An 11-pixel RGBW strip. Its main board is a Nucleo-H753ZI, over I2S3 on PD6 through `worldsemi,ws2812-i2s`. The Nucleo-U083RC drives the same strip from a UART, the F072RB and F401RE drive it over SPI, and strip_demo's README says what each needs from Zephyr.

The one fact that reaches into everything host-side: the bench runs `STRIPSEQ_WHITE_CHANNEL=1`, which is **not** the library default, so RGBW is a first-class entry in the host test matrix.

## Vocabulary

Use these words, in code, comments and documents. Spelling is American.

- **sequence**: the description of an animation, made of **steps**. A step is a **fade** or a hold.
- **playhead**: the place on a sequence's timeline that shows now. A **sequencer** supplies it, and **plays** or stands still.
- **segment**: a run of pixels showing one sequencer. **`pixel_delay`** is how far each pixel **lags** the one before it, and the **stagger** is the lag across the segment.
- **start color** and **landing color**: what a finite sequence shows before its start and after its end.
- **the hold**: what `render()` returns, how long the picture stays as it is. A **control call** ends it early.
- **finished**: every pixel of a playing, finite sequence has landed. A paused sequencer is never finished.
- **background** and **overlay**: a segment, and one added after it that covers it.
- **variant**: the library built with one set of settings.
