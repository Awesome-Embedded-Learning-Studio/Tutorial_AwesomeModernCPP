---
title: "Choosing a Test Framework"
description: "The same small add/join library written three times — in GoogleTest, Catch2, and doctest — wired into CMake and run with CTest, then judged by measured build times, binary sizes, and failure messages, with a pick for each situation"
chapter: 7
order: 1
tags:
  - host
  - cpp-modern
  - intermediate
  - 实战
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 22
prerequisites:
  - "vol7 ch02 02: FetchContent and CPM.cmake"
  - "vol7 ch00 04: CMakePresets.json — from old-school cmake -D to reproducible --preset"
  - "vol7 ch03 03: Getting Started with Profiling"
related:
  - "FetchContent and CPM.cmake"
  - "Modern CMake Project Structure: how to lay out directories, how to split CMakeLists"
  - "A C++ Project from Written to Delivered"
translation:
  source: documents/vol7-engineering/chapter04-testing/01-framework-selection.md
  source_hash: 09f0d2c70ca740982c7fb73026ee0eb0f6b542e71c318399a5df34e27cced2d3
  translated_at: 2026-12-03T16:17:22+00:00
  engine: deepseek-flash
  token_count: 6651
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# Choosing a Test Framework

The previous chapter dealt with programs going wrong and programs running slow. The debugger stops us on the line where things break, and [Getting Started with Profiling][profiling] tells us where the time goes. This article asks a different question: the program runs, we change one place — did we break something somewhere else? The second intro article, [A C++ Project from Written to Delivered][intro-two], puts debugging and testing on the same line: debugging handles "the program is wrong," testing handles "the places that used to be right are still right after the change."

We start from `test_greet.cpp` in the first intro article, [From One File to a Project][intro-one]. It has one `main`, one check, and exits with 1 on failure. Stuff the three checks for `add` and `join` into that same `main` as three lines of `assert`, and we have a minimal test set. This article starts from what those three `assert` lines are missing, then looks at how each of the three frameworks fills in the missing part.

## Hand-rolled main plus assert, five gaps

Three `assert` lines lined up in `main`, and there's only one path when it runs: top to bottom. Which check corresponds to which behavior — when reading we have to work it out from line numbers and comments. Want to add one more edge value, we go back into `main` and add a line. Want to check another set of functions in another file, we write another `main` and figure out how to chain the two `main`s together. Tests registering themselves, ordering themselves, and figuring out how to keep running after one check fails — all of that lands on whoever writes the tests.

When an `assert` doesn't hold, the program prints a diagnostic and aborts. The diagnostic carries the source line and the assertion text; what `add(2, 3)` computed and what was expected is nowhere to be seen. We only know that some line's assertion failed, not what arguments went in or what the function returned. To see those, we either add our own print before the `assert` or replace it with a hand-written `if`.

There's another layer in release builds. Once NDEBUG is defined in the build, `assert` is preprocessed away entirely — three checks, none left — and the program still compiles. If we rely on `assert` alone for our checks, those checks are empty in the release build.

The moment an assertion fails, abort takes the whole process with it, and the other two checks never run. If all three hold, `main` returns 0, but no line tells us whether each of the three passed. CTest reads the process's exit status; abort and a normal return of 1 both look like failure to it, and which one failed, whether the other two ran — it can't say.

Hand the whole `main` to CTest and all we can write is one `add_test(NAME calc_tests COMMAND test_add)`. In CTest's eyes that's one test, named `calc_tests`, giving one result when it finishes. Which of the three checks broke — we have to go digging in the program's output. To have CTest run and report case by case, each case has to become a test CTest recognizes, and a hand-written `main` can't do that.

Put the gaps side by side and we can count five: cases have no names, failures have no values, assertions vanish in release builds, there's no per-item summary after the run, and CTest can't see individual cases. A test framework takes all five over: it gives every case a name, prints both sides of the expression on failure, reports through assertion macros that don't lean on `assert` and still fire with NDEBUG defined, summarizes how many passed and how many didn't, and hands the case names to CTest's discovery mechanism. As for assertions in release builds, we measured it: turn on `-DNDEBUG`, rebuild, and all three frameworks still report failures.

