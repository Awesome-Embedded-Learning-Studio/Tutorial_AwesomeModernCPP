---
title: "Coverage and embedded testing"
description: "All tests passing doesn't mean everything was tested: compile with --coverage, read line-by-line reports with gcov, take line coverage from 45.45% to 100%, look at what line coverage can't tell you, then cross-compile the same library to ARM and produce coverage under qemu-user"
chapter: 7
order: 5
tags:
  - host
  - cpp-modern
  - advanced
  - 实战
difficulty: advanced
platform: host
cpp_standard: [20]
reading_time_minutes: 22
prerequisites:
  - "vol7 ch04 02: Catch2 basics"
  - "vol7 ch04 04: Mocks and test isolation"
  - "vol7 ch04 03: Advanced techniques"
  - "vol7 ch00 04: CMakePresets.json — from old-style cmake -D to reproducible --preset"
related:
  - "Advanced techniques"
  - "Catch2 basics"
  - "Choosing a test framework"
translation:
  source: documents/vol7-engineering/chapter04-testing/05-coverage-and-embedded-testing.md
  source_hash: 865b98ceed47bb69872239930b162067b20f82777896b8d0b88de42d354fc5c8
  translated_at: '2026-12-03T16:17:34+00:00'
  engine: deepseek-flash
  token_count: 6250
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# Coverage and embedded testing

When we wrapped up [Mocks and test isolation][prev], we said the path for writing tests was now standing: how to pick a framework, how to write test cases, how to lay out the advanced patterns, how to keep dependencies apart. Run ctest once and the summary line says `100% tests passed`, the percentage maxed out, and it all looks solid.

All passing and all tested are two different things. `100% tests passed` says every test registered with CTest passed — it's about "the tests you wrote". Whether every behavior in the code has actually been checked is a question that summary line doesn't answer. This article's experiment has a ready-made example: the first batch of tests all passed, while one branch and an entire function in the library under test were never executed from start to finish, and the test results say not a word about it.

## All tests passing — but is everything tested

The carrier for this article is a small `clamp`/`sum_range` library; each function is a few lines, and the example lives under `code/examples/vol7/testing/coverage/`. `clamp` squeezes a value into a range: below the lower bound it returns the lower bound, above the upper bound it returns the upper bound, and inside the range it returns the value unchanged. `sum_range` adds up a stretch of integers. Let's paste out the header and implementation in full — this is the whole thing:

```cpp
#pragma once

int clamp(int value, int low, int high);
int sum_range(int low, int high);
```

```cpp
#include "calc.h"

int clamp(int value, int low, int high) {
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

int sum_range(int low, int high) {
    int total = 0;
    for (int i = low; i < high; ++i) {
        total += i;
    }
    return total;
}
```

For the first batch we wrote only one test case, checking `clamp`'s in-range value and its lower bound, in a file called `test_calc.cpp`:

```cpp
#include <catch2/catch_test_macros.hpp>

#include "calc.h"

TEST_CASE("clamp keeps value inside bounds", "[clamp]") {
    REQUIRE(clamp(5, 0, 10) == 5);
    REQUIRE(clamp(-3, 0, 10) == 0);
}
```

Both assertions hold, so all tests pass. But read through `calc.cpp` once and the problem jumps out: the `return high` line never ran, and `sum_range` was never called at all; the test results say nothing about either.

The tools from the previous articles can't help with this blind spot — let's go through them one by one. `-s` in the Catch2 basics article does print assertions that pass, but it prints at the assertion level; code the assertions never touch doesn't get a line into the output. The generators from the advanced techniques article run one set of assertions against many inputs, but however long the input table is, code not written into a test case still executes zero lines. To see the untested parts, the observation point has to move — from the test side over to the code side. To make it show up, we need the compiler and the runtime to record "which lines ran", and that's what this article does.

## Turning on coverage: --coverage and gcov

The compiler has a ready-made interface for recording "which lines ran". When we configure the example project we add one `--coverage` to the compile options and set the build type to Debug (the difference between the tiers was compared in [CMakePresets.json][presets]); the three commands come from the example's README:

```text
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS=--coverage
cmake --build build -j
ctest --test-dir build
```

