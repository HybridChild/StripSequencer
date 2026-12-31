# frame_cost

Measures how many CPU cycles `Strip::render()` takes for a strip of 60 pixels, on a real board. It needs no strip: the buffer is drawn and never sent, because sending it is the driver's cost and not the library's.

```sh
tools/frame_cost/frame_cost.sh                     # on the Nucleo-H753ZI, in RGB and in RGBW
tools/frame_cost/frame_cost.sh -b nucleo_f072rb    # on another board
```

The script builds both images, flashes each and reads its table from the console. Attach only one ST-LINK, and close anything else that reads the console. The comment at the top of [`frame_cost.sh`](frame_cost.sh) says how to write a report.

[`reports/`](../../reports/) holds one report for each release, to compare a change against. The figures depend on the compiler and the board as much as on the library, so each table names both.

To run a single image by hand, pass `frame_cost` to `scripts/sample-build.sh` and `scripts/sample-flash.sh` as if it were a sample, and read the table with `scripts/console.sh`.

## The scenarios

| Scenario | What every pixel does |
| --- | --- |
| hold | Shows a hold, with nothing to blend. This is the least a frame can cost. |
| fade | Blends in one linear fade, all pixels at the same point. |
| comet | Shows a comet, with a `pixel_delay` of 16 ms. At the moment measured, 53 pixels fade and 7 hold. |
| rainbow | Blends in one of six linear fades that are spread across the strip. |
| longest | Blends in the last of eight eased fades, so the lookup passes seven steps before it finds the right one. |
| overlay | Is drawn twice: the rainbow, and the comet over it. |

## How it is measured

Each scenario draws the same moment 101 times, with interrupts locked. The first call is reported on its own, because the caches may be cold. For the other hundred, the table has the least and the most, and the microseconds are for the least. The cost of reading the counter is subtracted.

The image is built at `-Os` with the caches on, as an application would be, and the cycles include flash wait states and cache misses. They come from the core's own cycle counter, or from SysTick on a core without one, such as a Cortex-M0. The two agree to within 1%.

To judge a difference, compare it with the time there is. At 60 frames a second, 1% of the CPU is 80,000 cycles a frame on the Cortex-M7 at 480 MHz, and 8,000 on the Cortex-M0 at 48 MHz.
