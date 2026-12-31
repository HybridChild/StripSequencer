# Features

**StripSequencer** turns the description of an animation and the time into the pixels of a strip. This guide introduces its features one at a time, each building on the ones before it, and ends with [recipes](#recipes) for the common effects. Why the library works this way is in [DESIGN.md](DESIGN.md).

Four types do the work, and each builds on the one before it:

| Type | What it is |
| --- | --- |
| `Sequence` | The description of an animation: a list of steps, and whether it repeats. It holds no state, and usually sits in flash. |
| `Sequencer` | What plays a sequence. It keeps the playhead, the place on the sequence's timeline that shows now. |
| `Segment` | A run of pixels that shows a sequencer. A `pixel_delay` lets each pixel lag the one before it, which is how an animation travels. |
| `Strip` | The list of segments. It draws them into a pixel buffer you own, and says how long until the picture changes. |

## Table of Contents

**Describing an animation**

- [Setup](#setup)
- [Building a sequence](#building-a-sequence)
- [Start and landing colors](#start-and-landing-colors)
- [Building at run time](#building-at-run-time)
- [Colors](#colors)

**Showing it**

- [Playing a sequence](#playing-a-sequence)
- [The clock](#the-clock)
- [Segments and `pixel_delay`](#segments-and-pixel_delay)
- [The list of segments](#the-list-of-segments)
- [Rendering and the hold](#rendering-and-the-hold)
- [Finishing](#finishing)
- [Brightness and gamma](#brightness-and-gamma)
- [The pixel buffer](#the-pixel-buffer)
- [Drawing with a function](#drawing-with-a-function)

**[Recipes](#recipes)**

- Whole strip: [solid color](#solid-color), [fading to a new color](#fading-to-a-new-color), [blink](#blink), [breathe](#breathe)
- Moving: [comet](#comet), [rainbow](#rainbow), [wipe](#wipe), [twinkle](#twinkle)
- Showing a value: [static gradient](#static-gradient), [progress bar](#progress-bar), [meter](#meter)
- Several at once: [two animations side by side](#two-animations-side-by-side), [two halves converging](#two-halves-converging), [alert over a background](#alert-over-a-background)
- Without a strip: [a single LED](#a-single-led)

**[On Zephyr](#on-zephyr)**

## Setup

The examples in this guide share these declarations:

```cpp
#include <stripseq/stripseq.h>

using namespace stripseq;

static constexpr uint16_t kPixels = 30;

static uint8_t   buffer[kPixels * Strip::bytes_per_pixel];
static Sequencer seq;

constinit static Strip strip(buffer);   // takes the number of pixels from the buffer
```

They also call `now()`, which stands for your platform's [clock](#the-clock).

**A segment is copied onto the strip, and everything else is only referred to.** So the buffer, the sequencers and the sequences must live for as long as they are in use. In static storage, as here, they do. Neither a `Strip` nor a `Sequencer` can be copied, so pass them to a function by reference.

`constinit` makes the compiler refuse a strip that would need code to run before `main()`. A buffer that is not a whole number of pixels does not compile either.

## Building a sequence

A sequence is a list of steps. `hold(color, ms)` jumps to a color and stays there, and `fade_to(color, ms)` moves to one from wherever the step before it ended:

```cpp
static constexpr auto kTraffic = SequenceBuilder<3>{}
    .hold(colors::green, 4000)
    .fade_to(Color::rgb8(255, 160, 0), 500)
    .hold(colors::red, 4000)
    .build_const();
```

The light is green for four seconds, fades to amber in half a second, jumps to red for four seconds and starts over.

The number in `SequenceBuilder<3>` is how many steps there is room for. The result is a `SequenceBuf<3>`, which you can declare `auto`. It takes 12 bytes for each step and 20 more, or 16 and 24 in an [RGBW build](#the-white-channel).

To pass sequences of any size to a function, let it take a `Sequence` by value. A `SequenceBuf` converts to it:

```cpp
void show(Sequence s) {
    seq.load(s);
    seq.play(now());
}
```

A `Sequence` only refers to a `SequenceBuf`, so `constexpr Sequence s = ….build_const();` would refer to something already gone, and does not compile.

`build_const()` checks the sequence while compiling. One that breaks a [rule](#building-at-run-time) does not compile, and the error names the rule. From GCC:

```text
error: call to non-'constexpr' function 'void stripseq::rgb_4_segments::invalid_sequence::sequence_has_a_zero_duration_fade()'
```

### Transitions

A fade takes a curve as its third argument, as in `fade_to(colors::blue, 1000, Transition::EaseInOut)`:

| Transition | The fade |
| --- | --- |
| `Linear`, the default | moves evenly |
| `EaseIn` | starts slowly and gets faster |
| `EaseOut` | starts fast and gets slower |
| `EaseInOut` | is slow at both ends |

### Steps that take no time

A `hold` may last 0 ms. It is never shown, but the next step fades from its color:

```cpp
static constexpr auto kFlash = SequenceBuilder<2>{}
    .hold(colors::rgbwhite, 0)       // start from white...
    .fade_to(colors::black, 1000)    // ...and fade out, every second
    .build_const();
```

### Repeating

A sequence is endless unless `repeat(n)` says how many times it plays:

```cpp
static constexpr auto kThreeFlashes = SequenceBuilder<2>{}
    .hold(colors::red, 120)
    .hold(colors::black, 120)
    .repeat(3)
    .build_const();
```

An endless sequence is a ring: its first step fades from the color of its last.

## Start and landing colors

A finite sequence also has a color before it starts and one after it ends:

```cpp
static constexpr auto kPowerOn = SequenceBuilder<1>{}
    .start_color(colors::blue)
    .fade_to(colors::green, 800)
    .landing_color(colors::green)
    .repeat(1)
    .build_const();
```

| | What shows | If you leave it out |
| --- | --- | --- |
| `start_color` | Before the start. The first step of the first pass also fades from it. | Black |
| `landing_color` | After the end, for as long as the sequence is loaded. | The color of the last step |

So `kPowerOn` fades from blue to green once, and stays green. It would do the same without the call to `landing_color()`.

When all pixels are in step, nobody sees the time before the start. It matters as soon as [pixels lag](#segments-and-pixel_delay), because the pixels an animation has not reached yet show the start color. That is how a [wipe](#wipe) works.

An endless sequence has neither end, and the builder refuses both colors.

## Building at run time

A sequence made from user input is built with `build()`, into a `SequenceBuf` that outlives its use:

```cpp
static SequenceBuf<2> user_pulse;

bool set_pulse(Color c, uint32_t ms) {
    return SequenceBuilder<2>{}
        .fade_to(c, ms)
        .fade_to(colors::black, ms)
        .build(user_pulse) == Error::None;
}
```

It checks the rules `build_const()` checks, and returns the first that is broken:

| `Error` | Rule |
| --- | --- |
| `NoSteps` | There is at least one step. |
| `TooManySteps` | There are no more steps than the builder has room for. |
| `ZeroDurationFade` | A fade takes some time. Only a `hold` may take none. |
| `ZeroRepeatCount` | `repeat()` takes at least 1. For an endless sequence, leave it out. |
| `StartColorOnEndless`, `LandingColorOnEndless` | An endless sequence has no start and no end. |
| `ZeroLengthLoop` | An endless sequence takes some time. |
| `TooLong` | A sequence lasts at most 2^29 ms, about 6.2 days, with all its repeats. An endless one may take that long for each loop. |

- `build()` writes only when it succeeds, so after an error the old sequence is intact.
- Building into a sequence that is loaded changes what shows at the next render, and leaves the playhead where it was.
- When the number of steps is only known at run time, make room for the most you accept. A `SequenceBuf<16>` holds any number up to 16.
- The builder's code is about 200 bytes for each size used at run time, so sequences built from input are cheapest if they share one. `build_const()` leaves no code behind.

## Colors

A `Color` has 16 bits for each of red, green and blue, so that a slow fade stays smooth. They are cut to 8 bits only on the way into the buffer. Every function that makes one can run in the compiler, so a palette costs no more than its flash:

```cpp
constexpr Color amber = Color::rgb8(255, 160, 0);           // 0 to 255 for each channel
constexpr Color deep  = Color::rgb(0, 0, 20000);            // 0 to 65535 for each channel
constexpr Color teal  = Color::hsv(0x7000, 255, 200);       // hue, saturation, value
constexpr Color blend = Color::lerp(amber, deep, 32768);    // halfway from amber to deep
```

- The hue in `hsv()` runs once around the color wheel from 0 to 65535, so adding to a `uint16_t` hue wraps by itself. Saturation and value run from 0 to 255.
- `lerp()` runs from the first color at 0 to the second at 65535.
- `colors::` has `black`, `red`, `green`, `blue` and `rgbwhite`, each at full level.
- `Color{}` is black. `Color{255, 0, 0}` does not compile, because at 16 bits it would be too dark to see.

### The white channel

For strips with a white LED in every pixel, such as the SK6812 RGBW, build with [`STRIPSEQ_WHITE_CHANNEL`](../README.md#configuration). A `Color` then has a fourth channel, set with `Color::rgbw(r, g, b, w)`, and every fade includes it. `Color::rgbw(0, 0, 0, 65535)` is the white LED alone.

`rgb()`, `rgb8()` and `hsv()` leave white at 0, and `lerp()` blends it like the other channels. `colors::rgbwhite` is white mixed from red, green and blue, and works in every build. To move the common part of a color over to the white LED, do it on the colors you build, since the right amount [depends on the strip](DESIGN.md#color).

An RGB strip in an RGBW build leaves white at 0, and its driver code has to skip the fourth byte.

## Playing a sequence

A sequencer has a playhead, and four calls that control it:

```cpp
seq.load(kTraffic);      // the playhead is at 0, and stands still
seq.play(now());         // it follows the clock from where it stands
seq.pause(now());        // it stands still where it is
seq.seek(250);           // it moves to 250 ms, and stands still there
```

Any of them can be called at any time, and none can fail. Here is the playhead of a sequence through six calls:

```text
    clock   call           playhead
    1000    load(s)        0
    1000    play(1000)     follows the clock: 300 at 1300
    1500    pause(1500)    500, and stays there
    4000    play(4000)     carries on: 700 at 4200
    5000    seek(2000)     2000, and stays there
    6000    play(6000)     carries on: 2100 at 6100
```

| To | Call |
| --- | --- |
| start from the top | `seek(0)`, then `play(now())` |
| stop, and show the first frame | `seek(0)` |
| go on after a pause | `play(now())` |
| start another sequence | `load(other)`, then `play(now())` |
| show nothing | `load(no_sequence)` |

Calling `play()` while playing or `pause()` while paused changes nothing, so a repeated call never makes an animation jump.

**A sequencer you never play is an input.** `seek()` then sets what shows directly, and the strip has nothing to redraw until you call it again. The [progress bar](#progress-bar) and the [solid color](#solid-color) work this way.

`playing()`, `sequence()` and `playhead(now)` read the state back. In an endless sequence `playhead()` returns the position within the loop, so after `seek(5000)` on a loop of 1000 ms it reads 0.

## The clock

Every call that takes the time takes milliseconds as an `int64_t`, which never wraps. Read the clock once per frame, and pass the same reading to every call. On Zephyr the clock is `k_uptime_get()`.

A 32-bit millisecond counter wraps after 49.7 days, and every animation would jump with it. Passing one does not compile, so `seq.play(k_uptime_get_32())` is an error. **Do not cast it to make the error go away.** `static_cast<int64_t>(tick)` compiles, and the tick still wraps. If a 32-bit tick is all your platform has, extend it:

```cpp
// Call it at least once every 49 days.
struct Clock64 {
    uint32_t last = 0;
    int64_t  total = 0;
    int64_t operator()(uint32_t tick) {
        total += static_cast<uint32_t>(tick - last);   // right across the wrap too
        last = tick;
        return total;
    }
};
```

This needs a tick that uses all 32 bits before it wraps. A 32-bit microsecond counter divided by 1000 does not, and the time would jump by weeks every 71.6 minutes. Extend the microseconds instead, calling `Clock64` at least once every 71 minutes, and divide what it returns by 1000.

## Segments and `pixel_delay`

A segment shows one sequencer on a run of pixels, given as the first pixel and how many:

```cpp
Segment s(0, kPixels, seq);
s.set_pixel_delay(16);       // each pixel is 16 ms behind the one before it
strip.add(s);
```

Pixel *i* of the segment looks *i* × `pixel_delay` behind the playhead. While the sequencer plays, it shows what pixel 0 showed that long ago. Different delays give very different effects:

| `pixel_delay` | Sequencer | What you see |
| --- | --- | --- |
| 0, the default | playing | The whole segment in step: [blink](#blink), [breathe](#breathe) |
| Tens of ms | playing | A wave along the segment: [comet](#comet), [wipe](#wipe) |
| The loop divided by the number of pixels | playing | The whole loop at once, turning: [rainbow](#rainbow) |
| The same | not playing | The same, standing still: [static gradient](#static-gradient) |
| Negative | either | The mirror image of the same delay without the minus: a wave starts at the last pixel, and takes as long |

There are two ways to set it, and the last call counts:

- **`set_pixel_delay(ms)` is a speed.** A comet at 16 ms per pixel moves equally fast on every strip, and takes longer on a longer one.
- **`spread(total_ms)` is a fit.** It divides a time between the pixels, so `spread(3000)` shows a loop of 3000 ms exactly once, whatever the length of the segment. On a ring it joins up without a seam, because the share of each pixel is kept to a fraction of a millisecond.

A pixel can lag by up to 2.3 hours, and both calls clamp a delay that is longer.

Several segments can show one sequencer, on one strip or on several, and then run in step.

## The list of segments

`strip.add(segment)` puts a copy of a segment at the end of the strip's list. The list is the order of painting: **where segments overlap, the later one covers the earlier.** So a background goes in first, and anything over it after that.

- A strip holds up to [`STRIPSEQ_MAX_SEGMENTS`](../README.md#configuration) segments, 4 unless you change it. `add()` returns `false` when it is full.
- A segment that runs past the end of the strip is cut off there.
- Pixels that no segment covers are black.

**The strip knows a segment by its sequencer.** `strip.remove(seq)` removes every segment that shows `seq`, and does nothing if there are none. `strip.remove_all()` empties the list, and leaves the brightness as it is.

To move, resize or otherwise change a segment, remove it and add another:

```cpp
strip.remove(seq);
strip.add(Segment(0, kPixels / 2, seq));
```

The animation carries on where it was, because the playhead is in the sequencer. The new segment has none of the old one's settings, such as its `pixel_delay`. It also goes on top of the list, so if there are overlays over it, remove them and add them again.

## Rendering and the hold

`strip.render(now())` draws the picture for this moment into the buffer. It returns the **hold**, which is how long the picture stays as it is:

| Hold | Meaning | What to do |
| --- | --- | --- |
| 0 | Something is fading. | Render again at your frame rate. |
| *n* | Nothing changes for *n* ms. | Sleep for *n* ms. |
| `hold_forever` | Nothing changes until your code changes something. | Sleep until it does. |

The [README](../README.md#blink) has a complete loop, and [On Zephyr](#on-zephyr) one for a workqueue.

**After any other call, render again.** Calls such as `play()`, `add()` and `set_brightness()` change what the strip should show, but not the buffer, and the last hold did not take them into account. A loop that sleeps needs a way to be woken.

**Make every call from one context.** The library has no locks, so `render()` could see a call from an interrupt half done. Let the interrupt wake the loop, and make the call there.

A late `render()` shows the right colors for the time it is called, so a busy device drops frames and never falls behind. The hold can be shorter than you expect, but never too long: it ends with the step, even if the next step has the same color.

## Finishing

`strip.finished(seq, now())` is true when `seq` is playing a finite sequence and every pixel that shows it has landed. With a `pixel_delay` that is later than the end of the sequence, because the last pixel lags. It is false for a sequencer that is paused, endless or not on the strip.

The strip never removes a finished segment by itself, because only you know whether it should go. A finished [wipe](#wipe) has to stay, since it is what keeps the strip lit, while an [alert](#alert-over-a-background) should make way for the background. Check each one that should go in the frame loop, and remove it there.

## Brightness and gamma

`strip.set_brightness(level)` dims the whole strip, from 0 to 255, which is the default. It is even to the eye: 128 looks about half as bright, and emits about a fifth of the light.

That is because the strip applies **gamma**, a curve that makes a fade look even all the way down, where the bare LED would seem to stay bright and then snap off. Write colors as they should look, and leave the curve to the strip.

The price is that dim colors go dark before the brightness reaches 0:

| Channel, of 255 | Black below a brightness of |
| --: | --: |
| 255 | 22 |
| 128 | 43 |
| 64 | 87 |

So a mixed color loses its weaker channels first, and shifts in hue as it dims. If a strip will run at a low brightness, choose colors whose channels are at 0 or near full.

## The pixel buffer

After `render()` the buffer holds one byte per channel, in the order red, green, blue, and white in an RGBW build. `Strip::bytes_per_pixel` is 3 or 4.

Most chips want another order, such as green, red, blue for a WS2812. Changing it is up to the code that sends the buffer. It can move the bytes in place, because the next `render()` writes all of them again. On Zephyr, [the module does it](#on-zephyr).

## Drawing with a function

A segment can draw with a function of yours in place of the sequence. The function is asked for each pixel in each frame:

```cpp
using ColorFn = Sample (*)(int32_t playhead_ms, uint16_t index, uint16_t count);
```

It gets the playhead of that pixel, with its lag already subtracted, the index of the pixel in the segment, and the number of pixels in the segment. It returns a `Sample`: the color, and how long it holds, in the same three forms as [`render()`](#rendering-and-the-hold). Here a random eighth of the pixels lights up, and changes every 128 ms:

```cpp
static Sample sparkle(int32_t playhead_ms, uint16_t index, uint16_t /*count*/) {
    const auto t = static_cast<uint32_t>(playhead_ms);
    const bool lit = hash(hash(index) + t / 128) % 8 == 0;
    return {lit ? colors::rgbwhite : colors::black, 128 - t % 128};
}

seq.load(no_sequence);
seq.play(now());

Segment s(0, kPixels, seq);
s.set_color_fn(sparkle);
strip.add(s);
```

**A function that needs only the time needs no sequence.** With nothing loaded the playhead counts the milliseconds since `play()`, and starts over after 6.2 days.

**The hold is a promise.** The device sleeps on it, so a color that changes sooner than the function said is seen late. When in doubt, return 0.

Return `hold_forever` only for a color that never changes again. Do not return it because your sequencer is standing still: the strip handles that by itself, and if you played the sequencer later, the strip would freeze. On a finite sequence, `hold_forever` from every pixel is also what makes the segment [finished](#finishing).

**The function keeps no state.** The same arguments give the same color. If it needs settings of its own, put them in variables at file scope. It can ask a sequence for a color, as in `kTraffic.at(playhead_ms)`, at whatever playhead it likes, and that is how [twinkle](#twinkle) gives every pixel a moment of its own.

These help inside one. None of them divides, which matters on a Cortex-M0, where every division is a library call:

| Function | Returns |
| --- | --- |
| `hash(x)` | A `uint32_t` that looks random, and is always the same for the same `x`. `hash(index) % span` scatters pixels evenly. |
| `lerp(a, b, t)` | A `uint16_t` between two others, as `Color::lerp` does for colors. |
| `ease(transition, t)` | `t` along the curve of a [transition](#transitions). |

`t` runs from 0 to 65535 in both. `set_color_fn(nullptr)` goes back to the sequence.

## Recipes

Each recipe builds on the [setup](#setup). A sequence that it does not define, such as `kComet`, is in the recipe of that name.

### Solid color

```cpp
static constexpr auto kReady = SequenceBuilder<1>{}.hold(colors::blue, 1000).build_const();

seq.load(kReady);                       // and never play it
strip.add(Segment(0, kPixels, seq));
```

`render()` returns `hold_forever`, so the device sleeps until something changes. If the sequence were playing, the device would wake up every second to draw the same blue. How long the step lasts makes no difference here.

### Fading to a new color

For a status light that never jumps. Each call fades from the color that shows at that moment, also in the middle of the last fade:

```cpp
static SequenceBuf<1> status;

void show_status(Color c) {
    const int64_t t = now();
    const Color from = seq.sequence().at(seq.playhead(t)).color;
    if (SequenceBuilder<1>{}.start_color(from).fade_to(c, 300).repeat(1).build(status) == Error::None) {
        seq.load(status);
        seq.play(t);
    }
}

strip.add(Segment(0, kPixels, seq));    // once
show_status(colors::green);             // for each new color
```

It works for a segment without a `pixel_delay`, where one color shows at a time.

### Blink

```cpp
static constexpr auto kBlink =
    SequenceBuilder<2>{}.hold(colors::red, 500).hold(colors::black, 500).build_const();

seq.load(kBlink);
seq.play(now());
strip.add(Segment(0, kPixels, seq));
```

### Breathe

```cpp
static constexpr auto kBreathe = SequenceBuilder<2>{}
    .fade_to(colors::rgbwhite, 1000, Transition::EaseInOut)
    .fade_to(colors::black,    1000, Transition::EaseInOut)
    .build_const();

seq.load(kBreathe);
seq.play(now());
strip.add(Segment(0, kPixels, seq));
```

### Comet

A bright head with a fading tail:

```cpp
static constexpr auto kComet = SequenceBuilder<2>{}
    .hold(colors::rgbwhite, 50)
    .fade_to(colors::black, 450)
    .build_const();

seq.load(kComet);
seq.play(now());

Segment s(0, kPixels, seq);
s.set_pixel_delay(16);
strip.add(s);
```

The head comes back every 500 ms. One pass over 30 pixels takes 30 × 16 = 480 ms, so there is nearly always one comet on the strip. With a longer loop there are pauses between them, and with a shorter one there are several at once.

### Rainbow

The whole color wheel, spread across the strip and turning:

```cpp
static constexpr auto kRainbow = SequenceBuilder<6>{}
    .fade_to(Color::hsv(0x2AAA, 255, 255), 500)   // red to yellow
    .fade_to(Color::hsv(0x5555, 255, 255), 500)   // to green
    .fade_to(Color::hsv(0x8000, 255, 255), 500)   // to cyan
    .fade_to(Color::hsv(0xAAAA, 255, 255), 500)   // to blue
    .fade_to(Color::hsv(0xD555, 255, 255), 500)   // to magenta
    .fade_to(Color::hsv(0x0000, 255, 255), 500)   // and back to red
    .build_const();

seq.load(kRainbow);
seq.play(now());

Segment s(0, kPixels, seq);
s.spread(3000);
strip.add(s);
```

### Static gradient

The rainbow, never played:

```cpp
seq.load(kRainbow);

Segment s(0, kPixels, seq);
s.spread(3000);
strip.add(s);
```

`seq.seek(ms)` turns it to another position.

### Wipe

Green sweeps along a dark strip, and stays:

```cpp
static constexpr auto kWipe = SequenceBuilder<1>{}
    .start_color(colors::black)
    .fade_to(colors::green, 200)
    .landing_color(colors::green)
    .repeat(1)
    .build_const();

seq.load(kWipe);
seq.play(now());

Segment s(0, kPixels, seq);
s.set_pixel_delay(30);
strip.add(s);
```

The last pixel starts 29 × 30 = 870 ms after the first, so the wipe takes 1070 ms. The segment has to stay on the strip afterwards, because its landing color is what keeps the strip green. `set_pixel_delay(-30)` wipes from the other end.

### Progress bar

A wipe that is moved by a value and not by the clock:

```cpp
static constexpr auto kProgress = SequenceBuilder<1>{}
    .start_color(colors::black)
    .fade_to(colors::red, 10)
    .landing_color(colors::red)
    .repeat(1)
    .build_const();

seq.load(kProgress);                    // and never play it

Segment s(0, kPixels, seq);
s.set_pixel_delay(10);
strip.add(s);

// Call it whenever the value changes, and render.
void set_progress(uint8_t percent) {
    seq.seek(static_cast<int32_t>(percent) * kPixels * 10 / 100);
}
```

Every pixel has 10 ms of the timeline to itself. Those the playhead has passed show the landing color, and those it has not reached show the start color. The one it stands in is partly lit, so the end of the bar moves smoothly and not a pixel at a time.

### Meter

A progress bar that runs from green to red along its length. The color belongs to the place on the strip, which a step cannot know, so it takes a [function](#drawing-with-a-function):

```cpp
static Sample meter(int32_t playhead_ms, uint16_t index, uint16_t count) {
    const auto place = static_cast<uint16_t>(index * 65535u / (count > 1 ? count - 1u : 1u));
    const Color full = Color::lerp(colors::green, colors::red, place);
    const int32_t lit = playhead_ms < 0 ? 0 : playhead_ms > 10 ? 10 : playhead_ms;
    return {Color::lerp(colors::black, full, static_cast<uint16_t>(lit * 65535 / 10)), 0};
}

seq.load(no_sequence);

Segment s(0, kPixels, seq);
s.set_pixel_delay(10);
s.set_color_fn(meter);
strip.add(s);
```

`set_progress()` from the [progress bar](#progress-bar) moves it. As there, a pixel that the bar has not reached has a playhead below 0, and one that it has passed has a playhead of 10 or more. The function needs no more than that, so no sequence is loaded.

### Twinkle

Every pixel flashes at a moment of its own:

```cpp
static constexpr auto kTwinkle = SequenceBuilder<2>{}
    .fade_to(colors::rgbwhite, 80)
    .fade_to(colors::black, 1900)
    .build_const();

// Each pixel looks at its own place in the loop of 1980 ms.
static Sample scattered(int32_t playhead_ms, uint16_t index, uint16_t /*count*/) {
    return kTwinkle.at(playhead_ms - static_cast<int32_t>(hash(index) % 1980));
}

seq.load(kTwinkle);
seq.play(now());

Segment s(0, kPixels, seq);
s.set_color_fn(scattered);
strip.add(s);
```

The strip repeats itself every 1980 ms. The [showcase](../samples/showcase/README.md) has a twinkle that never does.

### Two animations side by side

Two segments, each with a sequencer of its own:

```cpp
static Sequencer seq_a, seq_b;

seq_a.load(kBlink);
seq_a.play(now());
seq_b.load(kComet);
seq_b.play(now());

strip.add(Segment(0,  15, seq_a));
strip.add(Segment(15, 15, seq_b));
```

### Two halves converging

Two segments on one sequencer with opposite delays, so each half is the mirror image of the other:

```cpp
seq.load(kComet);
seq.play(now());

Segment left(0, 15, seq);
Segment right(15, 15, seq);
left.set_pixel_delay(20);
right.set_pixel_delay(-20);
strip.add(left);
strip.add(right);
```

### Alert over a background

Three red flashes over a slow blue breathe:

```cpp
static Sequencer background_seq;
static Sequencer alert_seq;

static constexpr auto kBackground = SequenceBuilder<2>{}
    .fade_to(colors::blue,  1500, Transition::EaseInOut)
    .fade_to(colors::black, 1500, Transition::EaseInOut)
    .build_const();

static constexpr auto kAlert = SequenceBuilder<2>{}
    .hold(colors::red,   120)
    .hold(colors::black, 120)
    .repeat(3)
    .build_const();

void start_background() {
    background_seq.load(kBackground);
    background_seq.play(now());
    strip.add(Segment(0, kPixels, background_seq));
}

void raise_alert() {
    alert_seq.load(kAlert);
    alert_seq.play(now());
    strip.remove(alert_seq);                      // the last one, if it is still showing
    strip.add(Segment(0, kPixels, alert_seq));    // on top of the background
}

void cancel_alert() { strip.remove(alert_seq); }
```

And in the frame loop, before `render()`:

```cpp
if (strip.finished(alert_seq, now()))
    strip.remove(alert_seq);
```

When the alert goes, the background is where it would have been without it.

### A single LED

A strip of one pixel drives an LED on three PWM channels, with the same sequences, brightness, gamma and hold:

```cpp
static uint8_t   led_bytes[Strip::bytes_per_pixel];
static Sequencer led_seq;

constinit static Strip led(led_bytes);

led_seq.load(kBreathe);
led_seq.play(now());
led.add(Segment(0, 1, led_seq));
```

And in the frame loop:

```cpp
const uint32_t hold = led.render(now());
set_pwm(led_bytes[0], led_bytes[1], led_bytes[2]);   // red, green, blue, 0 to 255
```

For a PWM with more than 8 bits, `led_seq.sequence().at(led_seq.playhead(now())).color` is the 16-bit color, without brightness and gamma.

## On Zephyr

The Zephyr module adds one header to the library. It takes the strip's device from the devicetree, and hands a rendered buffer to its `led_strip` driver. The frame loop is a work item that schedules itself:

```cpp
#include <zephyr/kernel.h>

#include <stripseq/zephyr/led_strip.h>

static constexpr stripseq::zephyr::LedStrip out = STRIPSEQ_LED_STRIP_DT_GET(DT_ALIAS(led_strip));

static void frame(struct k_work*);
static K_WORK_DELAYABLE_DEFINE(frame_work, frame);

static void frame(struct k_work*) {
    const int64_t t = k_uptime_get();
    if (strip.finished(alert_seq, t))
        strip.remove(alert_seq);

    const uint32_t hold = strip.render(t);
    stripseq::zephyr::update(out, buffer);

    if (hold != hold_forever)
        k_work_reschedule(&frame_work, K_MSEC(hold != 0 ? hold : 16));
}
```

Make every other call from the same workqueue, so that none of them lands in the middle of a frame, and then start the frame loop again:

```cpp
static void next_animation(struct k_work*) {
    seq.load(kRainbow);
    seq.play(k_uptime_get());
    k_work_reschedule(&frame_work, K_NO_WAIT);
}
static K_WORK_DEFINE(next_work, next_animation);
```

From an interrupt, such as a button's, call only `k_work_submit(&next_work)`.

`update()` returns what the driver returned. Which driver function it calls depends on the build:

| Build | Driver call | What it needs |
| --- | --- | --- |
| RGB | `led_strip_update_rgb()` | `CONFIG_LED_STRIP_RGB_SCRATCH` off, which the header checks |
| RGBW | `led_strip_update_channels()` | A driver that implements it, and a `color-mapping` in the devicetree that names red, green, blue and white once each |

In Zephyr v4.5.0 the `ws2812-i2s` driver implements `led_strip_update_channels()`, and `ws2812-spi` and `ws2812-uart` do not. With those two an RGBW strip stays dark, and `update()` returns `-ENOSYS`. In Zephyr's `main`, all three drivers implement it.

[`samples/blink`](../samples/blink/README.md) is a complete application in one file, to start your own from. [`samples/strip_demo`](../samples/strip_demo/README.md) has the devicetree for four boards.