Once `--coverage` is on, the compiler also produces a `.gcno` structure file for each source file as it compiles, recording that file's line structure. Every time the program finishes a run, it writes a `.gcda` count file recording how many times each line executed. gcov ships with GCC — install the compiler and you have it — and we ask it to match the two files up and produce a line-by-line report.

One habit of its we should mention up front: `.gcda` accumulates. Run it a few times and it piles up; we'll come back to it in the next section to check the numbers.

Once the tests have run, the count file lands in the build tree. In the build tree, `CMakeFiles/calc.dir` is the directory where the `calc` library keeps its object files, and that's where `.gcda` lands, named after the source file plus a suffix. Let's find it:

```terminal
$ find build -name 'calc.cpp.gcda'
build/CMakeFiles/calc.dir/calc.cpp.gcda
```

We feed it to gcov, and `-o` tells it which directory the object file is in:

```terminal
$ gcov -o build/CMakeFiles/calc.dir build/CMakeFiles/calc.dir/calc.cpp.gcda
File '/tmp/covdemo/calc.cpp'
Lines executed:45.45% of 11
Creating 'calc.cpp.gcov'
```

The summary line says `Lines executed:45.45% of 11`: `calc.cpp` has 11 executable lines in total, and 5 of them were reached. Let's count the denominator 11 too — the executable lines in the two functions add up to exactly 11; braces and blank lines don't count. The denominator of the percentage is executable lines, so adding a comment line to the source leaves the denominator alone. The 45.45% number turns "is it all tested" from a feeling into a number. How the number is computed — let's open the generated `calc.cpp.gcov` and read it line by line:

```text
        -:    0:Source:/tmp/covdemo/calc.cpp
        -:    0:Graph:build/CMakeFiles/calc.dir/calc.cpp.gcno
        -:    0:Data:build/CMakeFiles/calc.dir/calc.cpp.gcda
        -:    0:Runs:2
        -:    1:#include "calc.h"
        -:    2:
        2:    3:int clamp(int value, int low, int high) {
        2:    4:    if (value < low) {
        1:    5:        return low;
        -:    6:    }
        1:    7:    if (value > high) {
    #####:    8:        return high;
        -:    9:    }
        1:   10:    return value;
        -:   11:}
        -:   12:
    #####:   13:int sum_range(int low, int high) {
    #####:   14:    int total = 0;
    #####:   15:    for (int i = low; i < high; ++i) {
    #####:   16:        total += i;
        -:   17:    }
    #####:   18:    return total;
        -:   19:}
```

Let's read it section by section. Each line splits into three parts: the execution count on the left, the line number in the middle, the source on the right.

Let's take the header next. Lines starting with `-` are not executable; includes, blank lines, and lines with only braces all fall in this class. Lines starting with a number are executable, and the number is how many times that line ran: `clamp`'s entry ran 2 times, `return low` ran 1 time. `#####` is also an executable line, just one that was never executed.

Let's check the per-line counts too. Line 4, the lower-bound check, records 2 times and hit once — that was -3. The other time was the in-range 5, which didn't enter the branch and fell through to `return value` on line 10, also 1 time. Line 7, the upper-bound check, records only 1 time; the only value to get there was 5, and it never hit, so `#####` lands on line 8. The gaps between the counts lay out the path each value took.

`#####` lands in two places; let's look at them one at a time. Line 8's `return high`, the upper-bound branch: the values passed to `clamp` in the first batch were 5 and -3 — one in range, one below the lower bound — so the upper bound was never touched. Lines 13 through 18 are the whole of `sum_range`, and every executable line in it is `#####`; the function was never called at all. Wherever testing is missing, the report points straight at the line.

There's also a `Runs:2` line at the top, recording how many runs the count file has accumulated. The first batch has only one test case, and ctest has one too. The discovery mechanism covered in [Choosing a test framework][ch04-01] is at work here: at build time `catch_discover_tests` runs the executable once to ask for the list of test cases, then ctest runs it again — two passes in total, and `Runs:2` matches exactly. Let's remember this accumulation.

There are also summary tools like gcovr and lcov; this article doesn't go into them. We're using gcov itself.

## Add two tests, then look at the numbers again

The numbers point at lines, so you add tests by line. `return high` is missing an upper-bound case, `sum_range` is missing a whole test case; we add them in `test_calc_extra.cpp`, pasted out in full:

