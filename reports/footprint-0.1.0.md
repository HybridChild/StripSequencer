# Footprint

What the library costs on a bare-metal Cortex-M. [`tools/footprint/`](../tools/footprint/README.md) wrote this and says what each column counts.

**Toolchain:** arm-none-eabi-g++ (Arm GNU Toolchain 16.2.Rel1 (Build arm-16.56)) 16.2.1 20261201, at `-Os`

## Objects, in bytes, at the default capacities

| Build | Sequence | Sequencer | Segment | Strip |
| --- | --: | --: | --: | --: |
| RGB | 116 | 24 | 20 | 92 |
| RGBW | 152 | 24 | 20 | 92 |

## Flash and RAM, in bytes

Library code and constants are flash; library RAM is static data of the library's own, outside any object the application declares. The libgcc helpers are those reached from the library or from build().

| Core | Configuration | Library code | Library constants | Library RAM | libgcc helpers | memcpy, memset | build() at run time |
| --- | --- | --: | --: | --: | --: | --: | --: |
| cortex-m0 | default | 1574 | 372 | 0 | 294 | 34 | 192 |
| cortex-m0 | nogamma | 1560 | 116 | 0 | 294 | 34 | 192 |
| cortex-m0 | rgbw | 1582 | 408 | 0 | 294 | 34 | 212 |
| cortex-m0 | rgbw_nogamma | 1568 | 152 | 0 | 294 | 34 | 212 |
| cortex-m4 | default | 1478 | 372 | 0 | 0 | 44 | 192 |
| cortex-m4 | nogamma | 1464 | 116 | 0 | 0 | 44 | 192 |
| cortex-m4 | rgbw | 1506 | 408 | 0 | 0 | 44 | 200 |
| cortex-m4 | rgbw_nogamma | 1492 | 152 | 0 | 0 | 44 | 200 |

