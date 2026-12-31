# strip_demo

The library on real hardware under Zephyr, and a check of that hardware in six stages. Use it to bring up a new board or strip. To start an application of your own, copy [blink](../blink/README.md) instead, which is all in one file.

## The bench

A Nucleo-H753ZI drives 11 ILPL-K501 pixels from I2S3, with data out on PD6, through Zephyr's `worldsemi,ws2812-i2s` driver. The pixels are RGBW, of the same type as the SK6812, and take green first, then red, blue and white. [`boards/nucleo_h753zi.overlay`](boards/nucleo_h753zi.overlay) has everything that is specific to this board, with the reason for each value.

## Build and flash

```sh
scripts/sample-build.sh        # RGBW on the bench board, into ./build-zephyr-strip_demo-nucleo_h753zi
scripts/sample-flash.sh
scripts/console.sh             # 115200 8N1 on the ST-LINK port
```

The scripts expect a Zephyr workspace at `~/zephyr-workspace`, or wherever `ZEPHYR_WORKSPACE` points. The workspace's `west.yml` does not have to list this repository, because the sample names it in `ZEPHYR_EXTRA_MODULES`. For the bench board, Zephyr v4.5.0 will do. The [other boards](#on-other-hardware) need more for an RGBW strip.

Pass both scripts `--rgb` for a strip without a white channel. The buffer then goes to the driver through `led_strip_update_rgb()`, where an RGBW build puts the bytes in the chip's order and calls `led_strip_update_channels()`. An `--rgb` build also runs on an RGBW strip, and leaves its white LEDs dark.

## The stages

The user button steps through the stages. Each one checks something that the ones before it do not, so the first that looks wrong says where to look. The console names each stage when it starts, and when it ends says how many frames it drew and over how long.

| Stage | What it checks | What a failure looks like |
| --- | --- | --- |
| Solid red | Wiring, power, timing, and the order of the colors | Nothing lit: the wiring, the DMA or the driver. Look for `not ready` on the console. Green instead of red: `color-mapping` has red first where the chip takes green first, or the reverse. Random colors: the timing of the bits. |
| White die only | That white reaches the strip, through `led_strip_update_channels()` | A dark strip. No other stage would show it, since none of them uses white. An `--rgb` build does not have this stage. |
| Blink | The frame loop and the hold: red and black, 500 ms each | Flicker, a color that stays, or many more frames than one for each 500 ms: the loop does not sleep for the hold. |
| Comet | The `pixel_delay` and its direction: a white head runs from pixel 0 to the far end, with a fading tail | Running the wrong way: the sign of the delay. All pixels together: the delay never reached the segment. |
| Rainbow | The hues, and the seam on a ring | A visible step between the last pixel and the first, or a jump in hue anywhere else. |
| Static gradient | That a picture that stands still costs nothing | More than `1 frames` when you leave it: `render()` returned 0 where it should have returned `hold_forever`, and the loop never stopped. |

- Solid red and the white stage stand still too, so they also print `1 frames`.
- In the comet and the rainbow something is always fading, so they draw about one frame every 17 ms. That is the frame period of 16 ms, and 0.83 ms in which the driver waits for the transfer.
- After the gradient, the button starts over at red.

The sample runs at a brightness of 64 of 255, which is about 3% of the light, because the bench is powered over USB. That is enough to judge every stage by.

The stages are in [`src/main.cpp`](src/main.cpp). The strip, the frame loop and the button are in [`../common/bench.cpp`](../common/bench.cpp), which [showcase](../showcase/README.md) and [flame](../flame/README.md) share.

## On other hardware

Three more boards have an overlay. Name one with `-b`, as in `scripts/sample-build.sh -b nucleo_u083rc`. They drive the same strip, but not all from the same pin. On the two that use SPI, PB3 (Arduino D3) carries the clock, so leave it unconnected.

| Board | Data out | Driven by | Zephyr for RGBW | [Patch](../../zephyr/patches.yml) |
| --- | --- | --- | --- | --- |
| Nucleo-U083RC | PA9 (Arduino D8) | UART | `main` | Not needed |
| Nucleo-F072RB | PB5 (Arduino D4) | SPI | `main` | On v4.5.0 |
| Nucleo-F401RE | PB5 (Arduino D4) | SPI | `main` | Not needed |

- **On Zephyr v4.5.0 an RGBW build leaves the strip dark on these three.** The `ws2812-spi` and `ws2812-uart` drivers have no `led_strip_update_channels()` there, and `update()` returns `-ENOSYS`. Build against Zephyr's `main`, or with `--rgb`, which works on both and leaves the white LEDs dark.
- **On Zephyr v4.5.0 the Nucleo-F072RB's first pixel is always a little green** unless you apply the patch. [`zephyr/patches.yml`](../../zephyr/patches.yml) says how. Zephyr's `main` has the fix, and the patch does not apply there.
- **The Nucleo-U083RC is flashed with pyocd**, which has to learn the chip once on each computer: `pyocd pack install stm32u083rctx`.

For any other board, add an overlay under `boards/` that provides:

- a `led-strip` alias for the strip's node, which can use any `led_strip` driver
- `chain-length` on that node, the number of pixels
- `color-mapping` on that node, the order in which the chip takes its colors
- an `sw0` alias for the button, which most development boards already define

Then build with `scripts/sample-build.sh -b <your board>`, adding `--rgb` for a strip without a white channel. `scripts/sample-flash.sh` only knows the H753ZI, the U083RC and the F072RB. For the F401RE or a board of your own, run `west flash -d <build tree>` in the Zephyr workspace.
