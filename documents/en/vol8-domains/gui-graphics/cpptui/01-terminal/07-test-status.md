---
title: "07 · Write a Test for the Status Line and Watch It Fail"
chapter: 1
order: 7
description: "Swap the two arguments for the channel count and get CTest to report a failure. Once we swap them back and the test passes, why are the checkboxes on the two lines still out of alignment?"
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["06 · Telling Titles from Readings at a Glance Without Color"]
related: ["08 · Reading `雪` as a Single Code Point"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/01-terminal/07-test-status.md
  source_hash: 40678b3236a032e0e8379e9f0d856432304ba71c8c90715f486d614647385d77
  translated_at: '2026-12-29T06:06:27+00:00'
  engine: anthropic
  token_count: 1461
---

# 07 · Write a Test for the Status Line and Watch It Fail

```text
通道  4/3
SCK   [x]
```

Compare this with [last time's graph paper](./06-monochrome.md). The readings start in cell seven, and the `4` and `[` line up. If layout were your only job, you could call it a day.

But according to that line, the instrument has only three channels, and somehow I've turned on four.

When we [wrote our first line of channel status](./02-first-line.md), we tried swapping those two numbers. In a program this small, you can probably spot the reversal at a glance. Once we have dozens of readings on the screen and need to check each one after every code change, I'm not so sure I'd catch it every time. While we still have just one line, let's write down for the computer what you just checked.

## Pick out the part of the screen we can check on its own

Today we'll have the program simulate a four-channel instrument with three channels on. I'd like to express that directly as `status(3, 4)`. Its job is to put together the status line. For now we won't worry about where the line goes or what color it should be.

Replace `main.cpp` in `~/my-tui` with the program below. While we're at it, let's have the program pad the labels with the spaces we added by hand last time. To make comparison easy, we'll write the name of the same clock signal twice, once in English and once in Chinese.

```cpp
#include <iostream>
#include <string>

std::string status(int visible, int total) {
    return "通道  " + std::to_string(visible) + '/' + std::to_string(total);
}

int main() {
    std::cout << "\x1b[1;7m SPI \x1b[0m\n\n";
    std::cout << status(3, 4) << '\n';
    for (std::string label : {"SCK", "时钟"}) {
        label.resize(8, ' ');
        std::cout << label << "[x]\n";
    }
}
```

Look at `status`. It doesn't even touch `std::cout`. In principle, all we need to do to check its work is compare the string it returns. There's only one call in `main` right now, so let's check the call site, too. We'll have the test look for `通道  3/4` (Channels 3/4) directly in the output, including those two spaces in the middle.

## Have CTest run the program for you

From here on, we'll gradually add several little programs we can run independently. Rather than memorize a compiler command for each one, we'll let CMake manage the project and use its companion tool CTest to run the tests. Create `CMakeLists.txt` beside `main.cpp`:

```cmake
cmake_minimum_required(VERSION 3.20)
project(MyTui LANGUAGES CXX)
add_executable(tui main.cpp)
target_compile_features(tui PRIVATE cxx_std_23)
enable_testing()
add_test(NAME status.line COMMAND tui)
set_tests_properties(status.line PROPERTIES PASS_REGULAR_EXPRESSION "通道  3/4")
```

The first four lines name the project `MyTui`, specify that we want to build a program called `tui` from `main.cpp`, and require a compiler with support for at least C++23 mode. I set the minimum CMake version to 3.20 because [starting with that release](https://cmake.org/cmake/help/latest/release/3.20.html) we can express this requirement with `cxx_std_23`.

`enable_testing()` enables testing, and [`add_test`](https://cmake.org/cmake/help/v3.20/command/add_test.html) registers a test called `status.line`. Can you find a mention of `visible` or a call to `status` anywhere in that configuration? Neither is there. All CTest knows is to run `tui` and match the output against the regular expression on the last line. Our expression is simple. It looks for that exact string of text.

Back in the project root, run these commands. We'll be using them often:

```bash
cd ~/my-tui
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

`-S .` tells CMake to read the configuration in the current directory, and `-B build` tells it to put the generated build files in `build`. `--build build` builds the program using the configuration in that directory. `--parallel 2` lets the build tool run at most two jobs at once. CTest also looks in `build` for tests and prints the program's output only on failure. Look for this line in the report:

```text
100% tests passed out of 1
```

## The test passed. Dare we swap the arguments

Leave the test alone. Change just one call in `main.cpp`, replacing `status(3, 4)` with `status(4, 3)`. You haven't touched the project configuration, so you only need to rebuild and run the tests:

```bash
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

Here's an excerpt from the failure report, with terminal styling and trailing spaces omitted:

```text
1/1 Test #1: status.line ......................***Failed  Required regular expression not found. Regex=[通道  3/4
]  0.00 sec
 SPI

通道  4/3
SCK     [x]
时钟  [x]

0% tests passed, 1 tests failed out of 1

The following tests FAILED:
	  1 - status.line (Failed)
```

The text after `Regex=` is what CTest was looking for. A few lines farther down, the title looks fine but the channel count reads `4/3`. Now that we know the test can catch incorrect arguments, restore the call to `status(3, 4)` and run those two commands again to confirm that the test passes once more.

::: warning How much does this test actually check?
[`PASS_REGULAR_EXPRESSION`](https://cmake.org/cmake/help/latest/prop_test/PASS_REGULAR_EXPRESSION.html) looks for a match in the output. The normal process exit code doesn't enter into this decision. Even if you printed the correct `通道  3/4` in a debug message and the status line users actually saw said `4/3`, the condition could still be satisfied. Once the main program no longer needs to print the status line, we'll move the check into a little program of its own.
:::

## There's still something wrong in that failure report

Now run the program you just built. Mind the path: `./tui` is still the copy you compiled manually. The one CMake built here is `./build/tui`.

```bash
./build/tui
```

![The terminal now shows a channel count of 3/4, but the checkbox beside `时钟` (Clock) sits two columns to the left of the one beside SCK](../images/terminal/byte-padding.png)

How did the second `[` end up two cells to the left? Look back at the failure report and you'll see that the two `[x]` boxes didn't line up there, either. The test failed, you fixed `4/3`, and now the test passes. Those two brackets have been out of line the whole time.

Pipe the program's output to `od` and check the results of the two calls to `resize(8, ' ')`:

```bash
./build/tui | od -An -tx1
```

```text
 1b 5b 31 3b 37 6d 20 53 50 49 20 1b 5b 30 6d 0a
 0a e9 80 9a e9 81 93 20 20 33 2f 34 0a 53 43 4b
 20 20 20 20 20 5b 78 5d 0a e6 97 b6 e9 92 9f 20
 20 5b 78 5d 0a
```

`53 43 4b` is `SCK`, and there are five `20` bytes before the first left bracket, `5b`. The label on the next line starts with `e6`. `时` takes `e6 97 b6` and `钟` takes `e9 92 9f`, leaving just two `20` bytes before the second `5b`. Yet both padded labels add up to eight bytes.

In C++23, [`std::string::resize`](https://en.cppreference.com/w/cpp/string/basic_string/resize.html) adjusts the number of `char` elements. In our UTF-8 environment that's exactly the byte count here. `SCK` plus five spaces takes eight cells. At two cells per Chinese character, `时钟` plus two spaces takes just six. There are our two missing cells.

You might be tempted to change eight to ten. That gives each line two more spaces, leaving the original gap intact. Besides, if a name is longer than eight bytes, `resize` will cut off the excess. What if the cut lands in the middle of a Chinese character's encoding? We need to know [which byte marks the end of a character](../02-text/08-utf8.md) first.

The reference project includes this [main.cpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch01-terminal/main.cpp) and [CMakeLists.txt](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch01-terminal/CMakeLists.txt). The latter also covers several little programs from earlier in the chapter. In your own directory, you can stop at the `set_tests_properties` line.