```cpp
#include <catch2/catch_test_macros.hpp>

#include "calc.h"

TEST_CASE("clamp catches values above the bound", "[clamp]") {
    REQUIRE(clamp(15, 0, 10) == 10);
}

TEST_CASE("sum range adds consecutive numbers", "[sum]") {
    REQUIRE(sum_range(1, 5) == 10);
}
```

The second batch of files has to be wired into the build. The example's `add_executable` compiles both test files into the `test_calc` executable; we rebuild and rerun as it does, and gcov goes again:

```terminal
$ gcov -o build/CMakeFiles/calc.dir build/CMakeFiles/calc.dir/calc.cpp.gcda
File '/tmp/covdemo/calc.cpp'
Lines executed:100.00% of 11
Creating 'calc.cpp.gcov'
```

45.45% is now 100.00%, ctest now has three tests and all of them pass. Not a single `#####` is left in the report; let's paste the whole thing out to compare:

```text
        -:    0:Source:/tmp/covdemo/calc.cpp
        -:    0:Graph:build/CMakeFiles/calc.dir/calc.cpp.gcno
        -:    0:Data:build/CMakeFiles/calc.dir/calc.cpp.gcda
        -:    0:Runs:6
        -:    1:#include "calc.h"
        -:    2:
        5:    3:int clamp(int value, int low, int high) {
        5:    4:    if (value < low) {
        2:    5:        return low;
        -:    6:    }
        3:    7:    if (value > high) {
        1:    8:        return high;
        -:    9:    }
        2:   10:    return value;
        -:   11:}
        -:   12:
        1:   13:int sum_range(int low, int high) {
        1:   14:    int total = 0;
        5:   15:    for (int i = low; i < high; ++i) {
        4:   16:        total += i;
        -:   17:    }
        1:   18:    return total;
        -:   19:}
```

Let's pick three striking numbers. `return high` went from `#####` to 1 time — that's the upper-bound test case we added doing its work. `sum_range` was walked from start to finish; the for loop body ran 4 times, and `sum_range(1, 5)` adds from 1 to 4, exactly four passes. `return low` records 2 times — the new test case doesn't touch the lower bound, but the first batch's `clamp(-3, 0, 10)` ran again in this batch, and the count went from 1 to 2.

Let's go through the remaining numbers too. The entry on line 3 records 5 times: in the first batch, 5 and -3 each came once; in this batch, 5 and -3 each came once again; add 15 once; 2 plus 3 is exactly 5. Line 15 is the for line and records 5 times; the loop body records only 4 — the extra 1 is the pass where i grows to 5 and the condition fails, so the check was made and the body wasn't entered.

Let's look at how much the decision-line counts grew. Line 4 records 5 times and hit 2, with -3 hitting once in each batch. Line 7 records 3 times and hit 1, which was 15. Line 10 records 2 times, with the in-range 5 going through once in each batch. Which line hit how many times is all there in the table.

`Runs` went from 2 to 6; let's check the arithmetic: there are now three test cases, three in ctest, and the build-time pass that asks for the list plus one run per test — 1 plus 3 is exactly 4 more, and the first batch's 2 runs are still in the count. So when you read the report, keep in mind that the counts in the table are accumulated, piled up from the very beginning to right now. If you want to separate batches, delete the old `.gcda` before running.

At this point we add what's missing, measure again, and repeat: the same loop as the performance analysis introduction in chapter 3 — measure, fill in, measure again. That's where coverage's value lies: it points "which test to add" at a specific line, so we don't have to guess where the gap is.

## Line coverage is a lower bound

100.00% looks complete; let's throw a ladle of cold water on it. Add two more assertions to the tests, `clamp(-1, 0, 10)` and `clamp(11, 0, 10)`: one is 1 below the lower bound, one is 1 above the upper bound, each on the same side as the existing -3 and 15. The lines the two new assertions touch are lines that have already run, and by line coverage's arithmetic that percentage point won't move once they're added.

The -1 and 11 weren't picked at random. Right around the boundaries is where `clamp` is easiest to get wrong — write the condition as `<` or `<=` and the boundary is where it shows. Line coverage measures whether a line ran, not whether the result is right; two versions of code with different behavior can both be 100.00% line coverage. Shuffle the combinations beyond the boundary however you like, that column of numbers doesn't budge.