CTest is the test runner CMake brings along — it runs tests and reports results; writing tests isn't its job. Flip open the manual and the opening line says:

> The ctest executable is the CMake test driver program. CMake-generated build trees created for projects that use the enable_testing() and add_test() commands have testing support. This program will run the tests and report results.

Flipping that sentence: ctest is CMake's test driver program; build trees created with `enable_testing()` and `add_test()` carry testing support, and it runs the tests and reports the results. The test framework handles how cases are organized and how assertions report; CTest handles running the registered tests once and collecting the results. When we write tests we face the framework; when we run tests we face CTest.

Every CMakeLists in the examples calls `enable_testing()` at the top, then registers the test executable. Drop that line and the build tree has no test file for CTest to read; run ctest and it tells us there are no tests to run.

The carrier for this article is a small `add`/`join` library. `add` adds two integers, `join` concatenates two strings; header and implementation are a few lines together, and the only lines that vary across the examples are the framework ones. The three tests check the same set of behaviors — two positive numbers added, two negative numbers added, two words joined — and we write each set three times, once per framework. The examples live under `code/examples/vol7/testing/framework-comparison/`, with gtest, catch2, and doctest as three subdirectories, each an independent project.

## What the three are

The first is GoogleTest, Google's C++ testing and mocking framework — "mock" meaning a fake object that stands in for a real dependency in a test. Flip open the official user guide and the first sentence is:

> GoogleTest is Google's C++ testing and mocking framework.

GoogleTest also ships gmock, in the same package as the test framework. How to use mock belongs to the article later in this chapter on Mock (for the planned lineup, see the [chapter index][ch04-index]); this article only notes that it ships gmock and doesn't go into it. Version 1.18 requires C++17; the repository README's exact words are:

> The 1.18.x branch requires at least C++17.

The version the example uses is v1.18.0, compiled as C++20, licensed BSD 3-Clause. We'll record the version and license in the table.

The second is Catch2. The repository README says it's mainly a C++ unit testing framework, and also provides basic micro-benchmarking features and simple BDD (behavior-driven development) macros. Here's the exact line:

> Catch2 is mainly a unit testing framework for C++, but it also provides basic micro-benchmarking features, and simple BDD macros.

The same page has another line about how you write tests; we'll quote it in full too:

> Test names do not have to be valid identifiers, assertions look like normal C++ boolean expressions, and sections provide a nice and local way to share set-up and tear-down code in tests.

Translated: test names don't have to be valid identifiers, assertions look like ordinary C++ boolean expressions, and sections give you a nice, local way to share setup and teardown code — that is, the preparation and cleanup code for a test. It supports C++14, C++17, and later; C++11 stays on the v2.x branch. The version the example uses is v3.16.1, licensed under the Boost Software License 1.0 (BSL-1.0), and that's the version we wire into CMake.

The third is doctest. Let's see what its README calls itself:

> doctest is a new C++ testing framework but is by far the fastest both in compile times (by orders of magnitude) and runtime compared to other feature-rich alternatives.

That's the official self-description; this article's measurements come later. It says its biggest difference from other frameworks is being light and unintrusive; here's the exact line:

> The key differences between it and other testing frameworks are that it is light and unintrusive

Form-wise it's a single header file, MIT licensed, and the example uses v2.5.3. Let's put the three in a table, with version, license, and form each getting a column:

| Framework | Version | License | Form |
| --- | --- | --- | --- |
| GoogleTest | v1.18.0 | BSD 3-Clause | library, with gmock |
| Catch2 | v3.16.1 | BSL-1.0 | library |
| doctest | v2.5.3 | MIT | single header |

The ecosystem also has Boost.Test, the test framework that ships with Boost. This article didn't install or measure it, so we make no performance or feature judgment about it.

All three are pulled in with FetchContent, with the version pinned in `GIT_TAG`. Pinning versions was covered in chapter 2, [FetchContent and CPM.cmake][fetch-cpm]: under the tag is a specific commit, and we follow that article's approach when writing the example CMakeLists.

## The same library, three sets of tests

Three test files side by side; let's go through them one at a time. GoogleTest's spelling is the `TEST` macro, whose two arguments are the test suite name and the case name; on failure the output joins them into names like `AddTest.Positive`.

