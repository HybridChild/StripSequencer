# showcase

What the library can make a strip do: eleven animations, one for each press of the user button. Each shows one idea from the library. To check that a board and a strip work, use [strip_demo](../strip_demo/README.md) instead.

## Build and flash

```sh
scripts/sample-build.sh showcase               # RGBW, into ./build-zephyr-showcase-nucleo_h753zi
scripts/sample-flash.sh showcase
scripts/console.sh                             # names each animation as it starts
```

Pass both scripts `-b nucleo_u083rc` for that board, and `--rgb` for a strip without a white channel. Any other board needs an overlay, as strip_demo's [On other hardware](../strip_demo/README.md#on-other-hardware) describes.

## The animations

| Animation | What it shows |
| --- | --- |
| Blink | One sequence on the whole strip: red and black, 500 ms each. |
| Breathe | Eased fades: white, in and out. |
| Comet | A `pixel_delay`. Each pixel is 24 ms behind the one before it, so a white head runs down the strip with a fading tail. |
| Rainbow | A `spread()`. The whole color wheel fits the strip, and turns. |
| Static gradient | A sequence that is loaded and never played. The rainbow stands still, and is drawn only once. |
| Wipe | A finite sequence. Green sweeps in, and black sweeps it out again. Then both come from the far end, under a negative `pixel_delay`, and the strip stays dark for two seconds. |
| Progress bar | A playhead that the application sets. The bar fills over three seconds and stays full for two. The pixel at its end fades in, so it moves smoothly. |
| Two halves | Two sequencers side by side: breathing on the left, the rainbow on the right. |
| Converging | One sequencer on two segments with opposite delays. A comet runs from each end to the middle. |
| Twinkle | A `ColorFn`. Every pixel sparks about twice a second, at random moments, and the picture never repeats. The simpler [twinkle in FEATURES.md](../../docs/FEATURES.md#twinkle) repeats every two seconds. |
| Alert | An overlay. Every seven seconds, five red flashes cover the 3rd to the 6th pixel, over a slow blue breathe. |

On a strip with an odd number of pixels, the right half has one more than the left.

The sample runs at a brightness of 74 of 255, which is about 5% of the light, because the bench is powered over USB. `kBrightness` in [`src/animation.h`](src/animation.h) sets it.

## Where the code lives

[`src/animations.cpp`](src/animations.cpp) has the sequences, and one `show` function for each row of the table. The `ColorFn` of the twinkle is in [`src/twinkle.cpp`](src/twinkle.cpp).

[`src/main.cpp`](src/main.cpp) steps from one animation to the next, and removes the alert when it has finished. The wipe, the progress bar and the alert change on a schedule of their own, so it also runs a tick beside the frame loop: a work item that makes the change and then renders at once. The strip, the frame loop and the button are in [`../common/bench.cpp`](../common/bench.cpp), which the other samples with a button share.