Let's be explicit about what the number counts. Line coverage counts by line; there's also a measure that counts by branch, where each of a decision's two directions counts as one branch, and the same code's number under that measure is not the same thing as line coverage. This article doesn't go into its definition.

So line coverage is a lower bound: reaching 100% says only that every line was executed, not that every behavior was checked. It works well as a sieve, sifting out the lines never touched. Don't use it as a pass certificate — 100% doesn't stop a miss beyond the boundary.

The lines the sieve turns up still need assertions to check behavior. Take -1 and 11: we write each as an assertion with expected values 0 and 10 respectively; line coverage doesn't move a digit, and the boundary behavior is checked more tightly. Coverage and assertions work as a pair — one points at the location, the other checks right from wrong; without either one, the checking is loose.

## Cross coverage: the same library, another architecture

The 100.00% on the host proves something about the host. Let's change the scene: this library is going to run on an ARM Linux board, compiled by a cross toolchain, run by a different processor; the host's coverage report doesn't reach that far. To know which lines executed on the board, the program running there has to leave its own counts.

The method is still the same coverage set, used in a different place: the cross toolchain compiles with `--coverage`, the program runs under qemu-user, and the report is read with the gcov that ships with the target toolchain. qemu-user is qemu's user-mode emulator; it translates ARM instructions to run on the host's CPU, and the counts are recorded as usual. How to write the toolchain file was sketched in chapter 1's guide to cross-compilation and CMake; the more detailed toolchain-file article hasn't been written yet, so we won't go into it here — we'll get the coverage pipeline working.

The cross-compilation entry point `main.cpp` lives in the example's `arm/` subdirectory; let's see what it calls:

```cpp
#include <cstdio>

#include "calc.h"

int main() {
    std::printf("clamp %d %d\n", clamp(-3, 0, 10), clamp(15, 0, 10));
    std::printf("sum %d\n", sum_range(1, 5));
    return 0;
}
```

For compiling we switch to the ARM g++, with `--coverage` carried over unchanged; the two source files build into one `calc_arm`. The command, as it was:

```terminal
$ arm-none-linux-gnueabihf-g++ -std=c++20 --coverage -I.. ../calc.cpp main.cpp -o calc_arm
```

Two paths in the command need explaining. `main.cpp` is in `arm/`, `calc.cpp` is one level up, hence `../calc.cpp`. `-I..` lets the compiler look one level up for `calc.h`. `--coverage` is written exactly as in the host run, and the cross toolchain recognizes it the same way. It compiled.

Let's report the versions of the tools used in this section: the cross compiler and the target gcov are one set, both from Arm GNU Toolchain 15.2.Rel1. qemu is qemu-arm-static, version 11.1.2. Version numbers follow the machine; yours are probably different. The pipeline is the same one, and the item-by-item versions are collected in the collapsible block below:

::: details Tool versions for the cross-compilation part

```text
交叉编译器: arm-none-linux-gnueabihf-g++ (Arm GNU Toolchain 15.2.Rel1 (Build arm-15.86)) 15.2.1 20251203
目标 gcov: gcov (Arm GNU Toolchain 15.2.Rel1 (Build arm-15.86)) 15.2.1 20251203
qemu: qemu-arm version 11.1.2

```

:::

`calc_arm` is an ARM program, and the host's Linux can't run it directly; we ask qemu-arm-static to execute it:

```terminal
$ qemu-arm-static ./calc_arm
qemu-arm-static: Could not open '/lib/ld-linux-armhf.so.3': No such file or directory
```

The error is about the dynamic linker. An ARM program looks for `/lib/ld-linux-armhf.so.3`; qemu goes looking under the host's root directory, where of course there isn't one. We give it a directory with `-L` so it looks in the toolchain's sysroot for the dynamic linker and libraries:

```terminal
$ qemu-arm-static -L /opt/arm-gnu-toolchain/arm-none-linux-gnueabihf/libc ./calc_arm
clamp 0 10
sum 10
```

Let's read the two output lines: `clamp(-3, 0, 10)` gives 0, `clamp(15, 0, 10)` gives 10, `sum_range(1, 5)` gives 10 — the same as the results on the host. We ran the same command twice in total: one trial run to test the toolchain, one formal run to record; the counts in the report below are accumulated over both.

When the program exits, we see two count files in the run directory: `calc_arm-calc.gcda` and `calc_arm-main.gcda`. The naming is the executable's name followed by the source file's name; each source file keeps its own.