```cpp
#include <gtest/gtest.h>

#include "add.h"

TEST(AddTest, Positive) {
    EXPECT_EQ(add(2, 3), 5);
}

TEST(AddTest, Negative) {
    EXPECT_EQ(add(-2, -3), -5);
}

TEST(JoinTest, TwoWords) {
    EXPECT_EQ(join("hello", "world"), "helloworld");
}
```

The second is Catch2. It uses `TEST_CASE`, and the name is a whole string that can contain spaces and needn't be a valid C++ identifier. The second string is a tag, used to filter cases by group; `[add]` and `[join]` are the two tags. Assertions use `REQUIRE`, which exits the current case on failure. Compare it with the `TEST` macro and the differences are in three places: the name, the tags, and the assertion.

```cpp
#include <catch2/catch_test_macros.hpp>

#include "add.h"

TEST_CASE("add positive", "[add]") {
    REQUIRE(add(2, 3) == 5);
}

TEST_CASE("add negative", "[add]") {
    REQUIRE(add(-2, -3) == -5);
}

TEST_CASE("join two words", "[join]") {
    REQUIRE(join("hello", "world") == "helloworld");
}
```

The third is doctest. It also uses `TEST_CASE`, and the name is likewise a string. Assertions use `CHECK`, and the current case keeps running after a failure. The macro `DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN` on the first line supplies a `main` for the translation unit the test file lives in, so we don't write one ourselves.

```cpp
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "add.h"

TEST_CASE("add positive") {
    CHECK(add(2, 3) == 5);
}

TEST_CASE("add negative") {
    CHECK(add(-2, -3) == -5);
}

TEST_CASE("join two words") {
    CHECK(join("hello", "world") == "helloworld");
}
```

Compare all three files and the differences land on names, tags, and assertions. Names differ by a layer: GoogleTest's suite name and case name are two identifiers, while Catch2's and doctest's case names are free-form strings. Tags exist only in Catch2: the second string of `TEST_CASE`, used to filter cases by group; GoogleTest and doctest don't write one. Assertion behavior differs by a layer: after `EXPECT_EQ` fails the current case keeps running, after `REQUIRE` fails the case exits, and after `CHECK` fails it keeps running too. All three print both sides of the expression on failure, each in its own shape; we'll compare failure messages side by side in that section.

All three files have three tests each, and the line counts are close: 15 lines each for GoogleTest and Catch2, 16 for doctest, the extra one being the `main` macro. The difference across the three files is in how they're written; line count isn't evidence, so let's not use that one line to argue who's less work.

On the library side, each of the three subdirectories has an `add.h` and an `add.cpp`, identical in content; we'll look at just one. The header is a few lines:

```cpp
#pragma once

#include <string>

int add(int a, int b);
std::string join(const std::string& a, const std::string& b);
```

`add` returns the sum of its two arguments, `join` returns the two strings concatenated, and both implementations are one `return a + b` with no other branches. All three test files include only the `add.h` in their own directory plus the framework header, with no shared test utility header, so the three files can each compile independently. That's the whole dependency picture we read.

The value range in the tests is narrow too — two positive numbers, two negative numbers, two words, three checks one case each, no parameterization, no fixture. The three files are after the same set of behaviors; we take the other conditions out of the way and leave only the differences in spelling.

## Wiring into CMake

The three CMakeLists share a structure, with one block each for declaring the dependency, fetching, building the library, building the test, linking, and registering. The gtest header looks like this; the other two move `project` before `enable_testing` and the remaining two lines are the same, so let's compare them:

```cmake
cmake_minimum_required(VERSION 3.20)
enable_testing()
project(gtest_demo CXX)
set(CMAKE_CXX_STANDARD 20)
```

`enable_testing()` makes CMake write a CTest test list at the top of the build tree; it goes before `add_test` and the discovery functions. Miss this line and ctest says there are no tests to run, no matter how many you registered earlier; it's in all three files.

`FetchContent_MakeAvailable` populates the declared dependency, the sources land in `_deps`, and only then does the target name we link later exist. As chapter 2 said, `FetchContent_MakeAvailable` checks whether the dependency has already been populated, reuses it if so and clones it itself if not, so we don't fetch by hand.

