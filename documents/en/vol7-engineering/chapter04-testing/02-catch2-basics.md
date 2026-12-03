---
title: "Catch2 Basics"
description: "The same tiny add/join library, walked from TEST_CASE and REQUIRE through SECTION, tags and floating-point comparison: the -s output, --list-tests, ctest -N and the floating-point failure expansion all come from real runs, and we explain the split between REQUIRE and CHECK and why SECTION makes a test case run twice"
chapter: 7
order: 2
tags:
  - host
  - cpp-modern
  - intermediate
  - 实战
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 20
prerequisites:
  - "vol7 ch04 01: Choosing a test framework"
  - "vol7 ch02 02: FetchContent and CPM.cmake"
  - "vol7 ch00 04: CMakePresets.json — from old-style cmake -D to a reproducible --preset"
related:
  - "Choosing a test framework"
  - "FetchContent and CPM.cmake"
  - "Modern CMake project structure: how to lay out directories, how to split CMakeLists"
translation:
  source: documents/vol7-engineering/chapter04-testing/02-catch2-basics.md
  source_hash: b695dbce063d038076e0da3f22bb7b0d05d6119466dd07211382dd2a7d231bd2
  translated_at: '2026-12-03T16:17:10+00:00'
  engine: deepseek-flash
  token_count: 5008
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# Catch2 Basics

The previous article, [Choosing a Test Framework][prev], put three frameworks side by side, compared build cost, compared failure messages, and gave a call on which to pick per scenario. This one doesn't compare any more — we're actually going to write tests. Every example later in this volume uses Catch2, so from here on down that's the path we walk.

The carrier is still that tiny `add`/`join` library. `add` adds two integers, `join` concatenates two strings; header plus implementation comes to a dozen-odd lines. The example sits in `code/examples/vol7/testing/catch2-basics/`, and most of the code printed in this article is copied verbatim from there, so you can follow along against the directory. The floating-point comparison gets its own throwaway test file, not in the examples directory; we give that one on its own in the body.

In the example, `tests.cpp` and `calc.cpp` compile into the same executable, `calc.h` sits in that same directory, and `#include "calc.h"` finds it by relative path. Tests and the code under test in one directory means whichever side we edit, we don't have to move house.

The CMake hookup and `catch_discover_tests` were finished off in the previous article, so this one won't reprint the CMakeLists. The executable is called `tests`, and the only line worth repeating is the link line:

```cmake
target_link_libraries(tests PRIVATE Catch2::Catch2WithMain)
```

`Catch2WithMain` drags `main` in with it, so we don't write our own when writing test files. The FetchContent declaration, pinning the version with `GIT_TAG` — see [FetchContent and CPM.cmake][fetch-cpm]; not reprinted here either.

In this article we walk through the few things that go into writing tests: how a test case starts, how to write assertions, how a section makes a test case run twice, how tags filter, and why floating-point comparison needs a different spelling. Each piece comes with one measured run, commands and output transcribed as they were, and the things that vary — paths, seeds — are all collected at the end.

## The first test case: TEST_CASE and REQUIRE

Let's start with the first test case. The first few lines of the test file plus the first test case, `#include`s and all, copied verbatim:

```cpp
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "calc.h"

TEST_CASE("add handles positive numbers", "[add]") {
    REQUIRE(add(2, 3) == 5);
    CHECK(add(0, 0) == 0);
}
```

We write `tests.cpp` and keep the four headers, one per thing we use. `catch_test_macros.hpp` brings `TEST_CASE`, `REQUIRE`, `CHECK` — all three macros, every test case needs it. `catch_approx.hpp` gives floating-point comparison, `<vector>` is for the `std::vector` in `vector sizing` later, and `calc.h` is our own library. One extra include you don't use is one extra compile dependency; we add headers as we use them.

