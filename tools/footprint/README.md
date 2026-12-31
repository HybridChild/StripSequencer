# footprint

Measures the flash and RAM that the library adds to an application, and the size of each of its objects, on a bare-metal Cortex-M0 and Cortex-M4, in RGB and in RGBW.

```sh
tools/footprint/footprint.sh              # the tables, built under ./build-footprint
tools/footprint/footprint.sh --symbols    # and every symbol behind them, largest first
tools/footprint/footprint.sh > reports/footprint-<version>.md    # a report to keep
```

It needs `arm-none-eabi-gcc`, Ninja and CMake 3.24, and no board. How long a frame takes is measured by [`frame_cost`](../frame_cost/README.md).

[`reports/`](../../reports/) holds one report for each release, to compare a change against. The figures depend on the compiler as much as on the library, so compare only reports that name the same toolchain.

## What is measured

[`app.cpp`](app.cpp) uses the whole API, on inputs that the compiler cannot evaluate in advance. It is built at `-Os`, and the linker drops what is never called, as in any embedded build. What remains is the most an application pays. One that never pauses, never uses a `ColorFn` or never builds a sequence at run time pays less.

| Column | What it counts |
| --- | --- |
| Library code | The library's functions. |
| Library constants | The gamma table of 256 bytes, and the empty sequence of 20 or 24 bytes that a `Sequencer` refers to until something is loaded. |
| Library RAM | Static data of the library's own. It is 0, because all RAM the library uses is in the objects the application declares. |
| libgcc helpers | The compiler's routines for what the core has no instruction for. On a Cortex-M0 these are the 32-bit division, and the 64-bit multiplication with which the builder checks the length of a sequence. A Cortex-M4 needs none. |
| memcpy, memset | The C library's routines, which the compiler calls to copy and clear structures. |
| build() at run time | The builder, for one size of `SequenceBuilder`. Each further size used at run time costs as much again, and `build_const()` costs nothing. |

Every symbol is counted by its name, whichever object file the linker took it from. To see why a symbol is in the image, look in the linker map, `build-footprint/<core>-<configuration>/footprint.map`.