The lines that hook the framework in are below; shared lines like `add_library` and `add_executable` are left out, and each snippet is lifted verbatim from the example files, so you can check them against the example directory. The library target is called `calc` and the test executable `test_add`; those two lines are left out as well.

```cmake
include(FetchContent)
FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.18.0
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(googletest)
target_link_libraries(test_add PRIVATE calc GTest::gtest_main)
include(GoogleTest)
gtest_discover_tests(test_add)
```

Each of these lines does one thing; let's take them one at a time. `GTest::gtest_main` is GoogleTest's own main library — link it and the test file doesn't need a `main`. `include(GoogleTest)` pulls in the CMake module that discovers cases, and `gtest_discover_tests` runs the test program once after the build, gets the case names with `--gtest_list_tests`, and registers each case as one CTest test.

```cmake
include(FetchContent)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.16.1
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(Catch2)
target_link_libraries(test_add PRIVATE calc Catch2::Catch2WithMain)
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)
catch_discover_tests(test_add)
```

`Catch2::Catch2WithMain` provides `main`. Catch2's discovery module isn't in the set CMake ships with, and `catch_discover_tests` isn't defined until after `include(Catch)`. One thing here is easy to get mixed up: when Catch2 is pulled down as a subproject it appends the extras directory in its source tree to `CMAKE_MODULE_PATH` and passes that up to the parent scope, so even if you delete the `list(APPEND ...)` line in the example, configure still passes. Delete `catch_discover_tests` and you just lose case discovery. What does error out on the spot is deleting `include(Catch)`; configure says `Unknown CMake command "catch_discover_tests"`. The example keeps the `list(APPEND ...)` line, following the official approach rather than relying on that side effect.

```cmake
include(FetchContent)
FetchContent_Declare(
    doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG v2.5.3
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(doctest)
target_link_libraries(test_add PRIVATE calc doctest::doctest)
list(APPEND CMAKE_MODULE_PATH ${doctest_SOURCE_DIR}/scripts/cmake)
include(doctest)
doctest_discover_tests(test_add)
```

doctest is different here. `doctest::doctest` is a header-only target, and `main` comes from the macro in the test file. The discovery module lives in the source tree's scripts/cmake directory, and `doctest_discover_tests` only exists after `include(doctest)`. It also runs the test program once after the build and reports the case names to CTest, so we don't write `add_test` by hand.

Let's run ctest for all three groups; each group has three tests and all pass. Below is the gtest group's output verbatim; Catch2 and doctest have the same format, with the case names and project paths following their own projects:

```text
Test project /tmp/excheck/gtest/build
    Start 1: AddTest.Positive
1/3 Test #1: AddTest.Positive .................   Passed    0.00 sec
    Start 2: AddTest.Negative
2/3 Test #2: AddTest.Negative .................   Passed    0.00 sec
    Start 3: JoinTest.TwoWords
3/3 Test #3: JoinTest.TwoWords ................   Passed    0.00 sec

100% tests passed out of 3

Total Test time (real) =   0.01 sec
```

`100% tests passed out of 3` is CTest's summary line, the same in all three groups. The path `/tmp/excheck/...` is where the build tree was at the time; over on your side it'll be your own path. The names GoogleTest registers are those three, built from the suite name and the case name. Catch2's and doctest's case names are the strings after `TEST_CASE`:

| Framework | Case names in CTest |
| --- | --- |
| Catch2 v3.16.1 | `add positive`, `add negative`, `join two words` |
| doctest v2.5.3 | `add positive`, `add negative`, `join two words` |

The result is the same: all three frameworks can be discovered by CTest by case name, one result per case. CTest runs the same executable three times, each time with a different filter, and the per-case results come back through the discovery mechanism. What we see in CTest's list is the names written in the test files.

Here's the difference between `add_test` and the discovery functions. `add_test(NAME calc_tests COMMAND test_add)` registers the whole executable as one test, which gives one result per run. The discovery function runs the executable once, asks what cases there are, then writes one `add_test` per case, and only then does CTest have per-case results. Both spellings run; the granularity differs, and we pick by the reporting granularity we want.

In the build directory you can also use `ctest -N` to list cases without running them. What's listed is the names written at registration: three per project, nine test entries in total. If the names don't match up, it's probably that the discovery function isn't wired in, or the test executable wasn't built; check from both ends.