Let's read the test name: the whole string `"add handles positive numbers"`, spaces included, doesn't have to be a legal C++ identifier. In the Catch2 docs both `test name` and `section name` are free-form quoted strings; write the name as a human sentence and it reads better when something fails.

The second string, `"[add]"`, is a tag, for grouping — we'll expand on that when we get to tags.

`TEST_CASE` registers itself: write however many in the file, and that many exist at runtime, no registering anywhere else, no `main` to write. When `REQUIRE` fails, Catch2 prints both sides of the expression, then aborts the current test case — the assertions after it don't run, and the next test case still runs. We'll test that behavior in the next section.

Let's look at the difference between `assert` and `REQUIRE`: `assert` only says that some line didn't hold, while `REQUIRE` records both the left and right side of `add(2, 3) == 5` and shows them both when it prints. Catch2 calls this expression decomposition, and it pulls it off with overloaded comparison operators, not with diagnostics from the compiler.

Once built, we run it, and the end is this one line:

```text
All tests passed (10 assertions in 5 test cases)
```

10 assertions, 5 test cases. Put 10 and 5 together: the numbers don't match, and there are two layers to why. A test case can hold several assertions — `add handles positive numbers` carries two. `vector sizing` also carries `SECTION`s, so one test case runs twice. How the 10 assertions split across the 5 test cases becomes clear once we've gone through the section part.

The default output we see only reports failures; passing assertions don't print. Day to day, running tests mostly gets you a single summary line; to see every passing assertion you add `-s`. Those `PASSED:` blocks in the SECTION part are what `-s` prints.

## REQUIRE stops, CHECK keeps going

You only see the difference between the two macros once an assertion actually fails. We write the expected value of `add(2, 3)` as 6, put one in each of two test cases, one with `CHECK` and one with `REQUIRE`, and after each put another `CHECK` that will pass. This test file didn't go into the examples directory; it builds to the executable `fail_tests`. Running it looks like this — commands and output transcribed, except the seed line and the wavy line between it and the banner:

```terminal
$ ./build/fail_tests
Randomness seeded to: 3610317970

fail_tests is a Catch2 v3.16.1 host application.
Run with -? for options

-------------------------------------------------------------------------------
check keeps the case running
-------------------------------------------------------------------------------
/tmp/catchbasic/fail.cpp:5
...............................................................................

/tmp/catchbasic/fail.cpp:6: FAILED:
  CHECK( add(2, 3) == 6 )
with expansion:
  5 == 6

-------------------------------------------------------------------------------
require stops the case
-------------------------------------------------------------------------------
/tmp/catchbasic/fail.cpp:10
...............................................................................

/tmp/catchbasic/fail.cpp:11: FAILED:
  REQUIRE( add(2, 3) == 6 )
with expansion:
  5 == 6

===============================================================================
test cases: 2 | 2 failed
assertions: 3 | 1 passed | 2 failed
```

Passing assertions don't print by default, so all we see in this output is two `FAILED:` blocks. The `CHECK` case didn't stop; the `CHECK` after it ran before the case wrapped up, so it logged one failure and one pass. The `REQUIRE` case stopped at the failure, so the `CHECK` after it never ran. In this run the REQUIRE case came last, with no test case after it, so "the next test case still runs" isn't visible in this output. Run it again and the order may swap around.

The Catch2 assertion docs put it bluntly: the `REQUIRE` family of macros tests an expression and aborts the test case on failure. The `CHECK` family is equivalent, but the same test case keeps executing after a failed assertion — good for a run of independent checks, where seeing all the results beats stopping at the first failure. Flip that around and you have the difference we just described.

Let's reconcile the summary line: 3 assertions = 2 from the `CHECK` case + 1 from the `REQUIRE` case; the `CHECK` after the `REQUIRE` never entered the count. That's what `assertions: 3 | 1 passed | 2 failed` records.

The two macros fail the same way: one `FAILED:` line plus one `with expansion:` line. `5` is what `add` computed, `6` is the expected value we wrote.

