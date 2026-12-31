# blink

The smallest complete application: one file that blinks the whole strip red. Copy it to start your own.

## Build and flash

```sh
scripts/sample-build.sh blink                  # RGBW, into ./build-zephyr-blink-nucleo_h753zi
scripts/sample-flash.sh blink
```

The strip should be red for half a second and dark for half a second. If it is not, [strip_demo](../strip_demo/README.md) finds out why, one question at a time.

Pass both scripts `-b nucleo_u083rc` for that board, and `--rgb` for a strip without a white channel. Any other board needs an overlay with a `led-strip` alias, as strip_demo's [On other hardware](../strip_demo/README.md#on-other-hardware) describes.

## Make it yours

1. Copy the folder into your own application.
2. Add the library to your `west.yml`, as the [README](../../README.md#in-a-zephyr-application) shows, and delete the `ZEPHYR_EXTRA_MODULES` line from `CMakeLists.txt`.
3. Describe your strip in an overlay under `boards/`. The ones here only include strip_demo's, so they do not work outside this repository.
4. Remove `CONFIG_STRIPSEQ_WHITE_CHANNEL` from `prj.conf`, unless your strip has a white channel.
5. Replace `kBlink` with a sequence of your own. The [recipes](../../docs/FEATURES.md#recipes) have the common effects.

The frame loop is a work item, so the rest of the application can run beside it. When a button or a message should change the animation, make the change in another work item, and then schedule `frame_work` to run at once. [FEATURES.md](../../docs/FEATURES.md#on-zephyr) shows how.
