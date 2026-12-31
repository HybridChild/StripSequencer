# flame

A fire that fills the whole strip, drawn by a [`ColorFn`](../../docs/FEATURES.md#drawing-with-a-function). The usual LED fire keeps a heat for every pixel and moves it upward frame by frame. This one stores nothing: the color of a pixel comes from its height and the time.

## Build and flash

```sh
scripts/sample-build.sh flame                  # RGBW, into ./build-zephyr-flame-nucleo_h753zi
scripts/sample-flash.sh flame
scripts/console.sh                             # names each fire as it starts
```

Pass both scripts `-b nucleo_u083rc` for that board, and `--rgb` for a strip without a white channel. Any other board needs an overlay, as strip_demo's [On other hardware](../strip_demo/README.md#on-other-hardware) describes.

## The fires

Pixel 0 is the base, and the fire fills a strip of any length:

- **The flame** rises and falls with smoothed noise, from a slow draught to a fast flicker.
- **Bright knots** run up through it faster than it grows, and tongues tear off the top.
- **Embers** leave the tip at random moments, and cool as they climb.
- **The color** follows the heat, from dull red through orange to yellow. An RGBW strip adds its white LEDs where the fire is hottest.

The user button steps through six fires, each mixed from two of red, green and blue. One of the two is the dull glow at the top, and the other mixes in toward the base. The first fire, red with green, has the colors of a real one. A change of fire only changes the function that draws, so the flame keeps its shape.

## Matching the brightness

The six fires should look equally bright. That depends on how bright green and blue look beside red, which differs between strips and was set by eye on the bench's. After the sixth fire, the button therefore shows two still pictures: red on the lower half, with green and then blue on the upper half. If the halves do not look equally bright on your strip, change `kEqualLevel` in [`src/flame.cpp`](src/flame.cpp).

## Where the code lives

[`src/flame.cpp`](src/flame.cpp) is the fire. It needs nothing but the library, so you can copy it with its header into an application of your own. [`src/main.cpp`](src/main.cpp) puts the fire on the strip, with a sequencer that has nothing loaded and only keeps time. The strip, the frame loop and the button are in [`../common/bench.cpp`](../common/bench.cpp), which the other samples with a button share.