How to choose: use `CHECK` for independent checks, so one run shows you all the results. Use `REQUIRE` when later checks depend on an earlier one holding — if the earlier one doesn't hold, a few more failures on a false premise mean nothing. Don't make everything `REQUIRE`: a test case up to its tenth assertion, and once the first one breaks the other nine don't run, so fixing it means nine round trips.

## SECTION: one test case, two runs

setup is the preparation code outside the `SECTION`s, shared by several of them. Whoever writes the test puts the shared setup outside, and each `SECTION` reruns it, so the test case also starts over from the top. `vector sizing` in the example is written that way, copied verbatim:

```cpp
TEST_CASE("vector sizing", "[sections]") {
    std::vector<int> v = {10, 20, 30};
    REQUIRE(v.size() == 3);
    SECTION("resize bigger") {
        v.resize(5);
        CHECK(v.size() == 5);
    }
    SECTION("reserve bigger") {
        v.reserve(10);
        CHECK(v.size() == 3);
        CHECK(v.capacity() >= 10);
    }
}
```

Where `v` sits matters a lot in this test case. It's built outside the `SECTION`s, and `REQUIRE(v.size() == 3)` is outside too, so both `SECTION`s are seen to start from that premise.

The two `SECTION`s change different things, so let's look at each. `resize(5)` changes the element count, which becomes 5. `reserve(10)` only reserves capacity; the count is still 3, and then it checks the capacity is at least 10. The `CHECK`s in the two blocks measure exactly those two things.

The two blocks sit in one `TEST_CASE`, so it looks like they run in order. They don't. We add `-s` so passing assertions print too, and the blocks `vector sizing` occupies in the output look like this (the other test cases' blocks from the same run are omitted):

```text
-------------------------------------------------------------------------------
vector sizing
-------------------------------------------------------------------------------
/tmp/catchbasic/tests.cpp:21
...............................................................................

/tmp/catchbasic/tests.cpp:23: PASSED:
  REQUIRE( v.size() == 3 )
with expansion:
  3 == 3

-------------------------------------------------------------------------------
vector sizing
  resize bigger
-------------------------------------------------------------------------------
/tmp/catchbasic/tests.cpp:24
...............................................................................

/tmp/catchbasic/tests.cpp:26: PASSED:
  CHECK( v.size() == 5 )
with expansion:
  5 == 5

-------------------------------------------------------------------------------
vector sizing
-------------------------------------------------------------------------------
/tmp/catchbasic/tests.cpp:21
...............................................................................

/tmp/catchbasic/tests.cpp:23: PASSED:
  REQUIRE( v.size() == 3 )
with expansion:
  3 == 3

-------------------------------------------------------------------------------
vector sizing
  reserve bigger
-------------------------------------------------------------------------------
/tmp/catchbasic/tests.cpp:28
...............................................................................

/tmp/catchbasic/tests.cpp:30: PASSED:
  CHECK( v.size() == 3 )
```

We count the headings: `vector sizing` appears four times, twice as a test-case header without a section name, twice as a section header with `resize bigger` / `reserve bigger`. `REQUIRE( v.size() == 3 )` appears twice, expanding to `3 == 3` both times. Each pass enters only one `SECTION`; it takes both passes together for both `SECTION`s to have run.

Here's the sentence from the Catch2 tutorial:

> For each `SECTION` the `TEST_CASE` is **executed from the start**.

Flip it: for every `SECTION`, the `TEST_CASE` executes from the beginning. The setup is written outside the `SECTION`s, so every pass rebuilds `v`, and each `SECTION` gets its own fresh container. The previous `SECTION` changing the element count to 5 doesn't reach the next `SECTION`. There's no dependency between the two `SECTION`s; swap the order and the result is the same.

The excerpt above stops at the `CHECK( v.size() == 3 )` on `tests.cpp:30`; `reserve bigger`'s second `CHECK( v.capacity() >= 10 )` isn't printed, so we only see its first one. The cutoff doesn't affect the earlier lines — both `REQUIRE`s are inside this passage.