## Build time and binary size

Put the numbers in one table, and before we read it, let's get the definitions straight. configure is the first configuration, including the FetchContent clone; build (wall clock) is the `real` of a from-scratch build; build (CPU) is the `user` of that same build; binary is the size of `test_add` in the build directory. All three sets were measured on the same machine, Release build, `cmake --build build -j`, on WSL2, GCC 16.2.1, CMake 4.4.4.

| Framework | configure (wall) | build (wall) | build (CPU) | `test_add` bytes |
| --- | --- | --- | --- | --- |
| GoogleTest v1.18.0 | 3.942 s | 16.387 s | 16.107 s | 601160 |
| Catch2 v3.16.1 | 3.516 s | 17.266 s | 2m22.646s | 1287160 |
| doctest v2.5.3 | 4.194 s | 5.768 s | 8.905 s | 280616 |

In the configure column, all three projects clone framework sources on their first configure, so network speed and machine load are in there. doctest's 4.194 seconds is even higher than the other two; that number alone doesn't say it's heavier to configure. We only compare relative amounts on the same machine, in the same round of measurement.

In the build (wall) column, doctest's 5.768 seconds is clearly shorter. Catch2's 17.266 seconds is wall clock, and in the build (CPU) column it's 2m22.646s — that's CPU time summed across several compiler processes; parallel compilation squeezed the wall clock down. We can't compare CPU time to wall clock; they're different measurements.

In the binary column, Catch2's 1287160 bytes is a bit over twice GoogleTest's 601160. doctest's 280616 is less than half of GoogleTest. The difference is in what code gets linked in; we'll look at that in the next paragraph.

This column measures the size of the test executable, that is, what this set of tests pays for the framework; the numbers are our own measurements. Catch2's binary links Catch2's library and `Catch2WithMain`; GoogleTest's binary links gtest and gtest_main, not gmock; doctest is a single header, and only the parts used get expanded into the test file. Each framework brings a different amount of code into the binary, and the size follows.

doctest's 5.768 seconds and 280616 bytes line up with its self-described "fastest to compile, lightweight" direction. The sample is only three tests, so we can't extrapolate "orders of magnitude" from this; that phrase is its own claim, and this article just lays out the columns in the table.

::: tip The first configure needs the network
The first time we configured the three projects, FetchContent had to clone the framework sources from GitHub, so that pass needed the network. Once fetched, the sources stay in `_deps` and the second configure doesn't download again. The configure seconds in the table include that clone; they'll be higher when the network is slow.
:::

Build cost counts as one item in the choice. A team that compiles dozens of times a day will see the difference between 5 seconds and 17 seconds accumulate. A project that builds once a month gives this item little weight; weigh it by your own compile frequency.

## What failure messages look like

To see failure messages clearly, we have to make a test actually fail. We temporarily changed the expected value for `add(2, 3)` from 5 to 6, rebuilt each of the three projects, and ran the test programs directly. All three outputs are cut at the first failure, with later cases and the summary lines dropped; where we cut is noted after each block.

GoogleTest's output starts by reporting where `main` comes from, then lists cases; the failure section looks like this, with the later case list and the trailing PASSED/FAILED summary dropped. Let's read it line by line:

```text
Running main() from /tmp/testcmp/gtest/build/_deps/googletest-src/googletest/src/gtest_main.cc
[==========] Running 3 tests from 2 test suites.
[----------] Global test environment set-up.
[----------] 2 tests from AddTest
[ RUN      ] AddTest.Positive
/tmp/testcmp/gtest/test_add.cpp:6: Failure
Expected equality of these values:
  add(2, 3)
    Which is: 5
  6

[  FAILED  ] AddTest.Positive (0 ms)
```

In these lines the file name and line number point at line 6 of `test_add.cpp`; after `Which is` is the 5 that `add(2, 3)` computed, and the next line is the expected 6. The main path on the first line comes from gtest_main and carries the build directory with it, so it changes on another machine or in another build directory; what you see will be your own path.

Catch2's output carries a random seed; the failure section looks like this (version banner, case headings, and the trailing summary dropped), and don't mistake it for the reason for the failure:

```text
Randomness seeded to: 1162214112

/tmp/testcmp/catch2/test_add.cpp:5
...............................................................................

/tmp/testcmp/catch2/test_add.cpp:6: FAILED:
  REQUIRE( add(2, 3) == 6 )
with expansion:
  5 == 6
```

The difference is in the layout. Catch2 prints the file name and line number once each, then the text of `REQUIRE`, and after `with expansion` the two sides with the arguments substituted: `5 == 6`. The random seed can differ on each run; it's used to reproduce random ordering and has nothing to do with this failure, so we can ignore it.

doctest's output is the most compact; the failure section looks like this (the trailing summary dropped). Compare it with the first two:

```text
[doctest] doctest version is "2.5.3"
[doctest] run with "--help" for options
===============================================================================
/tmp/testcmp/doctest/test_add.cpp:6:
TEST CASE:  add positive

/tmp/testcmp/doctest/test_add.cpp:7: ERROR: CHECK( add(2, 3) == 6 ) is NOT correct!
  values: CHECK( 5 == 6 )
```

In these lines the file name and line number come before the error line, the case name gets a line of its own, after `ERROR` is the text of `CHECK`, and after `values` are the two sides with arguments substituted. This output has the fewest lines of the three; let's look: the first two lines are doctest's version and help hint, then straight into the failure section, with both the path and the case name present.

Compare the three forms and both the expression and the argument values are printed, just laid out differently. GoogleTest puts the actual value after `Which is` and the expected value on its own line. Catch2 uses `with expansion` to write both sides as `5 == 6`. doctest uses `values` to put both sides of `CHECK` on one line. In a failure message, which parts are the framework's fixed format and which come from the environment: the file name and line number, the expression text, and the actual and expected values are determined by the framework's output format and the source line number; the paths and the random seed follow the machine and that particular run.

Running the test program directly shows the framework's raw output. When you run ctest with `--output-on-failure`, ctest prints a result line with `***Failed`, then pastes the test program's output verbatim, and only at the end does it print its own summary. When reading a failure, start with the framework's section and then look at ctest's summary; go the other way and it's easy to see only "test failed".

The line numbers match the source too. GoogleTest points at the line where the assertion is; Catch2 prints the case's starting line and the failure line once each; doctest's `ERROR` line points at the `CHECK` line. Line numbers are determined by the source; change the test file once and all three frameworks' reported numbers shift with it, so there's no need to memorize numbers.

The case names in failure messages match what's written in the test files. GoogleTest prints `AddTest.Positive`, Catch2 prints `add positive`, doctest prints `add positive` too. GoogleTest's name is built from the suite name and the case name; Catch2 and doctest use the `TEST_CASE` string directly, and those are the same names CTest registers, so we can match them in both places.

When choosing, we look at those three outputs above; all three are good enough. How fast a failure message reads determines how long fixing takes. Whichever output your team finds easier to read, pick that one; don't swap out a framework that's already working well for you over this one item.

## How to choose

We'll give judgments by situation, three situations each leaning toward one:

| Your situation | Pick | Why |
| --- | --- | --- |
| Already in the Google ecosystem, or need gmock | GoogleTest | Tests and mock in one framework; existing tools and habits don't have to change |
| Care about compile time, want a single header, small project or running on embedded | doctest | Build cost and binary are the smallest of the three; drop the single header in and go |
| Want natural assertions, sections to share setup, and handy micro-benchmarks | Catch2 | Assertions look like ordinary boolean expressions; sections and benchmarks in the same package |

Let's expand the reasoning by the table. GoogleTest's ecosystem is mature, gmock comes with it, and a team already using Google's test tools can wire it in without changing habits. doctest's compile cost and binary are the smallest of the three, and a single header drops into a project and works, which is convenient for small projects and resource-tight environments. Catch2's assertions read like ordinary C++ expressions, sections keep preparation and cleanup close by, and micro-benchmarks are in the same framework.

The three also share things. All can be pulled with FetchContent, and all can be discovered by CTest by case name. The C++ standard bar differs: GoogleTest 1.18 needs C++17, Catch2 v3 supports C++14, C++17, and later, and this article didn't measure below which standard doctest fails to compile, so we won't judge it on that.

