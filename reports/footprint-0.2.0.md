# Footprint

What the library costs on a bare-metal Cortex-M. [`tools/footprint/`](../tools/footprint/README.md) wrote this and says what each column counts.

**Toolchain:** arm-none-eabi-g++ (Arm GNU Toolchain 16.2.Rel1 (Build arm-16.56)) 16.2.1 20261201, at `-Os`

## Objects, in bytes, at the default configuration

| Build | Sequence of two steps | Sequencer | Segment | Strip |
| --- | --: | --: | --: | --: |
| RGB | 44 | 24 | 16 | 76 |
| RGBW | 56 | 24 | 16 | 76 |

## Flash and RAM, in bytes

Library code and constants are flash; library RAM is static data of the library's own, outside any object the application declares. The libgcc helpers are those reached from the library or from build().

| Core | Configuration | Library code | Library constants | Library RAM | libgcc helpers | memcpy, memset | build() at run time |
| --- | --- | --: | --: | --: | --: | --: | --: |
| cortex-m0 | default | 1434 | 276 | 0 | 294 | 34 | 188 |
| cortex-m0 | rgbw | 1450 | 280 | 0 | 294 | 34 | 196 |
| cortex-m4 | default | 1410 | 276 | 0 | 0 | 16 | 208 |
| cortex-m4 | rgbw | 1416 | 280 | 0 | 0 | 16 | 216 |