So we can't use sections as if/else. if/else takes one branch; `SECTION` runs both, twice. That's why `vector sizing` runs twice and its assertion count goes up: two `REQUIRE`s plus three `CHECK`s is 5, so it accounts for 5 of the 10 assertions. The other four test cases add another 5, and 5 plus 5 is the 10 in that summary line at the start.

## Tags group test cases

We run `--list-tests`, which lists every test case, name followed by tags:

```text
All available test cases:
  join builds one string
      [join]
  add handles negative numbers
      [add]
  vector sizing
      [sections]
  floating point sums
      [float]
  add handles positive numbers
      [add]
5 test cases
```

5 test cases, four kinds of tag: `[join]`, `[add]`, `[sections]`, `[float]`. The two `add` cases share `[add]`; the rest have one each. Look at the listed order — it isn't the order they're written in the file; why is in the reproducibility part at the end.

Tags go in the second parameter of `TEST_CASE`. Against the Catch2 docs:

> The optional _tags_ argument is a quoted string containing one or more tags enclosed in square brackets

Flip it: the optional `tags` argument is a quoted string containing one or more tags in square brackets. However many tags a case has, they all go inside the same pair of quotes; `TEST_CASE( "D", "[widget][gadget]" )` in the docs is a case with two. Within one executable, the combination of test name and tags has to be unique. Same name with different tags can coexist; only an exact duplicate of the whole combination gets reported.

Tag names are case-insensitive, tags can contain spaces, and on the command line you wrap them in quotes to pass them in. So don't agonize over case when you name tags.

We run by tag: `./build/tests "[add]"`, output:

```text
Filters: [add]
Randomness seeded to: 937334518
===============================================================================
All tests passed (3 assertions in 2 test cases)
```

Count it: two cases, three assertions. Under `[add]` are `add handles positive numbers` and `add handles negative numbers`; the first has two assertions, the second one, 3 total.

::: warning Quote the filter argument
`[add]` means something to the shell: a bracket encloses a character set. Without quotes the shell may rewrite it to a matching filename, and what Catch2 receives isn't `[add]`. We write `./build/tests "[add]"` — the shell eats the quotes, and what goes in is still the brackets.
:::

Now the CTest side, which sees another layer. Following on from the `catch_discover_tests` in the previous article, the build runs the test binary once and registers each `TEST_CASE` as one CTest test. `ctest -N` lists without running:

```text
Test project /tmp/catchbasic/build
  Test #1: add handles negative numbers
  Test #2: add handles positive numbers
  Test #3: floating point sums
  Test #4: join builds one string
  Test #5: vector sizing

Total Tests: 5
```

Count: 5 tests. `vector sizing` is registered only once, even though it runs twice in one pass. `SECTION` isn't counted as a separate test — CTest's granularity is the `TEST_CASE`. Run it:

```text
100% tests passed out of 5

Total Test time (real) =   0.01 sec
```

`100% tests passed out of 5` — all five pass. If one breaks, the `ctest` number matches the name `-N` listed, so we don't have to go dig through the test binary.

Let's be clear about the division of labor: tags are for grouping runs, CTest's granularity is the `TEST_CASE`. Tags are Catch2's own command-line argument; CTest runs case by name, one test each. Two systems, each covering its own stretch.

## Why floating-point comparison switches to Approx

The floating-point case is three lines in the example; verbatim:

```cpp
TEST_CASE("floating point sums", "[float]") {
    CHECK(0.1 + 0.2 == Catch::Approx(0.3));
}
```

