# frame_cost

How long `Strip::render()` takes over a 60-pixel strip, in CPU cycles, on a real board. It is a Zephyr application that runs six scenarios once at boot and prints a table. No strip is driven: the buffer is written and never sent, because the transfer is the driver's cost, not the library's.

```sh
tools/frame_cost/frame_cost.sh                     # on the Nucleo-H753ZI, in RGB and in RGBW
tools/frame_cost/frame_cost.sh -b nucleo_f072rb    # on another board
```

The script builds both images, flashes each and reads its table from the console. It wants one ST-LINK attached and nothing else reading the console. [`reports/`](../../reports/) holds one report per release, to compare a change against, and the script says how to write one.

To run a single image by hand, `scripts/sample-build.sh frame_cost`, `scripts/sample-flash.sh frame_cost` and `scripts/console.sh` take it as they take a sample.

## The scenarios

| Scenario | What every pixel does |
| --- | --- |
| hold | Sits on a hold step: one step test, no blend. The floor. |
| fade | Blends partway through one linear fade, every pixel at the same point. |
| comet | A head running down the strip, with a 16 ms stagger: a few pixels fading, the rest at the end of the loop. |
| rainbow | Six linear fades spread across the whole strip, so every pixel is mid-fade, on every step. |
| longest | Every pixel in the last of eight eased fades, so the step walk is long and the blend is the most expensive one. |
| overlay | The rainbow with the comet painted over it: two segments over every pixel, so every pixel is painted twice. |

## How it measures

Each scenario renders one fixed instant 101 times, with interrupts locked around each call, and the cost of reading the counter is subtracted. The first call is reported on its own. Of the other hundred, the least and the most are reported, and the time in microseconds is the least.

The cycles are the core's own, so every flash wait state and cache miss is in them. Zephyr's timing API counts them with the DWT unit where the core has one, as a Cortex-M7 does, and with SysTick where it does not, as on a Cortex-M0. Counted both ways on the H753, the figures agree to within 1%.

The image is built at Zephyr's default `-Os`, with the caches on where there are any, as an application would be. So the figures depend on the compiler and the board as much as on the library, and each table names both.

A scenario that a change makes slower is worth a look, but keep it in proportion: at 60 frames a second, 1% of the CPU is 80,000 cycles a frame on the Cortex-M7 at 480 MHz, and 8,000 on the Cortex-M0 at 48 MHz.