For reading the report we switch gcov. The host's gcov reading cross counts throws version warnings, so we use the toolchain's own `arm-none-linux-gnueabihf-gcov`, which reads without warnings. The report looks like this:

```text
File '../calc.cpp'
Lines executed:90.91% of 11
Creating 'calc.cpp.gcov'
```

```text
        4:    3:int clamp(int value, int low, int high) {
        4:    4:    if (value < low) {
        2:    5:        return low;
        2:    7:    if (value > high) {
        2:    8:        return high;
    #####:   10:    return value;
        2:   13:int sum_range(int low, int high) {
        2:   14:    int total = 0;
       10:   15:    for (int i = low; i < high; ++i) {
        8:   16:        total += i;
        2:   18:    return total;
```

90.91%, lower again than the host's 100.00%. Let's see where it differs: exactly at line 10, `return value`. One thing to spell out before the numbers: the `.gcda` from the cross run accumulated two runs (we said it ran twice), so the numbers in the listing are twice a single run — the `Runs` line at the top of the report says 2, the same reasoning as the host's first report. Of the two values `main` passes to `clamp`, -3 is below the lower bound and takes `return low`, 15 is above the upper bound and takes `return high`; no value from the middle of the range was passed, so `return value` never executed, and `#####` records that faithfully. The values passed in are just those; the report doesn't cover for us.

If some day you want to fill this in, the method is the same as the host run: add an in-range input to `main`, say `clamp(5, 0, 10)`, and `return value` gets a count. This article doesn't make that change; we stop at 90.91% as it is.

Let's lay out the two boundaries honestly; both are limits inherent to the pipeline:

::: warning qemu-user is not a real development board
qemu-user translates ARM instructions to execute on the host's CPU; the program's logic works, and counts are recorded as usual. But remember that the peripherals and timing on the board are not the same as in the qemu environment; what ran under qemu cannot be counted as what ran on the board. To verify the board's own behavior, the program has to run on a real development board.
:::

::: warning gcov versions have to match
`.gcda` was written by GCC 15.2.1, while our host's gcov is 16.2.1. In practice the host gcov reads it and produces the report, but it adds a reminder about versions: `version 'B52*', prefer 'B62*'`. The matching approach is to read with the gcov that ships with whichever toolchain compiled it: `arm-none-linux-gnueabihf-gcov` is the same version as the cross compiler and reads without warnings.
:::

Let's put the two pipelines side by side (the cross section is an excerpt, just the key lines); the mechanism is the same set: compile with `--coverage`, run to write `.gcda`, gcov reads both files and produces the report. The difference is two places: the compile uses the cross toolchain, the run happens under qemu-user, and the gcov that reads the report follows the toolchain. Once the host set is familiar, the cross side is just walking the same path with a different set of tools.

## Running tests on the board: where it differs

The qemu-user section was actually run; the commands and output are above. Running tests on the board is something this article didn't test: there's no board at hand, so we won't invent a procedure — we'll just be clear about where it differs.

Compared with qemu-user, running tests on the board adds three layers; let's lay them out one by one. Deployment is the first: the test executable and the library under test have to get into the board's filesystem — network copy, mounting, flashing an image, whatever the route, it only counts once it's in the board. The runtime environment is the second: the board has its own libc, and the dynamic linker and library versions are the board's set; under qemu we could still point `-L` at a directory as a stopgap, but on the board there's no such buffer.

Getting the results back is the third layer. When the tests finish, besides pass or fail they leave `.gcda` count files, and those have to come back off the board before there's a report to read. None of the three layers touches the coverage mechanism itself — it's identical on both sides, and the cross-coverage section above already walked it once. What's extra on the board is deployment and getting results back, solving how to get the build output in and how to get the results out. We didn't test on a board in this article, and we won't invent a single word of the concrete procedure.

Why we stopped at qemu-user — let's put the reason on the table. Boards differ in model, image, and flashing method, each with its own set; written out as steps it becomes an operation manual for one particular board, and switching boards it no longer matches. The qemu-user section has nothing to do with board model, the commands run anywhere, which is why it made it into this article. The board leg is beyond the boundary of what this article tested.

This article's boundary is out in the open. qemu-user already stops a good part of the "it compiles but the logic is wrong" class of problems — instructions go as ARM, counts accumulate as ARM. What it can't catch is the variables that exist only on the board.