`Catch::Approx` comes from `catch_approx.hpp` — the `#include <catch2/catch_approx.hpp>` at the top of the file. Swap `Catch::Approx(0.3)` for a bare `0.3` and the same addition stops passing. The Catch2 docs have a note on `Approx`: new code shouldn't use it; the floating-point matcher is recommended (the framework's family of approximate-comparison spellings). This article borrows `Approx` only to recognize approximate comparison; new code should switch to a matcher per the docs, and the exact spelling is planned for the Advanced Techniques article. We write another throwaway test file, build `float_tests`, called the probe file below, with two test cases each doing 0.1 + 0.2 once, one compared bare and one with `Approx`. The probe file is written temporarily, not in the examples directory; contents:

```cpp
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

TEST_CASE("direct float compare", "[floatfail]") {
    CHECK(0.1 + 0.2 == 0.3);
}

TEST_CASE("approx float compare", "[floatok]") {
    CHECK(0.1 + 0.2 == Catch::Approx(0.3));
}
```

The failure block (the passing case doesn't print, omitted):

```terminal
$ ./build/float_tests
Randomness seeded to: 2281737707

float_tests is a Catch2 v3.16.1 host application.
Run with -? for options

-------------------------------------------------------------------------------
direct float compare
-------------------------------------------------------------------------------
/tmp/catchbasic/floatfail.cpp:4
...............................................................................

/tmp/catchbasic/floatfail.cpp:5: FAILED:
  CHECK( 0.1 + 0.2 == 0.3 )
with expansion:
  0.30000000000000004 == 0.29999999999999999

===============================================================================
test cases: 2 | 1 passed | 1 failed
assertions: 2 | 1 passed | 1 failed
```

Read the `with expansion` line: `0.30000000000000004 == 0.29999999999999999`. The left is the double 0.1 + 0.2 computes to, the right is the double the literal 0.3 stores as — neither is the mathematical 0.3.

We printed both with `%.17g` in `/tmp`; the two values are exactly adjacent doubles, differing in the lowest bit. In hex, 0.3 stores as `0x1.3333333333333p-2` and the sum stores as `0x1.3333333333334p-2`. The lowest bit differs, and in decimal that's the long string.

The problem isn't the framework. Look at the three numbers: 0.1, 0.2, 0.3 all fail to store exactly in binary floating point; the addition carries the error along, the result and the literal aren't equal, and that's a property of floating point itself. Change framework, change language, the difference is still there.

When the two values happen to be the same double, `==` still holds, so `Approx` isn't mandatory for every floating-point comparison. Pick the spelling by where the value comes from: comparing a computed value against a literal, use `Approx`.

`Catch::Approx(0.3)` relaxes equality to approximate, and the same addition passes. The framework doesn't judge whether the tolerance is sensible for you; what it does is print both actual values so you can see where they differ.

We do one comparison here; how to tune the tolerance, how to choose relative versus absolute, are in the `Approx` docs — look it up when you hit it later.

## Organizing your tests

Write test names as a sentence. A name like `add handles positive numbers` tells you which behavior broke without going back to the source. Names like `test1`, `test2` are legal too, but on failure you have to go match them against the source. The name is a free-form quoted string — spaces and case are yours; just settle on one convention per team.

Splitting files by unit under test and splitting test executables are two ends of the same thing. In the example `add` and `join` sit in one `tests.cpp`; the library is that small, and one `tests` executable holds it. As the project grows, one test file per module, one executable per group of source files, and one `catch_discover_tests` call per executable — that's one more group of cases in CTest.

For local debugging, three paths are enough: a full run with no arguments, a run by tag, and running a single `SECTION` via `-c` with the name. `-c` isn't measured in this article, so no output; the usage is per the command-line docs.

Group tags by feature, not by file. `[add]`, `[join]`, `[float]` each filter out a group; change the addition and run `./build/tests "[add]"`, nothing else runs. Choose the granularity by the scope you want to run when you change code; it needn't map one-to-one to files or directories.

The rest of this chapter is planned as three more articles: advanced techniques, mock and test isolation, coverage and embedded testing — see the [chapter index][ch04-index].

## On reproducible output

Test execution order changes every run. Catch2 has defaulted to a random order since 3.9.0; that `Randomness seeded to: 3610317970` line at the top is this run's seed, a new number each run. So the order of the `-s` blocks and of the `--list-tests` listing floats; if your run's order differs from here, that's normal.

What doesn't change is these numbers; count them. 10 assertions, 5 test cases, `[add]` filtering to 2 cases and 3 assertions, `ctest -N` listing 5, `ctest` reporting `100% tests passed out of 5` — all of those follow the source, not the seed.

The paths are the build directory at the time. `/tmp/catchbasic/tests.cpp` was where the source sat at that moment, `/tmp/catchbasic/build` the build tree; yours is your own directory. Filenames and line numbers come from the source; leave the source alone and `tests.cpp:21`, `tests.cpp:23` don't move.

The `Total Test time (real) = 0.01 sec` at the end of `ctest` also follows the machine and its load. How much of that 0.01 second is process startup we didn't measure separately, so don't take it as a performance number.

Let's say what we omitted. In the two failure outputs for fail_tests and float_tests we dropped only the wavy line Catch2 prints between the seed line and the banner; everything else is verbatim — test names, assertion text, expansion values, summary lines, not a line changed. The `-s` excerpt in the SECTION part stops at the `CHECK` on `tests.cpp:30`; the other test cases' blocks aren't printed.

## The accompanying example

Let's go through the examples directory. `code/examples/vol7/testing/catch2-basics/` has four files plus a README. `calc.h` declares `add` and `join`, `calc.cpp` is one `return a + b` each, `tests.cpp` is the test file this article copies verbatim, 5 cases covering addition, concatenation, sections and floating-point comparison.

`CMakeLists.txt` pulls Catch2 v3.16.1 with FetchContent, builds `tests`, links `Catch2::Catch2WithMain`, and ends with `catch_discover_tests`. In the README are the build commands and three things to look at; the things to look at line up with the behaviors in this article. Commands:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

If you want to see a failure output yourself, change the expected value in `add handles positive numbers` from 5 to 6, rebuild, and run `build/tests` directly rather than through `ctest`. The screen prints `REQUIRE( add(2, 3) == 6 )` and the expansion `5 == 6`, with line numbers tracking `tests.cpp`.

## References

Every sentence we quote comes from the pages below; the links point at the Catch2 repo's devel-branch docs.

- [Catch2's assertions documentation][catch2-assertions]: the split between `REQUIRE` and `CHECK`, and each one's behavior after failure.
- [Catch2's test cases and sections documentation][catch2-test-cases]: `TEST_CASE`'s name and tag parameters, and how `SECTION` is written.
- [Catch2's tutorial][catch2-tutorial]: the sentence that each `SECTION` makes the `TEST_CASE` execute from the start, and its example.
- [Catch2's command-line documentation][catch2-command-line]: `--list-tests`, `-s`, `-c`, tag filtering, and the default random order since 3.9.0.
- [Catch2's floating-point comparison documentation][catch2-float]: the recommendation on `Approx` for new code, and the floating-point matcher.
- [Catch2 repository][catch2-repo]: the v3.16.1 tag and the CMake integration files.

[prev]: 01-framework-selection.md
[ch04-index]: index.md
[fetch-cpm]: ../chapter02-dependencies/02-fetchcontent-and-cpm.md
[catch2-assertions]: https://github.com/catchorg/Catch2/blob/devel/docs/assertions.md
[catch2-test-cases]: https://github.com/catchorg/Catch2/blob/devel/docs/test-cases-and-sections.md
[catch2-tutorial]: https://github.com/catchorg/Catch2/blob/devel/docs/tutorial.md
[catch2-command-line]: https://github.com/catchorg/Catch2/blob/devel/docs/command-line.md
[catch2-float]: https://github.com/catchorg/Catch2/blob/devel/docs/comparing-floating-point-numbers.md
[catch2-repo]: https://github.com/catchorg/Catch2
