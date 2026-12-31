# Design

**StripSequencer** turns the description of an animation and the time into the pixels of an addressable LED strip. It writes the colors into a buffer, and says when the next one changes. It is a C++20 library with no heap, no floating point and no knowledge of any operating system.

This document explains why the library works the way it does, for anyone who wants to change it or judge whether it fits. A reason that concerns a single declaration is in the comment beside it, and how the library is used is in [FEATURES.md](FEATURES.md).

Part 1 starts from the problem and works out the mechanism that solves it. Part 2 gives the decisions involved in building that mechanism as a C++ library for small microcontrollers.

## Contents

- [Part 1: The mechanism](#part-1-the-mechanism)
  - [The problem](#the-problem)
  - [A sequence is a lookup table](#a-sequence-is-a-lookup-table)
  - [One number for space](#one-number-for-space)
  - [Off the ends of the timeline](#off-the-ends-of-the-timeline)
  - [The hold](#the-hold)
  - [A function in place of the sequence](#a-function-in-place-of-the-sequence)
  - [One frame](#one-frame)
  - [Non-goals](#non-goals)
- [Part 2: The decisions](#part-2-the-decisions)
  - [Priorities](#priorities)
  - [Time](#time)
  - [Sequences](#sequences)
  - [The sequencer](#the-sequencer)
  - [Segments](#segments)
  - [The strip](#the-strip)
  - [Color](#color)
  - [The pixel buffer](#the-pixel-buffer)
  - [The C++ around it](#the-c-around-it)

## Part 1: The mechanism

### The problem

The obvious way to animate a strip is a loop that changes the pixels a little, sends them, and waits a little. It works, and it goes wrong in four ways:

- **It drifts.** Sending the pixels and everything else the device does adds to each wait, so a blink of one second lasts a little more than a second, and two animations that started together come apart.
- **It cannot be moved.** The picture exists only as the result of every step before it, so pausing it, starting it in the middle or running it from the other end each takes code of its own.
- **Every effect is a program.** A comet, a rainbow and a wipe share nothing, and each keeps its own state, often a number for every pixel.
- **The device cannot sleep.** A loop that does not know when the next change comes has to keep running to find out.

All four have one cause: each frame is made from the frame before it. **StripSequencer** makes every frame from the time alone.

### A sequence is a lookup table

A **sequence** describes color against a timeline. You can point at any place on the timeline and ask what color is there. Here is one of three steps, each a fade of 500 ms:

```text
        0 ms         500 ms       1000 ms      1500 ms
        |------------|------------|------------|
        [ red→green ][ green→blue ][ blue→red  ]

               ^
               300 ms: 60% of the way from red to green
```

Ask at 300 ms, and the answer is 60% of the way from red to green. Ask again a week later, and it is the same. The sequence holds no state, so it can sit in flash.

The place you point at is the **playhead**, in milliseconds from the start of the sequence. A **sequencer** supplies it. While the sequencer plays, the playhead is the time now minus the time it started. Otherwise the playhead stands still.

This is what the loop could not do:

- **Nothing drifts.** A late frame shows the color for the time it is drawn, so lateness costs that one frame and nothing after it. Two animations started at the same moment stay together, because each looks up the time and neither counts frames.
- **A pause costs nothing.** Pausing keeps the playhead where it is, and playing again moves the start forward by the length of the pause.
- **The playhead can be an input.** A sequencer that is never played has a playhead the application sets, and a progress bar is a playhead set from a percentage.
- **Different pixels can look at different places on the same timeline.** Everything that moves along the strip comes from this one, as the next section shows.

### One number for space

Say that thirty pixels should show a comet. Thirty sequencers, each started a little later than the one before, would do it, but the state would grow with the strip and nothing would tie the thirty together.

Instead all thirty share one sequence and one playhead, and each looks a little further back on the timeline than the one before it. How much further is the **`pixel_delay`**:

```text
    playhead = 300 ms, pixel_delay = 40 ms

    pixel:        0     1     2     3     4     5     6
    looks at:   300   260   220   180   140   100    60   (ms on the timeline)
                 |     |     |     |     |     |     |
                 v     v     v     v     v     v     v
              [ the same sequence, looked up at seven places ]
```

As the playhead advances, whatever the sequence does travels down the strip. The seven places are stored nowhere. Each is worked out from the one playhead when its pixel is drawn, and forgotten.

**Pixel *i* looks at `playhead − i × pixel_delay`.** The common effects are all this one formula, each with a sequence and a delay of its own. With a delay of 0 the strip is one big LED. With tens of milliseconds a wave runs along it. With a delay that spreads one whole loop over the strip, every color of a rainbow shows at once. A negative delay gives the [mirror image](#segments). [FEATURES.md](FEATURES.md#segments-and-pixel_delay) has a table of delays and what they look like.

A run of pixels with a sequencer and a `pixel_delay` is a **segment**.

### Off the ends of the timeline

With a delay of 40 ms, pixel 29 looks 1160 ms behind the playhead. While the playhead is at 300 ms, that is −860 ms, before the sequence begins. So a sequence has to answer for every playhead, and what it answers depends on whether it ends.

**An endless sequence is a ring.** It has no ends to fall off. On a loop of 500 ms, −860 ms is the same place as 140 ms. That is why a rainbow on a ring of pixels has no seam.

**A finite sequence is a line, and both ends have a color:**

```text
    start_color  |======= the sequence =======|  landing_color
    ─────────────|                            |──────────────────
       "not yet"                                 "already done"
```

A wipe follows from this. Take one fade from black to green, played once, with a `pixel_delay`. The pixels ahead of the wave have not started and show the start color, black. Those behind it have finished and show the landing color, green. Only the pixels in between are changing.

An endless sequence has neither color, since no pixel is ever before it or past it, and the builder refuses both.

### The hold

To find the color at a playhead, the library finds the step that contains it, and with that it knows where the step ends. So every lookup returns two things: the color, and the **hold**, which is how long nothing changes. In a fade it is 0.

The smallest hold among all pixels of all segments says when the strip next changes, and that is what the device sleeps on. A blink reports the time to its next edge. A wipe whose fades leave a gap between them reports the time until the next pixel starts. A paused animation never changes, and says so.

**The hold can end too early, but never too late.** Nothing changes before it has passed, but the picture can still be the same afterwards. A steady red written as an endless step of 1000 ms wakes the device every second to draw the same red, because the end of the step is all the lookup sees. Comparing the colors of the steps would avoid that, but it would cost flash and time on every lookup. A steady color does not need it: one that is [loaded and never played](FEATURES.md#solid-color) holds forever.

### A function in place of the sequence

Drawing a pixel comes down to one question: what color is at this playhead, and for how long? A segment normally puts it to its sequence, and it can put it to a function of yours instead, a **`ColorFn`**. This is the one place to plug something in.

The function answers in the same form as a sequence, a color and a hold. So everything around the question keeps working: the stagger, the overlap between segments, brightness, gamma and the sleep.

A function can also change where a pixel looks, because it can ask a sequence about another playhead than the one it was given. Twinkle needs every pixel to flash at a moment of its own, which sounds like state for every pixel. Instead it is a sequence that flashes once in its loop, asked about each pixel's playhead minus a hash of its index. The price is that such a function names its sequence, while a segment without a function shows whatever its sequencer has loaded.

### One frame

A **strip** holds a list of segments. `render(now)` draws one frame:

1. Clear the buffer to black.
2. For each segment in the list, and each of its pixels: work out the playhead, look up the color, apply brightness and gamma, and write the bytes.
3. Return the smallest hold.

**A frame depends on the segments and the time, and on nothing else.** Nothing is left over from the last frame, so a test calls `render()` with any time it likes and compares the buffer. Between two calls the library does not run at all.

**Segments may overlap, and the later one wins.** To flash an alert over a breathing background, add a second segment. While it is there it covers the first, and when it is removed the background is where it would have been all along, because nothing interrupted it.

### Non-goals

**A feature belongs in the library only if it needs something that exists only inside `render()`**: a pixel's place on the timeline, a color before it is cut to 8 bits, the order of painting, or the time of the next change. Everything else is a recipe. By that rule, or for the reason given, these are left out:

- **Reading the clock and driving the hardware.** The time goes in as a number and the colors come out as bytes, so a host test runs exactly the code the device runs.
- **State for each pixel.** The library's size and its memory do not depend on the length of the strip. An effect that builds on its own last frame, such as heat rising through a fire, keeps that memory in the application. Often it needs none: [`samples/flame`](../samples/flame/README.md) draws a fire from the time alone.
- **Blending and transparency.** A `ColorFn` can already blend two sequences with `Color::lerp`. In the strip, every color would have to carry an alpha.
- **Matrices.** A `ColorFn` gets the index of its pixel, and can turn it into a row and a column.
- **Playlists, and sequences that lead into others.** The application loads the next sequence when the last one has finished. Which one comes next is its decision.
- **Fading in from the color that is showing.** It takes [one fade built at run time](FEATURES.md#fading-to-a-new-color).
- **Limiting power.** The application can add up the buffer after `render()` and lower the brightness, and only it knows the supply.
- **Palettes looked up at run time.** A step holds its color. To change the colors of a sequence, build it again.
- **An endless sequence that waits in a start color until it reaches each pixel.** In an endless sequence a playhead before 0 wraps, and the static gradient, twinkle and `seek()` all depend on that.
- **Linear output.** [Gamma](#color) is part of what a color means here. A chip or a driver that applies a curve of its own would bend every level twice.
- **More than 8 bits per channel in the buffer.** The 16 bits inside the library are for blending, and 8 is what the common chips take.
- **A hook for drawing into the buffer.** What it drew would miss the stagger, brightness, gamma and the hold, and a `ColorFn` gets all four. The buffer is the application's own, so it can still draw in it after `render()`.

## Part 2: The decisions

### Priorities

When two good properties pull against each other, the higher one wins. Each has a price.

1. **Every pixel shows what the description says for this instant**, in the first frame and in a late one, before the start and after the end, and whichever way the animation runs. The price is a 64-bit clock, which an application with a 32-bit tick has to extend.
2. **There is one mechanism, and no list of effects.** The price is that the library remembers nothing about a pixel. An effect that builds on its own last frame keeps that memory in the application, and segments cover each other where they could have blended.
3. **A malformed animation does not compile, and nothing in the frame loop can fail.** The price is C++20, and two ways to finish a builder: `build_const()` and `build()`.
4. **The cost of a frame is bounded, low on a Cortex-M0, and measured.** The price is arithmetic written by hand, in place of a 64-bit remainder and a division by 65535.
5. **Flash and RAM are spent on the properties above.** Channels of 16 bits, for example, make a step 12 bytes. [`reports/`](../reports/) has the sizes for each release, and the cycles a frame takes.

### Time

**A clock reading is an `int64_t` of milliseconds, passed in as `now_ms`.** A 32-bit count of milliseconds wraps after 49.7 days, and an animation left running gets there. A 64-bit one never does, so the library has no wrap to handle. The price is that a platform with a 32-bit tick has to [extend it](FEATURES.md#the-clock).

**A 32-bit reading does not compile.** C++ would widen it to 64 bits without a warning, but the value would still wrap, and every animation would jump after seven weeks. This way the mistake shows in the first build.

**A playhead is an `int32_t`, with a sign because pixels look [before the start](#off-the-ends-of-the-timeline) of the timeline.** In 32 bits the pixel loop is cheap on every core. The price is a limit: a sequence, or one loop of an endless one, lasts at most 2^29 ms, about 6.2 days, and a pixel lags by at most 2.3 hours, so that every sum of the two fits.

### Sequences

**A sequence is stored at its own size, and played through a type that leaves the size out.** `SequenceBuf<N>` holds up to `N` steps. `Sequence` refers to a `SequenceBuf` of any size, and is what everything else takes. So a blink takes no more flash than its two steps need, the lookup is compiled once, and any sequencer plays any sequence. The price is a second type name, and an `N` at each builder.

**The rules are checked when a sequence is built, and never again.** The builder is the only thing that can put steps in a sequence, so every lookup can rely on them. `build_const()` checks a sequence that is known at compile time, and a broken rule is a compile error that names it. `build()` checks one made from user input, and returns an `Error`. The price is two ways to finish a builder.

**A sequencer refers to its sequence and never copies it.** Most sequences are known at compile time and sit in flash already. A copy would put them in RAM as well, in a slot as large as the longest one. The price is a lifetime: the sequence has to outlive its use. The usual way to get that wrong is to pass a temporary, and that does not compile.

### The sequencer

**It has one bit of state: the playhead follows the clock, or it stands still.** Paused and never played are the same condition. A sequencer with nothing to show has a sequence with no steps, and whether an animation has finished is a question about the [segment](#segments). With no other states there is no call that is wrong to make, so none of them can fail.

**It holds one time, not two.** While playing, that is the clock reading at which the playhead was 0. Otherwise it is where the playhead stands. With two there would always be one that is out of date.

### Segments

**A segment is copied onto the strip, and known there by its sequencer.** The application has a name for the sequencer already, because it has to start it. So `remove(seq)` and `finished(seq, now)` need no handle, no index and no search. The price is that segments sharing a sequencer are removed together, and that a segment changed under an overlay goes on top of it until the overlay is added again.

**Finished is asked of the pixels, not of the sequencer.** With a stagger the last pixel is `(count − 1) × pixel_delay` behind, so when the playhead passes the end of a wipe, most of the wipe is still to come. The segment is finished when every pixel holds forever, which is also right for a `ColorFn`, whose end cannot be calculated.

**Holding still is not finishing.** A paused segment holds forever too, and so does a static gradient, and removing either would blank the strip. Only a sequencer that is playing a finite sequence can finish.

**The strip never removes a finished segment by itself.** An alert that has flashed three times should go, and a wipe should stay and keep the strip lit. Nothing about the two segments tells them apart, so the application decides. The price is a check in the frame loop for each overlay.

**A negative `pixel_delay` is the mirror image of the positive one.** The last pixel leads, and pixel 0 is the furthest behind. Never use a negative number in `playhead − i × pixel_delay` as it is: every pixel after the first would look ahead of the playhead, and a wipe would start with most of its pixels past the end.

**A delay is given in milliseconds, or as a total to spread, and kept to 1/256 ms.** Milliseconds per pixel are a speed, and look the same on a strip of any length. A total is a fit, and puts one loop across the segment whatever its length. The fraction matters for the total. A loop of 1000 ms over a ring of 30 pixels gives each pixel 33.33 ms. In whole milliseconds the last pixel would be 43 ms from the first, where all other neighbors are 33 ms apart, and that shows as a seam. The price is that a delay with a fraction can only be given as a total.

**A delay that is too long is clamped, not refused.** Nobody checks the result of a setter, and a refusal would leave the segment with no stagger at all.

### The strip

**Brightness belongs to the strip, never to a segment or a sequencer.** It is applied together with gamma, so there is one number to look at when a pixel is dimmer than expected. The price is that two regions of one strip cannot be dimmed independently at run time. An animation that should always be dim is written in dimmer colors.

**Never add a flag that says nothing has changed.** It looks free, since the hold already says when the next change comes. But starting a sequencer or adding a segment changes the picture before the hold has passed, so the flag would need a change counter on everything that can be changed. The application made each of those calls, so it knows already.

**Nothing in the frame loop can fail.** A segment that runs past the end of the strip is clipped, and removing one that is not there does nothing. Only `add()` can refuse, when the list is full.

### Color

**A channel has 16 bits, and only the buffer has 8.** A slow fade between two dim colors crosses few 8-bit levels, and rounding on the way would show. The price is that a step takes 12 bytes, or 16 with the white channel.

**Gamma is always applied, after blending.** The eye sees a change in dim light far better than the same change in bright light. A fade that is even in emitted light seems to stay bright for most of its length and then snap off near the bottom. A table of 256 bytes bends every level onto a curve the eye reads as even. The price is at the dim end, where neighboring levels come out the same.

**Brightness is applied before gamma, so the knob is even to the eye as well.** A brightness of 128 looks about half as bright as 255. Applied after gamma, 128 would halve the light, which still looks about three quarters as bright, and most of the effect would be crowded in at the bottom of the range. The price is that it moves every color toward the dim end, where [dim colors go dark](FEATURES.md#brightness-and-gamma) and mixed ones shift in hue.

**White is a fourth channel, and the library never invents it.** Strips such as the SK6812 have a white LED in every pixel, and white is set, faded and dimmed like the other three. Never derive it from them. Moving the common part of red, green and blue over to white looks like one line of code, but the white LED has a color of its own, usually warmer, so the hue shifts by an amount that depends on the strip. An application that wants it can do it on the colors it builds, and tune it by eye. For the same reason `Color::hsv()` leaves white at 0.

### The pixel buffer

**The buffer belongs to the application.** It is the only thing that grows with the strip, and the driver needs it too.

**The bytes are in the order red, green, blue, and white, whatever the chip wants.** Chips disagree: a WS2812 takes green first. But the order is the last step on the way out and has nothing to do with color, so it belongs with the wiring, in the application or the platform. The price is one more pass over the buffer on some platforms. It can be done in place, because the bytes only move within their pixel.

**The Zephyr module does that step, and stops there.** Every Zephyr application would otherwise work out the same order from the same devicetree property. When to render, on which workqueue and how often stay the application's choice, and nothing in the library itself depends on Zephyr.

### The C++ around it

**C++20, mainly for two keywords.** `consteval` turns a malformed sequence into a compile error, and `constinit` lets a strip sit at file scope with no constructor running before `main()`.

**The library asks for the language standard and sets no compiler flag.** In a Zephyr build the compiler, the standard library, the optimization level and the warnings are Zephyr's to choose.

**It includes only `<cstdint>` and `<cstddef>`.** Zephyr's default C++ library has little more than those two, so with a third the library might not build there.

**The two settings are macros.** The white channel changes the layout of `Color`, and as a template parameter it would be on every type in the library. The number of segments a strip holds could be a parameter of `Strip` alone, but a slot takes only 16 bytes and a device has one or two strips, so the memory saved is not worth another parameter. The price is that all strips in an application are the same size.

**An application built with other settings than the library does not link.** The two would disagree about the size of a `Color`, and the application would show black or write past its buffer. The settings are part of the namespace, so the linker finds no match and names the ones it was asked for.

**There is no floating point, not even at compile time.** Many Cortex-M parts would link a software implementation of it. Integers also give the same result on every compiler, so the tests can compare whole frames with recorded hashes.

**It divides neither in 64 bits nor by 65535.** The first is a library call on every Cortex-M, and on a Cortex-M0 the second is one too, for every channel of every fading pixel. A loop position is found by long division in 32 bits, which takes the same time however long the device has been running, and a blend divides with an addition and a shift. The price is that this arithmetic is written by hand, in [`arithmetic.h`](../include/stripseq/arithmetic.h), and has to be tested on its own.

**Nothing runs before `main()`.** Every table and every sequence known at compile time is a constant in flash. A static initialized at run time costs a guard and a lock if it is inside a function. At file scope, it can be used before it has been initialized.
