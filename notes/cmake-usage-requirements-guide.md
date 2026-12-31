# Usage requirements: what `PUBLIC` actually means

*A from-first-principles guide to the CMake keyword that decides what your build tells the builds that depend on it.*

This is a teaching document, not project documentation. It explains what a CMake target really is, what the three keywords `PRIVATE`, `PUBLIC` and `INTERFACE` control, and why choosing the wrong one can cause a bug that neither the compiler nor the linker sees. It uses this repository — a small C++ library built three times over — as its running example, but nothing here is specific to it: the same rules govern every CMake project.

**The shape of this document:**

- **§1–§2** — the two ideas everything follows from: a build is a graph, and the keywords are edges on it rather than access control.
- **§3–§5** — what actually propagates, why the C++ standard travels as a *requirement* rather than a flag, and why warnings must not travel at all.
- **§6–§7** — the failure with no diagnostic: a definition that changes a type's layout, and the two checks this repo uses to give it one.
- **§8** — four exercises, two of which break the build on purpose.
- **§9–§10** — the model in a paragraph, and where to go next.

---

## 1. The mental model: a build is a graph of targets

The first thing to unlearn is the idea that a CMake file is a script that compiles files. It is a *description of targets* — libraries and executables — and of the edges between them. `add_library(stripseq STATIC ...)` does not compile anything; it declares a node. The compiler command line is generated much later, by walking the graph.

That distinction matters because most of what a target carries is not for the target itself. When something links `stripseq`, that consumer needs to know:

- Where the headers are
- what C++ standard they need
- which preprocessor definitions they were compiled under.

None of that is discoverable from the archive file. So a target carries it, and CMake calls it a **usage requirement**: a property that travels along an edge to whoever links you.

Everything in this guide is one question asked repeatedly: *does this property stop at the target, or travel to its consumers?*

## 2. The three keywords are not access control

`PRIVATE` and `PUBLIC` are borrowed words, and the borrowing is unfortunate — they have nothing to do with encapsulation. They name the two halves of every target-level property, and the third keyword names the case where only one half is used:

| Keyword | Applies when building this target | Applies to consumers |
| --- | --- | --- |
| `PRIVATE` | yes | no |
| `PUBLIC` | yes | yes |
| `INTERFACE` | no | yes |

`INTERFACE` looks exotic until you meet a header-only library, which is exactly the case it exists for: there is nothing to compile, so nothing applies "when building this target", but consumers still need the include directory. `doctest::doctest` is an `INTERFACE` target of precisely this kind — see [`dependencies-guide.md`](dependencies-guide.md) §2.

The useful way to read a line is as a sentence about reach. `target_include_directories(stripseq PUBLIC include/)` says *"I compile with this on my include path, and so does anyone who links me."* `target_compile_options(stripseq PRIVATE -Wall)` says *"I compile with this, and it is nobody else's business."*

## 3. What propagates

Four properties carry the keywords, and they are the four that matter:

- **Include directories** — `target_include_directories`. Almost always `PUBLIC` for a library with headers: consumers compile those headers, so they need the path. This repo's `include/` is the prefixed directory that makes consumers write `#include <stripseq/strip.h>`.
- **Compile definitions** — `target_compile_definitions`. This is the interesting one, because a definition can change what the headers *mean*. §6 is entirely about that.
- **Compile features** — `target_compile_features`. A language-level requirement rather than a flag; §4.
- **Linked libraries** — `target_link_libraries`. `PUBLIC` here means "and my consumers link it too", which is how a dependency of a dependency reaches the final executable without anyone naming it twice.

Include directories are also the nearest thing CMake has to real access control, because a header nobody's include path reaches cannot be included. This repo uses that for its one internal header. `to_bytes()`, the conversion `Strip` calls, is declared in `src/color_internal.h` rather than under `include/`: the library's sources include it with quotes and find it beside them with no include directory at all, so it never becomes part of the library's interface. The tests need it too, and get it by the narrowest edge there is — `target_include_directories(${exe} PRIVATE ${PROJECT_SOURCE_DIR}/src)` on each test executable, in `cmake/stripseq_variant.cmake`. Putting `src/` on the library as `PUBLIC` would have worked as well, and handed every consumer the internal header along with it.

**Compile options** — `target_compile_options` — take the keywords as well, and are the one property that should almost always be `PRIVATE`; §5.

## 4. `cxx_std_20` is a requirement, not a flag

There are two ways to ask for C++20, and only one of them composes:

```cmake
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++20")   # a flag: last writer wins
target_compile_features(stripseq PUBLIC cxx_std_20)    # a requirement: CMake reconciles
```

