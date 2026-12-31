# strip_demo

The library on real hardware under Zephyr, and a check of that hardware in six stages. The library leaves out everything platform-shaped, and [`src/main.cpp`](src/main.cpp) is that missing half: the frame loop on a `k_work_delayable`, `k_uptime_get()` sampled once per frame, and the hold turned into a reschedule. The channel permute and the strip update are the Zephyr module's, in [`<stripseq/zephyr/led_strip.h>`](../../zephyr/include/stripseq/zephyr/led_strip.h), which the [showcase](../showcase/README.md) uses too.

## The bench

A Nucleo-H753ZI driving 11 ILPL-K501 pixels — SK6812-class RGBW, green-red-blue-white on the wire — from I2S3, data out on PD6, through `worldsemi,ws2812-i2s`. Everything board-specific is in [`boards/nucleo_h753zi.overlay`](boards/nucleo_h753zi.overlay), and each value there carries its reason: the nibble timing, the DMA controllers the I2S binding needs and the board leaves off, and the `color-mapping` the RGBW path reads to build its permute.

## Build, flash, watch

```sh
scripts/sample-build.sh        # RGBW on the bench board, into ./build-zephyr-strip_demo-nucleo_h753zi
scripts/sample-flash.sh
scripts/console.sh             # 115200 8N1 on the ST-LINK port
```

The scripts expect a Zephyr workspace at `~/zephyr-workspace`, or wherever `ZEPHYR_WORKSPACE` points. For the bench board, Zephyr v4.5.0 will do. The [other boards](#on-other-hardware) need more for an RGBW strip. The sample names this repository in `ZEPHYR_EXTRA_MODULES`, so the workspace's `west.yml` never has to know about it.

`scripts/sample-build.sh --rgb` builds the same sample with `CONFIG_STRIPSEQ_WHITE_CHANNEL=n`, which takes the other adapter path: `led_strip_update_rgb()` on the buffer as it stands instead of a permute and `led_strip_update_channels()`. On this strip it runs with the white die dark, which is the driver's documented behavior rather than a fault. CI builds both.

## The stages

The user button advances. Each stage names itself on the console when it starts, and prints how many frames it rendered, and over how long, when it ends. They run cheapest signal first, so a failure is localized by the first stage that shows it.

| Stage | What it proves | What a failure looks like |
| --- | --- | --- |
| Solid red | Wiring, power, timing, and that the permute puts red where the chip expects it | Nothing lit: wiring, DMA or the driver failed to start — check the console for `not ready`. Green instead of red: `color-mapping` is RGB-first where the chip is GRB, or the reverse. Random colors: the nibble timing. |
| White die only | That the white channel reaches the hardware at all | Dark strip on an RGBW build. Nothing else distinguishes a working `update_channels()` path from `update_rgb()`'s silent zero, which is why this stage exists. Absent from an `--rgb` build. |
| Blink | The frame loop and the hold path: red and black, 500 ms each | Flicker or a stuck color: the reschedule is not honoring the hold. Much more than one frame per 500 ms, plus the first, says the same. |
| Comet | The stagger and its sign: a white head running from pixel 0 to the far end, trailing a fade | Running the wrong way: the sign of `pixel_delay`. All pixels together: the delay never reached the segment. Some pixel is always mid-fade, so the hold is always 0: about one frame per 17 ms, the 16 ms frame period plus the 0.83 ms the driver sleeps while each transfer drains. |
| Rainbow | HSV, and the seam on a ring | A visible step between the last pixel and the first, or a hue jump anywhere else. The same rate as the comet, for the same reason. |
| Static gradient | That a frozen picture costs nothing | Leaving it should print `1 frames`. More means the hold fold returned 0 where it should have returned `hold_forever` and the workqueue is spinning. |

Solid red and the white die are seeked rather than played, so they are static too and also print `1 frames` when left. The stages wrap, so pressing again after the gradient starts over at red.

The sample runs at a brightness of 64 of 255. Brightness is applied before gamma, so that is about 3% of the light. The stages prove wiring, timing and code paths, not light output, and eleven RGBW pixels at full white draw more than a USB-powered bench should be asked for.

## On other hardware

Three more boards have an overlay, named with `-b`, as in `scripts/sample-build.sh -b nucleo_u083rc`. They drive the same strip over SPI, with data out on PB5 (Arduino D4). PB3 (D3) carries the SPI clock, so leave it unconnected.

| Board | Zephyr for RGBW | [Patch](../../zephyr/patches.yml) |
| --- | --- | --- |
| Nucleo-U083RC | `main` | Needed |
| Nucleo-F072RB | `main` | Needed |
| Nucleo-F401RE | `main` | Not needed |

- **On Zephyr v4.5.0 an RGBW build leaves the strip dark on these three.** The `ws2812-spi` driver has no `led_strip_update_channels()` there, and `update()` returns `-ENOSYS`. Build against Zephyr's `main`, or with `--rgb`, which works on both and leaves the white LEDs dark.
- **Without the patch, the first pixel is always a little green** on the two boards that need it. [`zephyr/patches.yml`](../../zephyr/patches.yml) says how to apply it.

For any other board, write an overlay. The application reads three things from the devicetree: a `led-strip` alias naming any `led_strip` driver, that node's `chain-length` for the pixel count, and an `sw0` alias for the button, which most development boards already define. An RGBW build also reads the node's `color-mapping` to build its permute. Add an overlay under `boards/` that provides them and build with `scripts/sample-build.sh -b <your board>`, adding `--rgb` for a strip without a white channel.
