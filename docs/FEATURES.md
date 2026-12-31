# Features

## Sequences, sequencers, segments and strips

A `Sequence` describes an animation: a list of steps, each a color, a duration and a way of getting there, and whether the list repeats. Given a playhead in milliseconds, it says what color is there and how long that color holds. It holds no state, touches no hardware, and a sequence known at compile time sits whole in flash.

A `Sequencer` owns a playhead and the one bit of state around it: whether the playhead follows the clock or stands still. It refers to the sequence it has loaded rather than copying it.

A `Segment` is a run of pixels driven by one sequencer, with a `pixel_delay` that makes each pixel look a fixed distance behind its neighbour on the same timeline. It is the only part of the library that knows pixels exist.

A `Strip` holds a list of segments and renders them into a pixel buffer you own, applying brightness and gamma on the way, and returns how long until anything on it changes.

[DESIGN.md](DESIGN.md) explains why the pieces are shaped this way, and [COOKBOOK.md](COOKBOOK.md) puts them together into complete recipes. The examples below assume the cookbook's setup — a `buffer`, a `Sequencer seq` and a `Strip strip` at file scope, `kPixels` pixels long — and a `now()` that returns the platform's clock as `int64_t` milliseconds.

## Table of Contents

- [Building a sequence](#building-a-sequence)
- [Colors](#colors)
- [Driving a sequencer](#driving-a-sequencer)
- [The clock](#the-clock)
- [Segments and `pixel_delay`](#segments-and-pixel_delay)
- [Drawing with a function: `ColorFn`](#drawing-with-a-function-colorfn)
- [The strip and its segment list](#the-strip-and-its-segment-list)
- [Rendering and the hold](#rendering-and-the-hold)
- [Brightness and gamma](#brightness-and-gamma)
- [The pixel buffer](#the-pixel-buffer)
- [Asking a sequence directly](#asking-a-sequence-directly)

## Building a sequence

`SequenceBuilder<N>` is the only way to put steps into a sequence, and `N` is how many it has room for. Every call returns the builder, so a sequence reads as one expression.

```cpp
static constexpr auto kTraffic = SequenceBuilder<3>{}
    .hold(colors::green, 4000)
    .fade_to(Color::rgb8(255, 160, 0), 500)
    .hold(colors::red, 4000)
    .build_const();
```

What comes out is a `SequenceBuf<3>`, the storage for those three steps and nothing more: 20 bytes plus 12 for each step, or 24 plus 16 with the white channel. Declare it `auto`, and pass it wherever a `Sequence` is asked for. A `Sequence` is a reference to a sequence of any size, two pointers wide, so a function of yours that takes one takes it by value:

```cpp
void show(Sequence s) {
    seq.load(s);
    seq.play(now());
}
```

The `SequenceBuf` has to outlive every `Sequence` made from it, and one that would not, `constexpr Sequence s = ….build_const();` for instance, does not compile.

### Steps and transitions

`fade_to(color, ms, transition)` adds a step that arrives at `color` by the end of `ms`, starting from wherever the previous step ended. `hold(color, ms)` adds one that jumps to `color` at its start and stays there. The transition is the curve the fade follows, `Transition::Linear` unless you name another:

| Transition | Over the step |
| --- | --- |
| `Linear` | Blends evenly from the previous color. |
| `EaseIn` | Starts slowly and accelerates: *t*². |
| `EaseOut` | Starts quickly and decelerates: 1 − (1 − *t*)². |
| `EaseInOut` | Slow at both ends: `EaseIn` for the first half and `EaseOut` for the second, each at double speed. |

All four are integer arithmetic on a 16-bit fraction, exact at both ends and monotonic, so a slow breathe never ticks at a step boundary. The blend covers every channel, white included.

### Instant steps

A `hold` may last 0 ms. It occupies no time, but its color is what the next step fades from, which makes it a waypoint:

```cpp
static constexpr auto kFlash = SequenceBuilder<2>{}
    .hold(colors::rgbwhite, 0)          // jump to white...
    .fade_to(colors::black, 1000)       // ...and fade from it, every loop
    .build_const();
```

A fade of 0 ms has nothing to fade over, and the builder rejects it.

### Endless or repeated

A sequence is endless unless told otherwise, and an endless sequence is a ring: its timeline has no start and no end, and any playhead, negative ones included, wraps into the loop. `repeat(n)` makes it finite, `n` passes long.

```cpp
static constexpr auto kThreeFlashes = SequenceBuilder<2>{}
    .hold(colors::red, 120)
    .hold(colors::black, 120)
    .repeat(3)
    .build_const();
```

### Start and landing colors

A finite sequence is a line, and both ends have a color. `start_color` is what a playhead before 0 shows: the animation has not reached it yet. `landing_color` is what a playhead past the end shows: the animation has passed it by. Left unset, the start color is black and the landing color is the last step's color, so a finite sequence holds where it finished rather than blanking.

```cpp
static constexpr auto kWipe = SequenceBuilder<1>{}
    .start_color(colors::black)
    .fade_to(colors::green, 200)
    .landing_color(colors::green)
    .repeat(1)
    .build_const();
```

The first pass fades from the start color, and every later pass from the last step's color. Staggered across a segment, the two ends are what make a [wipe](COOKBOOK.md#the-recipes) and a [progress bar](COOKBOOK.md#the-recipes): pixels ahead of the wavefront are before the start, pixels behind it are past the end.

An endless sequence has neither color, and the builder rejects both: it never lands, and its negative playheads wrap rather than falling off the start.

### Compile time or run time

`build_const()` checks the sequence while compiling. It is `consteval`, so a sequence that breaks a rule does not compile, and the error names the rule. From gcc:

```text
error: call to non-'constexpr' function 'void stripseq::rgb_4_segments::invalid_sequence::sequence_has_a_zero_duration_fade()'
```

`build(out)` checks the same rules at run time and returns an `Error`, for sequences assembled from user input. It writes `out` only on success, so a rejected rebuild leaves the previous sequence intact.

```cpp
static SequenceBuf<2> user_pulse;   // outlives every sequencer that loads it

bool set_pulse(Color c, uint32_t ms) {
    return SequenceBuilder<2>{}
        .fade_to(c, ms)
        .fade_to(colors::black, ms)
        .build(user_pulse) == Error::None;
}
```

The builder and what it writes to have the same capacity. When the number of steps is only known at run time, choose the most you will accept: a `SequenceBuf<16>` holds a sequence of any length up to sixteen, and costs the RAM for all of them. The builder's code is compiled once for each capacity used at run time, about 200 bytes, so sequences built from input are cheapest sharing one.

Which to call depends on where the values come from: `build_const()` compiles wherever the whole expression is constant, inside an ordinary function included, and stops compiling the moment a color or duration comes from a variable.

| `Error` | Rule |
| --- | --- |
| `NoSteps` | A sequence needs at least one step. |
| `TooManySteps` | No more steps than the builder has room for. |
| `ZeroDurationFade` | A fade needs some time to fade over; only a `hold` may last 0 ms. |
| `ZeroRepeatCount` | `repeat(0)` is not a way to say forever; leaving `repeat()` out is. |
| `LandingColorOnEndless` | An endless sequence never lands. |
| `StartColorOnEndless` | An endless sequence's negative playheads wrap, so nothing is before it. |
| `TooLong` | At most 2^29 ms, about 6.2 days, in total, or per loop if endless. |
| `ZeroLengthLoop` | An endless loop needs some length to wrap by. |

The error is sticky: once a call has failed, the rest do nothing and `build()` reports the first failure, so a step past the capacity neither overwrites the last one nor vanishes silently.

## Colors

A `Color` is red, green and blue at sixteen bits each, plus white when the build has [`STRIPSEQ_WHITE_CHANNEL`](../README.md#configuration). Sixteen bits are for blending: a long fade between two dim colors keeps its smoothness, and the precision is spent only at the conversion to the 8-bit buffer.

```cpp
constexpr Color amber = Color::rgb8(255, 160, 0);           // 8-bit; 255 maps to exactly 65535
constexpr Color deep  = Color::rgb(0, 0, 20000);            // 16-bit
constexpr Color teal  = Color::hsv(0x7000, 255, 200);       // hue, saturation, value
constexpr Color blend = Color::lerp(amber, deep, 32768);    // halfway; 0 = amber, 65535 = deep
```

Every factory is `constexpr`, so a palette is built at compile time and lives in flash. They are also the only way to make one, apart from `Color{}`, which is black. `Color{255, 0, 0}` does not compile: it reads as full red, and at sixteen bits a channel it would show black.

### HSV

`Color::hsv(hue, sat, val)` takes a hue across the whole `uint16_t` range, so stepping around the wheel is plain addition and wraps for free, and saturation and value as `0..255`. It is integer arithmetic throughout, and leaves white at 0.

### The palette

| Constant | Value |
| --- | --- |
| `colors::black` | all channels 0 |
| `colors::red` | red at full scale |
| `colors::green` | green at full scale |
| `colors::blue` | blue at full scale |
| `colors::rgbwhite` | red, green and blue at full scale, white at 0 |

### The white channel

An RGBW build adds `Color::rgbw(r, g, b, w)`, and white then behaves exactly like the other three channels: a step sets it, and every transition blends it. The library never derives white from red, green and blue, because the white emitter's color depends on the strip, so any extraction is a policy to tune against real hardware rather than a calculation. Nothing in the palette names the white emitter; write `Color::rgbw(0, 0, 0, 65535)` where it is used. An RGB strip in an RGBW build simply leaves white at 0.

## Driving a sequencer

A sequencer has four control calls, each of which stores a number or two and returns:

```cpp
seq.load(kBlink);        // refer to kBlink; playhead 0, not playing
seq.play(now());         // the playhead follows the clock from where it stands
seq.pause(now());        // it stops, and keeps its value
seq.seek(250);           // it is set directly, and stands still until play()
```

There is no state machine to get wrong, and so no call that can fail: playing or not playing is the only state, and every call is valid in both. `play()` while playing and `pause()` while paused change nothing. The usual verbs are one call or two:

| To | Call |
| --- | --- |
| Start from the top | `seek(0)`, then `play(now())` |
| Stop, showing the first frame | `seek(0)` |
| Resume | `play(now())` |
| Restart a different sequence | `load(other)`, then `play(now())` |
| Unload | `load(no_sequence)` |

`load()` refers to the sequence rather than copying it, so the sequence must outlive the sequencer's use of it, and a temporary will not compile. A sequence rebuilt with `build()` while it is loaded shows on the next render, with the playhead where it was.

### Pause and resume

Pausing stores the exact position, and playing again puts the clock origin wherever makes the position carry on from it, so a pause of any length costs nothing and the animation picks up exactly where it stood. The [cookbook](COOKBOOK.md#play-pause-and-seek) works an example through call by call.

### Seeking as an input

A sequencer that is never played turns its playhead into a value the application sets. Seeked to 0 under a rainbow's stagger, it is a [static gradient](COOKBOOK.md#the-recipes); seeked to a value under a finite fade, it is a [progress bar](COOKBOOK.md#the-recipes), with a part-lit pixel at the edge for free.

### Querying

`playing()` says whether the playhead follows the clock, `sequence()` returns the loaded sequence, and `playhead(now)` returns where it stands. For an endless sequence that is the position within the loop; for a finite one it is the position itself, clamped to 2^30 ms either side of 0, far past both ends, so a seeked value reads back exactly.

### Sharing

Any number of segments may point at one sequencer, across one strip or several, and they then run in lockstep. A sequencer does not know which segments read it.

Pass a sequencer to a function by reference. It cannot be copied, because a segment refers to the original, so playing a copy would change nothing on the strip.

## The clock

Every call that takes a time takes `int64_t` milliseconds, which does not wrap in any span a device runs for. Under Zephyr that is `k_uptime_get()`. A bare-metal platform with a 32-bit tick extends it once, in application code; the [cookbook](COOKBOOK.md#the-clock) has a ten-line `Clock64`.

Passing a 32-bit reading straight in is a compile error rather than a bug seven weeks later:

```cpp
seq.play(k_uptime_get_32());   // does not compile: the overload is deleted
```

Widening a `uint32_t` to `int64_t` loses nothing, so it converts silently and no warning fires, but it keeps the 49.7-day wrap as a jump of 2^32 ms backwards. Every function taking `now_ms` has a deleted overload for unsigned types of 32 bits or fewer, and an `int` literal such as `play(1000)` still compiles.

Read the clock once per frame and pass the same reading to every call in it. Nothing in the library reads a clock of its own.

## Segments and `pixel_delay`

A segment covers `count` pixels from `first`, driven by a sequencer:

```cpp
Segment s(0, kPixels, seq);
s.set_pixel_delay(16);       // each pixel 16 ms behind the one before it
strip.add(s);
```

Pixel *i* of the segment looks at the sequencer's playhead minus *i* × `pixel_delay`. That one expression, with different numbers, is most of the library's vocabulary:

| `pixel_delay` | Sequencer | What you see |
| --- | --- | --- |
| `0`, the default | playing | The whole segment as one LED: blink, fade, breathe. |
| tens of ms | playing | A wave rolling down the strip: chase, comet, travelling pulse. |
| loop ÷ pixel count | playing | The whole animation spread across the segment, rotating: a rainbow cycle. |
| loop ÷ pixel count | not playing | The same spread, frozen: a static gradient. |
| negative | either | The mirror image: the last pixel leads, and the same effects run the other way. |

A negative delay counts from the other end: the last pixel looks at the sequencer's playhead, and pixel 0 is the furthest behind. A wipe at −30 ms is the wipe at 30 ms seen in a mirror, in every frame, and takes just as long to finish. Two halves of a strip with opposite delays are therefore a reflection of each other.

### Speed or fit

`set_pixel_delay(ms)` sets a speed: a comet at 16 ms per pixel travels at the same rate on any length of strip. To fit an animation to the segment instead, whatever its length, give `spread()` the time the whole segment should cover:

```cpp
s.spread(3000);   // the 3000 ms loop across the whole segment
```

Each pixel gets an equal share of it as its delay, kept to a fraction of a millisecond, so a division that does not come out even leaves no visible seam where a ring joins up. `spread(-3000)` is the mirror image. Both calls set the same delay, so the later one counts.

A pixel can lag by at most about 2.3 hours, and both calls clamp a delay that would take the furthest one beyond that.

## Drawing with a function: `ColorFn`

A segment shows the sequence its sequencer is playing. Give it a function with `set_color_fn()` and it asks that for each pixel's color instead, while the rest of the machinery — segments, stagger, overlap, brightness, gamma and the hold — keeps working. `nullptr` goes back to the sequence.

```cpp
using ColorFn = Sample (*)(int32_t playhead_ms, uint16_t index, uint16_t count);
```

It receives the pixel's own playhead, after the stagger, the pixel's index within the segment and the segment's pixel count, so a segment behaves the same wherever it sits. It returns a `Sample`: the color, and how long it holds. A coloured [progress bar](COOKBOOK.md#the-recipes) uses both: the playhead says how lit a pixel is, across the bar's 10 ms stagger, and the index picks its color, green at one end and red at the other:

```cpp
static Sample meter_scale(int32_t playhead_ms, uint16_t index, uint16_t count) {
    const int32_t lit = playhead_ms < 0 ? 0 : playhead_ms > 10 ? 10 : playhead_ms;
    const auto t = static_cast<uint16_t>(index * 65535u / (count > 1 ? count - 1u : 1u));
    const Color c = Color::lerp(colors::green, colors::red, t);
    return {Color::lerp(colors::black, c, static_cast<uint16_t>(lit * 65535 / 10)), hold_forever};
}

s.set_color_fn(meter_scale);   // on the progress bar's segment
```

`hold_forever` is true here only because the bar's sequencer is never played: the bar moves when the application seeks, which is a control call.

The hold is a contract rather than a hint. A caller that sleeps on the answer will not render again before the smallest hold expires, so a function that changes every frame returns 0, one that holds a color for a while says how long, and one that never changes again returns `hold_forever`. Report it honestly and a segment driven by your function sleeps exactly as long as one driven by a step list.

A playhead can be negative, or past the end of whatever the function has in mind, since each pixel's playhead is the sequencer's less its stagger.

A function that draws from time alone needs no sequence at all. The playhead of a sequencer with nothing loaded runs like any other, so `play()` is enough, and the function receives the milliseconds since:

```cpp
// A new random eighth of the pixels, every 128 ms.
static Sample sparkle(int32_t playhead_ms, uint16_t index, uint16_t /*count*/) {
    const auto t = static_cast<uint32_t>(playhead_ms);
    const bool lit = hash(hash(index) + t / 128) % 8 == 0;
    return {lit ? colors::rgbwhite : colors::black, 128 - t % 128};
}

seq.load(no_sequence);        // only if something was loaded before
seq.play(now());

Segment s(0, kPixels, seq);
s.set_color_fn(sparkle);
strip.add(s);
```

That playhead comes back to 0 every 2^29 ms, about 6.2 days, and a pattern drawn from it may jump once when it does.

A `ColorFn` receives no settings of its own. One that needs some, such as a hash seeded per device, reads them from a variable at file scope.

### Moving a pixel on the timeline

`Sequence::at()` answers for any playhead, so a function can also ask a sequence about a different one from the one it was given. That is how each pixel gets a moment of its own, as in [Twinkle](COOKBOOK.md#the-recipes):

```cpp
static Sample scattered(int32_t playhead_ms, uint16_t index, uint16_t /*count*/) {
    return kTwinkle.at(playhead_ms - static_cast<int32_t>(hash(index) % 1980));
}
```

Returning the whole `Sample` passes the hold on as well. The function names the sequence it asks, so loading another one into the sequencer does not change what it draws.

### Helpers for a `ColorFn`

Three pieces of the library's own arithmetic are public because a `ColorFn` keeps needing them, and the obvious version of each is subtly wrong:

```cpp
uint32_t h = hash(index);                              // pseudo-random, from the pixel alone
uint16_t level = lerp(dim, bright, t);                 // Color::lerp for one 16-bit value
uint16_t eased = ease(Transition::EaseInOut, t);       // the curve a fade follows
```

`hash` is the only randomness a `ColorFn` has, since it may not keep state: hash the index for a fixed scatter, or the index and a slot of time for something that changes. Its bits are all equally mixed, so `hash(i) % span` scatters evenly — which a multiplicative hash such as `i * 2654435761` reduced the same way does not, and a twinkle built on one fires as a chase. `lerp` and `ease` are exact at both ends, monotonic, and free of the 32-bit division a Cortex-M0 makes a library call of; `ease` is exactly what `at()` applies, so a value eased by hand moves like a fade.

## The strip and its segment list

A strip is built over your buffer, and works out the pixel count from it:

```cpp
static uint8_t buffer[kPixels * Strip::bytes_per_pixel];
constinit static Strip strip(buffer);
```

`constinit` at file scope means no constructor runs before `main()`. A buffer whose size is not a whole number of pixels, usually an RGB-sized buffer in an RGBW build, does not compile. Neither does copying a strip, since a segment added to the copy would be missing from the original: pass one by reference.

### Adding and removing

`add(segment)` copies the segment onto the end of the list, and returns `false` if the list is full. Up to `STRIPSEQ_MAX_SEGMENTS` segments, four by default, fit on one strip. A segment that runs past the end of the strip is clipped to it.

A segment on the strip is known by the sequencer that drives it, which your code already has a name for. `remove(seq)` takes out every segment `seq` drives and leaves the rest in order; if there are none, it does nothing. `remove_all()` takes out every segment, which is how an application switching animations starts the next one from an empty list; the brightness stays as it was.

The list is paint order. Later segments paint over earlier ones wherever they overlap, opaquely, so the usual arrangement is a background across the whole strip first and smaller or temporary segments after it. The [alert recipe](COOKBOOK.md#the-recipes) paints three red flashes over a running breathe, and when the flashes are removed the breathe is still there, exactly where it would have been.

### Finishing

`finished(seq, now)` is true when `seq` is playing a finite sequence and no pixel it drives on this strip will change again. That comes a full stagger after the sequencer's own playhead reaches the end, since the last pixel is (count − 1) × `pixel_delay` behind it. In the frame loop, just before `render()`, it is how a temporary overlay goes away by itself:

```cpp
if (strip.finished(alert_seq, now()))
    strip.remove(alert_seq);
```

The strip never removes a finished segment on its own, because the segment still paints its landing color and a wipe depends on that. So make this check for each overlay that should go, and leave out what should stay: the alert can end over a wipe that has landed, and the wipe is still there.

A sequencer that is paused, never played, or playing an endless sequence is never finished, however still its pixels hold, and nor is one that drives nothing on the strip.

### Changing a segment

To move or resize a segment, or give it another stagger or function, take it out and add the one you want instead:

```cpp
strip.remove(seq);
strip.add(Segment(0, kPixels / 2, seq));
```

A segment holds no animation state, so replacing one costs nothing and the animation carries on where it was. The new segment starts from the defaults, so set a stagger or a function on it again before adding it. It also goes on top, so if there were overlays, remove them too and add them again after it.

## Rendering and the hold

`render(now)` clears the buffer, paints every segment at `now`, and returns when to come back:

| Return | Meaning | The frame loop |
| --- | --- | --- |
| `0` | Something is mid-fade. | Render again at your frame rate. |
| *n* | Nothing changes for exactly *n* ms. | Sleep *n* ms. |
| `hold_forever` | Nothing will change until your code changes something. | Don't reschedule until a control call changes something. |

The answer is the smallest hold across every pixel of every segment, worked out from the same lookups that painted them, so it is exact rather than estimated. A blink reports the time to its next edge, a wipe whose pixels fade one after another the time until the next starts moving, a paused gradient `hold_forever`. A device holding a steady status color wakes when the color is due to change, not sixty times a second.

Rendering is a pure function of the segments and `now`: nothing carries over between frames, and two calls with the same `now` produce the same buffer. Control calls change what the next render shows without the clock moving, so after one, render again rather than waiting out the previous hold.

## Brightness and gamma

`strip.set_brightness(level)` sets a level from 0 to 255 for everything on the strip, applied during the conversion to 8 bits; 255, the default, leaves colors as they are. It is one knob per strip, so a device with two strips has two independent levels, and there is one place to look when a pixel comes out dimmer than expected.

Brightness scales each channel while it is still 16-bit, and only then does gamma map it to the emitted level, so 128 looks half as bright. The price is at the dim end: channels round to 0 at different levels, so a mixed color shifts hue as it dims, and below 22 even full white is black.

Gamma maps the 16-bit channel to the 8-bit output through a 256-byte table with an exponent of 2.5, so a linear fade to black looks linear rather than snapping off near the bottom. Blends happen before gamma, so a fade's midpoint is halfway to the eye.

## The pixel buffer

The buffer is packed red, green, blue, and white in an RGBW build, one byte per channel with no padding: `Strip::bytes_per_pixel` is 3 or 4. That is a neutral order, and putting the bytes into the order a chip wants, WS2812's green-red-blue for one, is the platform's job.

Under Zephyr, the RGB path needs no reordering: `led_strip_update_rgb()` takes exactly this layout and applies the devicetree's `color-mapping` itself. The RGBW path goes through `led_strip_update_channels()`, which takes bytes already in the chip's order, so it needs a within-pixel shuffle, done in place. The [cookbook](COOKBOOK.md#on-zephyr) shows both, and [`samples/strip_demo/`](../samples/strip_demo/) is a complete application.

## Asking a sequence directly

`Sequence::at(playhead)` is public, so a sequence can drive something that is not a strip, such as a single PWM status LED, with the same descriptions and the same sequencer:

```cpp
const Sample s = seq.sequence().at(seq.playhead(now()));
set_pwm(s.color.r, s.color.g, s.color.b);   // 16-bit channels, before brightness and gamma
```

The `Sample` carries the hold as well, so the sleep logic is the same as a strip's, with one addition: a strip treats a sequencer that is not playing as holding forever, and `at()` cannot know about the sequencer, so check `playing()` first.