The first is a string appended to a command line. If a consumer already asked for C++23, the two now fight, and which wins depends on argument order — a coin flip decided by the generator. The second states a *minimum*: CMake takes the maximum of everything requested across the graph and emits one `-std=` flag. A consumer on C++23 stays on C++23 and this library still compiles.

`PUBLIC` is right here for a reason worth saying out loud: the requirement is a property of the **headers**, not of the `.cpp` files. `SequenceBuilder::build_const()` is `consteval`, so any translation unit that includes `stripseq/sequence.h` needs C++20 whether or not it ever links the archive.

This is also the *only* thing this library says about the toolchain. That is a project ground rule rather than a CMake rule: Zephyr owns the compiler, the standard library, the optimisation level and the warning set for anything built inside it, so the library sets no `-O`, no `-fno-exceptions`, no `CMAKE_CXX_FLAGS`. Where those flags legitimately live is the subject of [`cross-compiling-guide.md`](cross-compiling-guide.md) §3.

## 5. Warnings are `PRIVATE`, and so is everything opinionated

A warning set is a statement about how *you* want to be told about your own code. Propagating it means a consumer who linked your library suddenly gets `-Wshadow` diagnostics from their own source, which they did not ask for and cannot easily remove.

This repo goes one step further and puts its warnings behind `PROJECT_IS_TOP_LEVEL`, a variable that is true only when this project is the one being built directly, rather than pulled in by someone else's `add_subdirectory`:

```cmake
if(PROJECT_IS_TOP_LEVEL)
    set(STRIPSEQ_WARNINGS -Wall -Wextra -Wpedantic -Wshadow
        -Wconversion -Wsign-conversion -Wundef)
    target_compile_options(stripseq PRIVATE ${STRIPSEQ_WARNINGS})
endif()
```

Two mechanisms, two different jobs, and it is worth keeping them apart: `PRIVATE` stops the flags travelling *along an edge*, and `PROJECT_IS_TOP_LEVEL` stops the whole opinion existing when we are not the main project. The same guard is what makes `STRIPSEQ_BUILD_TESTS` default to off for a consumer, so nobody builds our test suite by accident.

## 6. The failure with no diagnostic

Now the case this whole guide exists for.

This library has a build-time macro, `STRIPSEQ_WHITE_CHANNEL`, that adds a fourth channel to `Color`:

```cpp
struct Color {
    uint16_t r, g, b;
#if STRIPSEQ_WHITE_CHANNEL
    uint16_t w;
#endif
    static constexpr Color rgb(uint16_t r, uint16_t g, uint16_t b);
};
```

`sizeof(Color)` is 6 or 8 depending on a `-D` on the command line. Suppose the definition is passed `PRIVATE` to the library and the tests are compiled without it. Then the library was built believing `Color` is eight bytes and the tests believe it is six. Ask yourself which tool notices.

The compiler cannot: it sees one consistent world per translation unit, and each of them *is* internally consistent. The linker cannot either, and the reason is specific. C++ name mangling encodes a function's *signature* — its name, its parameter types, its class — but nothing about the layout of those types. A function that takes a `Color` mangles to the same string whether or not the class carries a fourth member, so the reference and the definition match and the link succeeds.

What you get is a program in which one half writes eight-byte colors into an array the other half indexes by six, and the symptom is corruption somewhere unrelated to the mistake. §8's Exercise 2 builds one in two short files: it compiles without a warning, links, and reads the wrong color. That is why the one-word fix — `PUBLIC` rather than `PRIVATE` — is worth an entire guide:

```cmake
target_compile_definitions(${lib} PUBLIC ${ARGN})
```

## 7. Catching it anyway

`PUBLIC` is correct, but "correct and unchecked" is a poor place to leave something with no diagnostic. There are two ways for a definition to go astray, and each needs its own check.

**It reached one side and not the other: put it in the names.** This is §6's failure, and the consumer's build is where it happens, out of reach of any test here. The linker missed it because the names were the same, so the fix is to make them differ. `include/stripseq/config.h` builds a namespace name out of the settings, and every public header opens it:

```cpp
namespace stripseq::inline STRIPSEQ_SETTINGS {      // rgb_4_segments, or rgbw_4_segments, …
```

`inline` means the members can be used as if they were declared in the namespace around it, so everyone goes on writing `stripseq::Strip`. The mangled name has the full path in it, though. An application compiled for RGBW asks the linker for `stripseq::rgbw_4_segments::Strip::render`, a library compiled for RGB defines `stripseq::rgb_4_segments::Strip::render`, and the link stops with a message that names the settings. The C++ standard library does the same: `std::__1` in libc++ is an inline namespace carrying the version of its layouts. A check that the link really fails runs whenever this project is configured, in `stripseq_check_settings()` ([`testing-guide.md`](testing-guide.md) §7 explains how a build can test for a failure).