On licensing, all three are permissive; the obligations are in their respective LICENSE files, specifically these. BSD 3-Clause and MIT require keeping the copyright and license notice when distributing, for both source and binary. BSL-1.0 requires the same, except that when the distributed artifact is only machine-executable object code the notice can be omitted. All three carry a disclaimer; the text is in each one's `LICENSE` file, and before wiring one into a commercial project it's best to have legal take a look.

The later articles in this volume use Catch2; "Getting Started with Catch2" is this chapter's second article (for the planned lineup, see the [chapter index][ch04-index]). That's this volume's choice. We chose it because its assertion style, sections, and micro-benchmarks sit in one package, which makes the later examples flow better. Change to another team, another project, pick by the situation table above, and landing on another one is normal.

If we really have to give a default judgment, we'll give it by the three situations. No particular preference, just setting up tests for a new project: Catch2's style is handy and the bar isn't high. The team already has a Google test stack, or is about to use gmock: go straight to GoogleTest. Tight compile budget, project has to run in a resource-scarce environment: doctest fits better.

Don't just read the feature table. Compile time, binary size, failure messages, and team familiarity are all in the numbers or outputs above. Feature tables are the easiest thing to copy and the easiest place to miss the cost; weigh against the project in your hands which items count. This chapter's second article, "Getting Started with Catch2" (as planned), carries on and digs into the tests.

## On reproducible output

Build times and binary sizes float with machine, compiler, and network. What we've posted is one round measured on the same machine: Release build, `cmake --build build -j`, WSL2 kernel 6.18.33.2, GCC 16.2.1, CMake 4.4.4, 2026-11-29. On another machine, configure seconds follow the network, build seconds follow core count and compiler, binary size follows the compiler version, and a different `-j` number moves the wall clock too.

The `/tmp/testcmp/...` in failure output and `/tmp/excheck/...` in ctest output are two experiment directories from back then; yours are your own. GoogleTest's first line, the main path, carries the build directory; Catch2's random seed may differ each time, and the paths change too. The file name and line number, the expression text, and the actual and expected values don't change; leave the source alone and they stay those same lines.

## Accompanying example

The accompanying example is under `code/examples/vol7/testing/framework-comparison/`; go into each of the three subdirectories and run it once. gtest, catch2, and doctest are each an independent CMake project, and each has an `add.h`, an `add.cpp`, a `test_add.cpp`, and a `CMakeLists.txt`. The `README.md` at the example root has the build commands: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release`, `cmake --build build -j`, `ctest --test-dir build --output-on-failure`. All three projects fetch with FetchContent, each pins its version in `GIT_TAG`, and they run the same set of three tests.

If you want to redo the failure group yourself, change the expected value 5 to 6 in `test_add.cpp`, rebuild, then run `build/test_add` directly, not through ctest, and you'll see those three blocks of output. Going through ctest, it prints a result line, then pastes the program's output, then gives the summary, with the framework's own words in the middle.

## References

- [GoogleTest user guide][gtest-guide]: the quote on GoogleTest's positioning comes from here.
- [GoogleTest repository][gtest-repo]: the v1.18.0 tag, the C++17 requirement, and the BSD 3-Clause license come from here.
- [Catch2 repository][catch2-repo]: the quotes on positioning, style, C++ standard, and the BSL-1.0 license come from here.
- [doctest repository][doctest-repo]: the official self-description, the single-header form, and the MIT license come from here.
- [CTest manual][ctest-manual]: the quote on CTest as CMake's test driver program comes from here.

[fetch-cpm]: ../chapter02-dependencies/02-fetchcontent-and-cpm.md
[profiling]: ../chapter03-debugging/03-profiling-basics.md
[intro-two]: ../chapter00-engineering-intro/02-from-code-to-delivery.md
[intro-one]: ../chapter00-engineering-intro/01-from-one-file-to-a-project.md
[ch04-index]: index.md
[gtest-guide]: https://google.github.io/googletest/
[gtest-repo]: https://github.com/google/googletest
[catch2-repo]: https://github.com/catchorg/Catch2
[doctest-repo]: https://github.com/doctest/doctest
[ctest-manual]: https://cmake.org/cmake/help/latest/manual/ctest.1.html