## The five articles of the testing chapter

At this point the testing chapter's five articles are complete; let's line them up again: [Choosing a test framework][ch04-01] picks the framework, [Catch2 basics][ch04-02] writes test cases, [Advanced techniques][ch04-03] lays out the advanced patterns, [Mocks and test isolation][prev] keeps dependencies apart, and this article hooks up coverage and takes the same mechanism into a cross-compilation setting.

Once you can write tests, run them, and measure them, the remaining question is using them on real things. Two articles in the practice track, on config files and logging, will put tests to work on real libraries; other real-dependency scenarios don't have written articles yet, and we won't make promises without an article behind them.

If the project on your hands already runs tests, add `--coverage` and measure once; wherever the percentage lands and wherever `#####` points, that's where to start filling in.

## On reproducible output

Coverage percentages follow the source; every number we've pasted obeys that rule. Leave `calc.cpp` alone and the 11 executable lines stay put, so 45.45% and 100.00% stay put. Change one line of source and the denominator changes, and the numbers follow.

The reports we pasted come from one actual run: WSL2, GCC 16.2.1, CMake 4.4.4, Catch2 v3.16.1, 2026-11-29.

The cross section's tool versions get their own note too; they follow the machine: Arm GNU Toolchain 15.2.Rel1, qemu-arm 11.1.2; `qemu-arm-static` in the command is the binary name on this machine, and the sysroot path is wherever the toolchain was installed. Change versions and paths and the wording of errors may change with them; the pipeline doesn't.

The count files accumulate, and the `Runs` line records it clearly. The counts we pasted accumulated to 6, including the first batch's 2. When you measure yourself, if you want to count from scratch, delete the old `.gcda` and run again; if you want accumulation, let it pile up.

The paths in the report are from that time. `/tmp/covdemo/calc.cpp` is where that experiment put the source; the Graph and Data lines record where the files are in the build tree. What you run will produce your own paths; line numbers and percentages don't change with them.

## Accompanying example

Let's go through the example directory: six files plus an `arm/` subdirectory under `code/examples/vol7/testing/coverage/`:

- `calc.h` declares `clamp` and `sum_range`, four lines in total.
- `calc.cpp` is the implementation of the two functions; the full text was pasted in the body.
- `test_calc.cpp` is the first batch, one test case with two assertions, checking an in-range value and the lower bound.
- `test_calc_extra.cpp` is the second batch, adding one for the upper bound and one for `sum_range`; both were pasted in full above.
- `CMakeLists.txt` pulls Catch2 v3.16.1 with FetchContent (the details are in [FetchContent and CPM.cmake][fetch-cpm]), builds the `calc` library and `test_calc`, compiles both test files into the same executable, and wires up `catch_discover_tests` at the end.
- `README.md` records the build commands and the key things to look at; the host commands all come from there, and the cross part's three commands are pasted from the actual record.
- `arm/main.cpp` is the cross-compilation entry point, calling `clamp(-3, 0, 10)`, `clamp(15, 0, 10)`, and `sum_range(1, 5)`, printing two lines.

If you want to walk it yourself, go into the example directory and run the four commands in the README, then open `calc.cpp.gcov` and count the `#####`. Take `test_calc_extra.cpp` out of `add_executable`'s source list, delete the old `.gcda` in build (or switch to a clean build directory), rebuild and retest, measure again — 45.45% comes back. `.gcda` piles up every run; don't delete the old ones and you'll still see 100.00%.

## References

- [GCov page of the GCC manual][gcov-docs] — the usage of `--coverage` and gcov comes from here.
- [Catch2 repository][catch2-repo] — the v3.16.1 that the example pins, and the docs for the test macros.

[prev]: 04-mock-and-isolation.md
[ch04-01]: 01-framework-selection.md
[ch04-02]: 02-catch2-basics.md
[ch04-03]: 03-catch2-advanced.md
[presets]: ../chapter01-cmake-fundamentals/04-cmake-presets.md
[fetch-cpm]: ../chapter02-dependencies/02-fetchcontent-and-cpm.md
[gcov-docs]: https://gcc.gnu.org/onlinedocs/gcc/Gcov.html
[catch2-repo]: https://github.com/catchorg/Catch2