**It reached neither side: get the expectation from somewhere else.** Lose the line `target_compile_definitions(${lib} PUBLIC ${ARGN})` from the variant helper, and both halves are built at the defaults. They agree, so they link. The obvious test does not notice either: a suite that asks whether `sizeof(Color)` fits `STRIPSEQ_WHITE_CHANNEL` is *self-consistently wrong*, and passes.

Catching that needs a second source of truth that does not travel the same edge. This repo's variant helper hands the test target the same definitions again, renamed, straight onto the executable:

```cmake
set(expect "")
foreach(def IN LISTS ARGN)
    string(REPLACE "STRIPSEQ_" "STRIPSEQ_EXPECT_" renamed "${def}")
    list(APPEND expect ${renamed})
endforeach()
target_compile_definitions(${exe} PRIVATE ${expect})
```

and `tests/layout.cpp` compares the two:

```cpp
#ifdef STRIPSEQ_EXPECT_WHITE_CHANNEL
static_assert(STRIPSEQ_WHITE_CHANNEL == STRIPSEQ_EXPECT_WHITE_CHANNEL, STRIPSEQ_PROPAGATION_MSG);
#endif
```

The macro arrives through the mechanism being tested, and the expectation through a path that bypasses it. If the mechanism breaks, the two disagree and the build stops with a message naming the file and the fix. That includes §6's failure, which this check reports before the linker gets a say. The `#ifdef` guard is what lets the `default` variant — which passes no definitions at all — skip the check honestly rather than assert against a value nobody supplied.

The general shape is worth keeping: **to test a mechanism, get your expectation from somewhere the mechanism cannot reach.**

---

## 8. Exercises

Four, all on the host, seconds each. Two work by breaking the build on purpose; each says what to revert.

```sh
./scripts/build.sh          # into ./build
```

### Exercise 1 — Read the propagation off the generated build

*Demonstrates §2 and §3: usage requirements are resolved into ordinary command-line flags.*

```sh
ninja -C build -t commands stripseq_rgbw | grep -oE '\-DSTRIPSEQ_[A-Z_]+=[0-9]+' | sort -u
ninja -C build -t commands tests_rgbw    | grep -oE '\-DSTRIPSEQ_[A-Z_]*[A-Z_]+=[0-9]+' | sort -u
```

```
-DSTRIPSEQ_WHITE_CHANNEL=1

-DSTRIPSEQ_EXPECT_WHITE_CHANNEL=1
-DSTRIPSEQ_WHITE_CHANNEL=1
```

The library was given one definition. The test executable was never given `STRIPSEQ_WHITE_CHANNEL` directly — it arrived by propagation, which is the edge in §2 made visible. `STRIPSEQ_EXPECT_WHITE_CHANNEL` is the second path from §7. Now count the same flags on the `default` variant:

```sh
ninja -C build -t commands stripseq_default | grep -c 'DSTRIPSEQ_'
```

```
0
```

**Proves:** the `default` variant compiles with no definitions at all, so `config.h`'s `#ifndef` values are exercised *as* defaults rather than being shadowed by an explicit copy of themselves.

### Exercise 2 — Two sizes, one name

*Demonstrates §6 and §7: mangling encodes names, not layouts, so put the setting in the name.*

Outside the repository, three files: a type with an optional member, a library that reads it, and an application that calls the library.

```sh
mkdir -p /tmp/stripseq-lab && cd /tmp/stripseq-lab
```

```cpp
// color.h
#include <cstdint>

struct Color {
    uint16_t r, g, b;
#if WHITE
    uint16_t w;
#endif
    static unsigned second_red(const Color* colors);
};
```

```cpp
// lib.cpp
#include "color.h"

unsigned Color::second_red(const Color* colors) { return colors[1].r; }
```

```cpp
// app.cpp
#include <cstdio>
#include "color.h"

int main() {
    const Color colors[2] = {{10, 20, 30}, {40, 50, 60}};
    std::printf("red of the second color: %u\n", Color::second_red(colors));
}
```

Compile the library with the white channel and the application without:

```sh
c++ -std=c++20 -Wall -Wextra -DWHITE=1 -c lib.cpp
c++ -std=c++20 -Wall -Wextra -DWHITE=0 -c app.cpp
nm lib.o app.o | grep second_red
c++ app.o lib.o -o app && ./app
```

```
0000000000000000 T __ZN5Color10second_redEPKS_
                 U __ZN5Color10second_redEPKS_
red of the second color: 50
```

The second color's red is 40. The library stepped over eight bytes to reach it, the application had laid the colors out six bytes apart, and what it found there was green. No tool said a word: the name defined (`T`) and the name wanted (`U`) are the same.

Now put the setting in the name. In `color.h`, add above `struct Color`:

```cpp
#if WHITE
#define SETTINGS rgbw
#else
#define SETTINGS rgb
#endif

inline namespace SETTINGS {
```

and close it with a `}` after the struct. Neither `.cpp` file changes. Run the same commands:

```
Undefined symbols for architecture arm64:
  "rgb::Color::second_red(rgb::Color const*)", referenced from:
      _main in app.o
ld: symbol(s) not found for architecture arm64
```

Compile `app.cpp` with `-DWHITE=1` as well, and it links and prints 40.

**Proves:** the linker compares names and nothing else. Two halves that disagree about a layout link unless the disagreement is in the name, and an inline namespace puts it there without changing a line of the code that uses it.

### Exercise 3 — Break `PUBLIC` and read the error

*Demonstrates §7: the second path puts the mistake in words.*

Back in the repository: in `cmake/stripseq_variant.cmake`, change `target_compile_definitions(${lib} PUBLIC ${ARGN})` to `PRIVATE`:

```sh
cmake --build build --target tests_rgbw
```

```
tests/layout.cpp:29:15: error: static assertion failed due to requirement '0 == 1':
The variant's definitions did not reach the tests. Check that
target_compile_definitions in cmake/stripseq_variant.cmake is PUBLIC.
```

Note what the diagnostic is: a `static_assert` this repo wrote on purpose. Now comment out `target_compile_definitions(${exe} PRIVATE ${expect})` in the same file, which is what supplies the 1 in that message, and build again:

```
Undefined symbols for architecture arm64:
  "stripseq::rgb_4_segments::Strip::remove_all()", referenced from:
      …
```

The tests compile now, and the linker stops them. **Revert both changes.**

**Proves:** the mistake is one word, and there are two checks behind it. The names stop it for every consumer, in the linker's terms; the second path stops it here, one step earlier, and says which line to fix.

### Exercise 4 — A setting that reached nobody

*Demonstrates §7: why the expectation has to come from outside the mechanism.*

Comment out both calls in the same file: `target_compile_definitions(${lib} PUBLIC ${ARGN})`, so the variant's definition goes nowhere, and `target_compile_definitions(${exe} PRIVATE ${expect})`, so nothing remembers that it should have.

```sh
cmake --build build --target tests_rgbw && ./build/tests_rgbw | tail -1
```

```
[doctest] Status: SUCCESS!
```

Every case passes, in a binary called `tests_rgbw` that has no white channel anywhere in it. The library and the tests agree with each other, so there is nothing for the linker to object to, and `a pixel takes four bytes with the white channel and three without` checks three bytes and is satisfied. Restore the second call alone and build again: the message from Exercise 3 is back. **Revert both changes** and rebuild.

**Proves:** a test that derives its expectation from the same macros it is checking cannot fail. Self-consistency is not verification.

---

## 9. The model in one paragraph

A CMake build is a graph of targets, and most of what a target carries is aimed at whoever links it: include directories, compile definitions, language requirements, and its own dependencies. `PRIVATE`, `PUBLIC` and `INTERFACE` are not access control but reach — build-me, build-me-and-my-consumers, consumers-only — and choosing correctly is mostly a question of whether the property is visible in the headers. Include directories and anything that changes what a header *means* are `PUBLIC`; the C++ standard travels as a *feature* rather than a flag so consumers can reconcile it upward; warnings and optimisation are `PRIVATE` and ideally guarded by `PROJECT_IS_TOP_LEVEL`, because they are opinions about your own code. The keyword matters most where getting it wrong is silent: a definition that changes a type's layout produces two internally consistent halves whose symbols mangle identically, so neither the compiler nor the linker can object. Building the setting into the names, through an inline namespace, makes the linker object when the two halves differ. When a setting reached neither half there is no difference to see, and the only defence is a check whose expectation reaches it by a path the broken mechanism does not control.

## 10. Where to go next

- **[`build-variants-guide.md`](build-variants-guide.md)** — the direct sequel: given that a layout-changing macro cannot be shared, what does a build that supports several of them look like? It is where the `stripseq_add_variant` helper quoted above is explained end to end.
- **[`dependencies-guide.md`](dependencies-guide.md)** — the same graph, extended to targets you did not write: imported targets, `INTERFACE` libraries, and where `doctest::doctest` comes from.
- **[`cross-compiling-guide.md`](cross-compiling-guide.md) §3** — the other half of §4's rule: if the library sets no flags, who does?
- **`cmake/stripseq_variant.cmake` and the root `CMakeLists.txt`** — two short files, and after this guide they should read as prose.
- **CMake's own documentation on [`cmake-buildsystem(7)`](https://cmake.org/cmake/help/latest/manual/cmake-buildsystem.7.html)** — the reference half of §3, with the full list of properties that carry usage requirements.
