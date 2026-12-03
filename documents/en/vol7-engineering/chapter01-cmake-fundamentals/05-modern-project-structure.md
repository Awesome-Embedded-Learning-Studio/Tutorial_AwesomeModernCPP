---
title: "Modern CMake project structure — where directories go and how to split CMakeLists"
description: "Rearranging a flat-directory project into a multi-directory skeleton: the root CMakeLists handles only global concerns, src, app, tests, and include each own their piece, include reaches consumers through PUBLIC, and source files are listed explicitly rather than GLOBbed"
chapter: 7
order: 5
tags:
  - host
  - cpp-modern
  - intermediate
  - CMake
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 17
prerequisites:
  - "vol7 ch00 01: What is CMake — the two-stage pipeline of a build system generator"
  - "vol7 ch00 02: The target mental model — treat a target as an object, PUBLIC/PRIVATE/INTERFACE are usage requirements"
  - "vol7 ch00 03: Dependencies and the C++ standard — the modern way to write find_package and cxx_std_NN"
  - "vol7 ch00 04: CMakePresets.json — from the old cmake -D way to reproducible --preset builds"
related:
  - "Cross-compilation and a Simple Guide to CMake"
  - "Installing and distributing libraries"
translation:
  source: documents/vol7-engineering/chapter01-cmake-fundamentals/05-modern-project-structure.md
  source_hash: 37a9ba257700320660ce4ae01ba092c35af75272d843d3d2f52eebf49556266e
  translated_at: '2026-12-03T16:13:54+00:00'
  engine: deepseek-flash
  token_count: 7101
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# Modern CMake project structure — where directories go and how to split CMakeLists

The previous four articles all set projects up in one single directory. The minimal project in 01 was one `CMakeLists.txt` at the root plus a `main.cpp`, and the examples in 03 and 04 were flat as well. 02 went half a step further, with headers moving into `include/` and the implementation into `src/`, but the configuration for the three targets fmt, mylib, and app still huddled in the root `CMakeLists.txt`, where anyone could read anyone else's settings.

In this article we lay greet out as a multi-directory skeleton. How to divide the directories, what goes in each one, how many pieces to split CMakeLists into, and what each piece covers — once it's laid out we run a build and the tests, and finally deal with a choice every project runs into: do you list source files one at a time, or let `file(GLOB)` harvest them from the directory. By the end you'll have a skeleton you can build from, and your own small project can move right into it.

## A flat single directory runs out of room

A flat-directory project is fine at two or three files; with 01's pair — a `CMakeLists.txt` and a `main.cpp` — one directory is actually cleaner. The trouble starts once the file count grows. In the introduction, when we split greet from one `main.cpp` into `main.cpp`, `greet.cpp`, and `include/greet.h`, the things to remember ballooned into a pile: which files to compile, which directory the headers sit in, which `.o` has gone stale ([more files means more things to track][intro-files]). Back then we typed the commands by hand, the directory was flat, and none of these things had a home of its own — it all lived in your head.

Once CMake took over, the things to remember moved into `CMakeLists.txt`, but the directory was still flat. The project in 02 took half a step, splitting `include/`, `src/`, and `fmt/` into separate directories, while the configuration all stayed in a single file at the root. At a hundred lines it's still readable; at three hundred, when you want to add an executable for the tests, you have to hunt for a spot between three unrelated target configurations, and after you've wedged it in you still have to go back and check whether you broke someone else along the way. You change one place, and what you have to worry about is the whole file.

So splitting happens on two levels. One is the directory level, letting files pile up by role — library code, executables, tests, public headers, each back to its own directory. The other is the CMakeLists level, letting configuration follow the directory, so the targets in each directory are managed by that directory's own `CMakeLists.txt`. The mechanism CMake gives you for this is one command: `add_subdirectory()`. Let's lay greet out for real below.

## Laying greet out across four directories

The skeleton project lives in the repository's examples directory, under code/examples/vol7/cmake-fundamentals/05-project-structure/. We use `find` to list all its files, eight of them in total:

```terminal
$ find . -type f | sort
./app/CMakeLists.txt
./app/main.cpp
./CMakeLists.txt
./include/greet/greet.h
./src/CMakeLists.txt
./src/greet.cpp
./tests/CMakeLists.txt
./tests/test_greet.cpp
```

Sorted by role: one `CMakeLists.txt` at the root handles global concerns. `src/` holds the library implementation, `tests/` holds the tests, `app/` holds the executable, `include/` holds the public headers, and `greet.h` lives in `include/greet/`, with one more layer split off by library name. The three subdirectories each carry their own `CMakeLists.txt`, managing the targets in its own directory. Let's start with the root `CMakeLists.txt`; its entire contents run eight lines:

```cmake
cmake_minimum_required(VERSION 3.20)
project(greet_proj LANGUAGES CXX)

add_subdirectory(src)
add_subdirectory(app)

include(CTest)
add_subdirectory(tests)
```

You read the `cmake_minimum_required` and `project` lines one by one back in [What is CMake][what-is-cmake]: they declare the minimum CMake version the project needs, name the project `greet_proj`, and declare that it uses C++. What's genuinely new is `add_subdirectory`. Take `add_subdirectory(src)`: CMake goes off and reads the `CMakeLists.txt` in `src/`, and the targets defined in that directory join the whole project — same story for `app` and `tests`. `include(CTest)` pulls in the CTest module, and it sits ahead of `add_subdirectory(tests)` so that the tests registered in `tests` can get into ctest's list. Counting it up, the root file has not one line of `add_library` or `add_executable`; every library and executable definition has dropped down into a subdirectory, leaving only global concerns at the root: the version declaration, the project name, and which directories to hang into the build.

Next, the two files in `src/`. Here's the whole contents of `src/CMakeLists.txt`:

```cmake
add_library(greet greet.cpp)

target_include_directories(greet PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../include")
```

`add_library(greet greet.cpp)` creates the library target with the source file listed explicitly in the parentheses — for now just the one `greet.cpp`. It doesn't say STATIC or SHARED, and the build output will tell you straight out which one it compiled to by default; you'll see it when we paste the build output further down. The second line hangs the include directory onto greet as PUBLIC. `CMAKE_CURRENT_SOURCE_DIR` is a built-in variable that expands to the absolute path of the directory holding the current `CMakeLists.txt`, which is `src/`. `../include` goes up one level from `src/` to the project root's `include/`. Back in 02, when we wrote `target_include_directories(mylib PUBLIC include)`, the library definition and `include/` both sat at the project root, so writing the directory name was enough. Now that the file defining the library has moved into `src/`, the path has to be written from where `src/` stands.

Let's paste the implementation, `greet.cpp`:

```cpp
#include "greet/greet.h"

std::string greet(const std::string& name) {
    return "你好，" + name + "！";
}
```

And the header, `include/greet/greet.h`, while we're at it:

```cpp
#pragma once

#include <string>

std::string greet(const std::string& name);
```

You've seen the contents of the implementation and the header before — they looked like this in the introduction. The only new thing is their location: `greet.h` moved into `include/greet/`, one more layer split off by library name. With that layer in place, the `#include "greet/greet.h"` written in code, read from the project root's point of view, carries the library's name in its own path. Someday when the project has a second library, its headers go into a subdirectory named after itself, and you won't have two libraries fighting over the same file name at the root of `include/`.

Now `app/CMakeLists.txt`:

```cmake
add_executable(greet_app main.cpp)

target_link_libraries(greet_app PRIVATE greet)
```

Two lines, the same shape you saw in 02: define the executable target `greet_app` and link `greet`.

Here's app's `main.cpp` too:

```cpp
#include <iostream>

#include "greet/greet.h"

int main() {
    std::cout << greet("世界") << '\n';
    return 0;
}
```

Look at the include line once you've pasted the above. Compared with the introduction, it has changed: `main.cpp` includes `greet/greet.h` instead of `greet.h`, and the extra `greet/` is exactly the subdirectory layer the header now lives in.

Let's also paste `tests/CMakeLists.txt`:

```cmake
add_executable(test_greet test_greet.cpp)

target_link_libraries(test_greet PRIVATE greet)

add_test(NAME smoke COMMAND test_greet)
```

The first two lines of the tests file should look familiar on sight, same as app: define an executable target, link `greet`. The third line, `add_test`, is a new face: `add_test(NAME smoke COMMAND test_greet)` registers `test_greet` as a test named smoke and hands it over to ctest's management.

Finally, `tests/test_greet.cpp`:

```cpp
#include <iostream>

#include "greet/greet.h"

int main() {
    const std::string want = "你好，世界！";
    const std::string got = greet("世界");
    if (got != want) {
        std::cerr << "greet(\"世界\") 得到 \"" << got << "\"，期望 \"" << want << "\"\n";
        return 1;
    }
    std::cout << "greet: ok\n";
    return 0;
}
```

`test_greet.cpp` differs from the checking program in the introduction by one include line: the introduction version wrote `greet.h`, while here it follows the header's new home and writes `greet/greet.h` — the same shift as `main.cpp` above. The rest you read in the introduction: call `greet("世界")` once, compare the result against the expected value, print one line `greet: ok` and return 0 if they match, or print both values and return 1 if they don't. That return code is the evidence ctest uses further down to judge whether the test passed.

Eight files covered. Let's run it. The output below comes from running on a Linux x86_64 machine (WSL2), GCC 16.2.1, CMake 4.4.4, Ninja 1.13.2 — the same computer as in the introduction. Configure:

```terminal
$ cmake -B build -G Ninja
-- The CXX compiler identification is GNU 16.2.1
-- Detecting CXX compiler ABI info
-- Detecting CXX compiler ABI info - done
-- Check for working CXX compiler: /usr/sbin/c++ - skipped
-- Detecting CXX compile features
-- Detecting CXX compile features - done
-- Configuring done (0.3s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/cmake-struct.Veamoe/greet_proj/build
```

You read this sequence line by line back in 01: take the compiler's measure, write the cache, generate the build files. The differences are all small: the compiler moved up from GCC 16.1.1 to 16.2.1, the build tree landed in `/tmp/cmake-demo` that time and this time under `/tmp/cmake-struct.Veamoe/greet_proj`, and the time went from 0.2 seconds to 0.3. Build:

```terminal
$ cmake --build build
[1/6] Building CXX object src/CMakeFiles/greet.dir/greet.cpp.o
[2/6] Building CXX object app/CMakeFiles/greet_app.dir/main.cpp.o
[3/6] Building CXX object tests/CMakeFiles/test_greet.dir/test_greet.cpp.o
[4/6] Linking CXX static library src/libgreet.a
[5/6] Linking CXX executable tests/test_greet
[6/6] Linking CXX executable app/greet_app
```

Six steps: three compiles, three links. The question `add_library` left hanging gets its answer on this line — `Linking CXX static library src/libgreet.a` — an `add_library` without a type produces a static library by default. The path prefixes in the steps are also worth reading: `greet.cpp.o` is compiled into `src/` in the build tree, `main.cpp.o` under `app/` — the build artifacts follow the CMakeLists directory split, not one new file appears in the source tree, still the out-of-source build arrangement from 01.

Now that it's built, let's run the executable:

```terminal
$ ./build/app/greet_app
你好，世界！
```

You find the executable under `build/app/`, mirroring `app/` in the source tree. The output is identical to the first program in the introduction: `你好，世界！`. The same greeting, from a single file, hand-typed `g++`, and a flat directory all the way to a library plus executable plus tests across multiple directories — the behavior never changed. Let's run the tests too:

```terminal
$ ctest --test-dir build --output-on-failure
Test project /tmp/cmake-struct.Veamoe/greet_proj/build
    Start 1: smoke
1/1 Test #1: smoke ............................   Passed    0.00 sec

100% tests passed out of 1

Total Test time (real) =   0.00 sec
```

The smoke test runs `test_greet`, which exits 0, and ctest records it as Passed. We change nothing and build once more:

```terminal
$ cmake --build build
ninja: no work to do.
```

Ninja says there's no work to do. Incremental build decides at the granularity of a single file; source files that didn't move don't get recompiled. You saw this idea in 01 when we talked about the configure cache — the build side runs on the same logic.

The skeleton works end to end at this point. Let's look back and count what it bought us. Want to drop the tests? Comment out the two lines `include(CTest)` and `add_subdirectory(tests)` in the root `CMakeLists.txt`, and `src` and `app` don't feel it at all. Want to add a demo executable? Create a directory, drop it in, add one `add_subdirectory` line at the root, and demo's own CMakeLists manages itself. Each directory gets one responsibility, each CMakeLists one scope, and changes stop locally.

## Why include/ exists on its own

`app/main.cpp` writes `#include "greet/greet.h"`, but you won't find a folder named greet under `app/` — `greet.h` lives in the project root's `include/greet/`. How does the compile step get away with it? Through the include search path. When the compiler gets a directive like `#include "greet/greet.h"`, it goes looking in the search paths it was told about. The search path for the `app` target comes from this line in `src/CMakeLists.txt`:

```cmake
target_include_directories(greet PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../include")
```

When [The target mental model][target-model] covered usage requirements, we measured PUBLIC's propagation: mylib marks `include` as PUBLIC, and downstream app's compile command picks up an extra `-I.../include`, while fmt, marked PRIVATE, doesn't. Same thing in the skeleton: greet hangs its own `include/` on PUBLIC, which amounts to declaring "I need it to compile, and anyone linking me needs it too". app links greet with `target_link_libraries(greet_app PRIVATE greet)`, greet's PUBLIC part flows across the link, and `greet_app`'s compile command comes away with a search path pointing at the skeleton root's `include/`. Same for tests: `test_greet` links greet, the same PUBLIC path flows across, and the `#include "greet/greet.h"` in `test_greet.cpp` finds its header the same way.

Let's walk the whole chain from end to end. The `include/` directory collects the public headers. The PUBLIC in `src/CMakeLists.txt` hangs that directory onto greet. app and tests link greet, and the path is passed to them as a usage requirement. Their source files write `#include "greet/greet.h"`, and the compiler finds `include/greet/greet.h` in the path it was handed. Not one link in the chain works because a file happened to sit next door.

To verify it by hand, the methods from 02 both demonstrate: configure again with a different Generator, Unix Makefiles, read app's `flags.make`, and you'll see the `-I` pointing at `include/` in `CXX_INCLUDES`. To verify the reverse, change that PUBLIC line in `src/CMakeLists.txt` to PRIVATE, and `app`'s `main.cpp` immediately fails to compile. You've seen the error twice in the introduction — that `fatal error: No such file or directory`, only this time the file name went from `greet.h` to `greet/greet.h`, following the path written in the `#include`. With the skeleton as it stands you can run both experiments yourself; this article doesn't rerun them, since 02's propagation measurement already laid the mechanism out plainly.

`include/` exists as its own directory to serve the chain above: it separates the public headers from the implementation and gives PUBLIC a clear place to hang. Later, if the library needs internal headers for its implementation, we put them in `src/` alongside the implementation, not in `include/`. One set public, one set private, and the boundary is the directory itself.

## How tests get hooked into ctest

We already pasted ctest's output above; let's look at how the three pieces work together, one at a time: `include(CTest)` in the root `CMakeLists.txt`, `add_test` in `tests/CMakeLists.txt`, and the ctest command in the terminal.

`include(CTest)` pulls in the CTest module, and its position in the root file deserves a word: CMake executes the root file from top to bottom, so by the time `add_subdirectory(tests)` goes off to read the tests directory, CTest is already switched on, and the `add_test` line inside tests is registering on a mechanism that's already running. The registration in `tests/CMakeLists.txt` is that last line:

```cmake
add_test(NAME smoke COMMAND test_greet)
```

The CMake manual's syntax line for `add_test` is `add_test( NAME <name> COMMAND <command> [ <arg>... ] ... )`, and its one-sentence description is `Adds a test called <name>`, registering a test called `<name>`. In our line, the name is smoke and the command is `test_greet`.

The command we run the tests with is `ctest --test-dir build --output-on-failure`. `--test-dir build` tells ctest which build directory to look in for registered tests, without cd-ing into `build` first. Let's read the output once more: in `Start 1: smoke`, 1 is the number and smoke is the name. `1/1 Test #1: smoke ... Passed` — one test, passed. The last two lines are the summary: `100% tests passed out of 1`, one out of one test passed, total time 0.00 seconds.

ctest looks at the test command's exit code; our `test_greet` exits 0 when things are normal, and the Passed in the output above is what that buys. The test itself does no heavy lifting, so it finishes too fast to measure.

Let's pause here and look at the relationship between `add_test` and targets. `test_greet` itself is an unremarkable executable target made by `add_executable`, treated just like `greet_app`: links greet, has its own source file. `add_test` creates nothing; it just adds a row to ctest's register — "the name is smoke, run test_greet". To CMake, a test and a plain executable are the same kind of target, and whether one goes into ctest's table is decided by that one `add_test` line.

`include(CTest)` can also be turned into a switch — wrap it together with `add_subdirectory(tests)` in an `option` condition, and pick whether to build tests with `-D` at configure time, so a machine that doesn't need tests can skip them entirely. This article doesn't expand on that spelling.

## Source files get listed explicitly

The skeleton's `add_library(greet greet.cpp)` in `src/CMakeLists.txt` lists the source files one by one in the parentheses. With a single file nobody thinks twice about the spelling, but once `src/` has eight or ten `.cpp` files the temptation shows up: use `file(GLOB)` to harvest every source file in the directory, and adding a file doesn't even require touching the CMakeLists. Whether that temptation is worth it — let's measure it.

We copy the skeleton for the experiment; `glob_proj` in the output below is it. `src/CMakeLists.txt` switches to the GLOB spelling:

```cmake
file(GLOB GREET_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
add_library(greet ${GREET_SOURCES})

target_include_directories(greet PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../include")
```

`file(GLOB ...)` collects the matched files into a variable — here all the `.cpp` files under `src/` — and `add_library` uses that variable as the source list. We clear `build` and rebuild:

```terminal
$ rm -rf build && cmake -B build -G Ninja > /dev/null && cmake --build build
[1/6] Building CXX object src/CMakeFiles/greet.dir/greet.cpp.o
[2/6] Linking CXX static library src/libgreet.a
[3/6] Building CXX object tests/CMakeFiles/test_greet.dir/test_greet.cpp.o
[4/6] Building CXX object app/CMakeFiles/greet_app.dir/main.cpp.o
[5/6] Linking CXX executable app/greet_app
[6/6] Linking CXX executable tests/test_greet
```

Count the steps: six, the same artifacts as the skeleton run, with the order a bit different. Once `greet.cpp.o` is compiled, `libgreet.a` links right away, whereas the skeleton run did all three compiles back to back before it got to linking.

That's the end of the convenience demonstration; now for the cost. We add a new file `extra.cpp` to `src/`, defining a new function `shout`, and add a call to it in `app/main.cpp`. Not a character in the CMakeLists changes, and we build directly (the compile error in `main.cpp` is unrelated to GLOB and has been cut out):

```terminal
$ cmake --build build
[1/2] Building CXX object app/CMakeFiles/greet_app.dir/main.cpp.o
ninja: build stopped: subcommand failed.
```

The error we cut out is `'shout' was not declared in this scope`, a side effect of this experiment: shout's declaration isn't in any header `main.cpp` includes, so `main.cpp` doesn't compile. It has nothing to do with GLOB, and we won't use it as evidence. The evidence is the step list the build planned: `[1/2]`, two steps total — compile `main.cpp`, link `greet_app`. The step that compiles `extra.cpp` isn't on the list; the build system has no idea this file arrived.

Why doesn't it know? Let's go back to the configure step. GLOB expands at configure time: CMake reads the `file(GLOB ...)` line, lists the `.cpp` files present in the directory at that moment, writes the list into the build files, and the list is fixed from that instant on. `extra.cpp` appeared after configure, and not a character of `CMakeLists.txt` changed, so the list in the build system's hands is still the old one. It received no signal, and has no idea it should go back and ask CMake again.

So let's configure once more and look:

```terminal
$ cmake -B build -G Ninja
-- Configuring done (0.0s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/cmake-struct.Veamoe/glob_proj/build

$ cmake --build build
[1/5] Building CXX object src/CMakeFiles/greet.dir/extra.cpp.o
[2/5] Linking CXX static library src/libgreet.a
[3/5] Building CXX object app/CMakeFiles/greet_app.dir/main.cpp.o
[4/5] Linking CXX executable tests/test_greet
ninja: build stopped: subcommand failed.
```

(The `main.cpp` error is still there verbatim, also cut out.) `extra.cpp.o` shows up in the first step this time; GLOB expanded again during this configure, and the new file joined the list. Same CMakeLists, same new file, and the only thing deciding whether the build steps include it is whether a reconfigure happened in between. When 01 covered the two-stage pipeline it told us configure only needs rerunning when `CMakeLists.txt` changes, files are added, or the Generator switches. GLOB takes the "files are added" event off `CMakeLists.txt`, and the signal to rerun goes with it.

We're not the first to look at it this way. The CMake manual says plainly in the `file()` command documentation that it isn't recommended; here's the passage verbatim:

> We do not recommend using GLOB to collect a list of source files from your source tree. If no CMakeLists.txt file changes when a source is added or removed then the generated build system cannot know when to ask CMake to regenerate. The CONFIGURE_DEPENDS flag may not work reliably on all generators, or if a new generator is added in the future that cannot support it, projects using it will be stuck. Even if CONFIGURE_DEPENDS works reliably, there is still a cost to perform the check on every rebuild.

The manual gives three layers of reasons in that passage. The first layer is exactly what we just measured: when sources are added or removed and `CMakeLists.txt` doesn't change, the generated build system doesn't know to ask CMake to regenerate. The second layer covers CONFIGURE_DEPENDS — that flag isn't reliable on every generator. The third layer is cost: even if it works reliably, every rebuild pays for the check. The manual gives its syntax line on the same page, `file( GLOB <variable> [ LIST_DIRECTORIES true | false ] [ RELATIVE <path> ] [ CONFIGURE_DEPENDS ] <globbing-expressions> )`, with CONFIGURE_DEPENDS an optional flag. As for how it actually works, this time we run the whole experiment through, every step out in the open.

We copy the skeleton once more for the experiment; `glob_full` in the output below is it, and the only difference from the skeleton is `src/CMakeLists.txt`:

```cmake
file(GLOB GREET_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
add_library(greet ${GREET_SOURCES})

target_include_directories(greet PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../include")
```

We start from a clean state. The configure output corresponds line for line with the skeleton run above; you've seen the taking-stock and Generating lines, so they're cut here. The build output has changed — one extra line at the top:

```terminal
$ cmake -B build -G Ninja
-- Configuring done (0.2s)
-- Build files have been written to: /tmp/cmake-globfull2.fnZ2bD/glob_full/build

$ cmake --build build
[0/2] Re-checking globbed directories...
[1/7] Building CXX object src/CMakeFiles/greet.dir/greet.cpp.o
[2/7] Linking CXX static library src/libgreet.a
[3/7] Building CXX object tests/CMakeFiles/test_greet.dir/test_greet.cpp.o
[4/7] Building CXX object app/CMakeFiles/greet_app.dir/main.cpp.o
[5/7] Linking CXX executable tests/test_greet
[6/7] Linking CXX executable app/greet_app

$ ./build/app/greet_app
你好，世界！
```

That extra line, `[0/2] Re-checking globbed directories...`, is CONFIGURE_DEPENDS's direct cost: every build, before Ninja starts working, it goes back and checks the directories GLOB covers to see whether the list changed. The list didn't change this time, so after the check it carried on with the original work.

Now let's redo the add-a-file experiment. We add a new file `extra.cpp` to `src/`, with these contents:

```cpp
#include "greet/greet.h"

std::string shout(const std::string& name) {
    return greet(name) + "!!!";
}
```

Then we change `app/main.cpp`, adding a declaration for shout and calling it from main:

```cpp
#include <iostream>

#include "greet/greet.h"

std::string shout(const std::string& name);

int main() {
    std::cout << shout("世界") << '\n';
    return 0;
}
```

What shout does is visible in the code: call greet, then tack three exclamation marks onto the result. The CMakeLists stays untouched as before, and we build directly:

```terminal
$ cmake --build build
[0/2] Re-checking globbed directories...
-- GLOB mismatch!
The following files were added:
  +/tmp/cmake-globfull2.fnZ2bD/glob_full/src/extra.cpp
[1/2] Re-running CMake...
-- Configuring done (0.0s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/cmake-globfull2.fnZ2bD/glob_full/build
[0/4] Re-checking globbed directories...
[1/8] Building CXX object src/CMakeFiles/greet.dir/extra.cpp.o
[2/8] Linking CXX static library src/libgreet.a
[3/8] Linking CXX executable tests/test_greet
[4/8] Building CXX object app/CMakeFiles/greet_app.dir/main.cpp.o
[5/8] Linking CXX executable app/greet_app
```

Let's read down the output. It starts with Re-checking as usual, the check finds the list changed, and CMake reports a GLOB mismatch, listing the added file. Then it reruns CMake on its own (`[1/2] Re-running CMake...`), regenerating the build files. After that `extra.cpp.o` appears among the compile steps, `libgreet.a` relinks, and both executables relink, the numbering ending at `[5/8]`. We actually counted five commands, which doesn't match the 8 in the denominator: after Ninja reruns CMake, the total label and the number of steps actually executed disagree. Nowhere in the whole process did we touch configure; CONFIGURE_DEPENDS has the build system check for itself every time, and rerun on its own when it finds a change. The result:

```terminal
$ ./build/app/greet_app
你好，世界！!!!
```

The three extra exclamation marks after the greeting are what shout tacked on. From adding the file and changing the call through to the new behavior running, we never changed the CMakeLists and never configured by hand.

And the cost? We change nothing and build once more:

```terminal
$ cmake --build build
[0/2] Re-checking globbed directories...
ninja: no work to do.
```

No work to do, yet Re-checking ran all the same. That's the third of the manual's three layers: even if CONFIGURE_DEPENDS works reliably, every rebuild pays the cost of the check at the start. You can't feel it on a small project with a handful of steps, but a real project has hundreds of build steps and builds dozens of times a day, and each one adds another pass over the directories; factor in the second layer, its reliability on generators not being guaranteed, and the choice becomes clear.

That's why we list source files explicitly in this article's skeleton. The `add_library(greet greet.cpp)` spelling means adding a file requires going back to the CMakeLists and adding a line, which looks like one extra step compared with GLOB. That extra line is the signal to the build system: `CMakeLists.txt` changed, so configure reruns — 01 covered that — the new file joins the list, not one time more than needed. GLOB saves the line and saves the signal with it, leaving it to CONFIGURE_DEPENDS to make up for by rechecking on every build, and that patchwork still has cost and reliability unaccounted for. List files explicitly and the build system knows from the mechanism when it should regenerate, without looking for itself every time.

## Looking back at this skeleton

With the skeleton laid out, the build running, and the source-listing question dealt with, let's map the first four articles' concepts onto this skeleton and see where each one sits.

The two-stage pipeline from article 1 has a seat here too: configure runs once, generating the build files for the whole project, and after that everything we type goes to build. The directories split into four CMakeLists, and the pipeline is still the same one.

Targets get defined inside subdirectories. greet lives in `src/CMakeLists.txt`, `greet_app` in `app/CMakeLists.txt`, `test_greet` in `tests/CMakeLists.txt`. 02 said targets should stay private and directory-level commands are an anti-pattern; in a flat-directory project the boundary lands only on the choice of command — use `target_*`, not `include_directories()`. Once the structure is multi-directory, the boundary also lands in the files: to see greet's entire configuration, you open `src/CMakeLists.txt` and there are three lines, nobody else's business in them.

Usage requirements get passed along by PUBLIC. `include/` hangs on greet's PUBLIC, app and tests link it, and the header path arrives automatically. `include/` exists on its own to give the public headers a fixed address. Installation and distribution (install rules, BUILD_INTERFACE, INSTALL_INTERFACE) belong to the advanced chapter "Installing and distributing libraries"; this article's `target_include_directories` only uses PUBLIC with a relative path, which is enough at build time.

The preset file goes at the root. Article 4's [CMakePresets.json][presets] also lives at the project root, level with the root `CMakeLists.txt`. If this skeleton used a preset, we'd type `cmake --preset` at configure time instead of `cmake -B build -G Ninja`, and the command would still start from the project root. A preset describes how the whole project configures — a global-level concern — so it sits at the root, and that lines up exactly with the root CMakeLists's level.

The library greet in the skeleton is one we wrote ourselves, headers and implementation both in hand. A real project also takes in other people's libraries; how dependencies that come from a package manager — fmt, spdlog — get into the project, where they install, and how versions get pinned is chapter 2's business, dependencies and package management. This is the first time the chapter 2 number has appeared in this article's body, so let's spell it out: this volume's chapters are numbered from 0, chapter 0 is the two-article introduction, chapter 1 covers builds and CMake and is exactly the group you're reading now (the site calls this group CMake fundamentals — the same chapter), and the chapters march on from there. You'll carry this skeleton into chapter 2; taking in someone else's library is the same move as taking in greet — the `target_link_libraries(app PRIVATE fmt::fmt)` written back in 03 just swaps one target in the link relationship. How `find_package`, covered in [Dependencies and the C++ standard][find-package], finds other people's libraries and how the PUBLIC chain keeps passing along is what that chapter will expand.

## The accompanying example

This article's skeleton project sits in the repository's examples directory, code/examples/vol7/cmake-fundamentals/05-project-structure/, and we pasted all eight files verbatim in the body: the root `CMakeLists.txt`, `include/greet/greet.h`, `src/`'s `CMakeLists.txt` and `greet.cpp`, `app/`'s `CMakeLists.txt` and `main.cpp`, and `tests/`'s `CMakeLists.txt` and `test_greet.cpp`.

Go into that directory and type the commands from the body as written and you can reproduce all the output: `cmake -B build -G Ninja`, `cmake --build build`, `./build/app/greet_app`, `ctest --test-dir build`. Change nothing, type `cmake --build build` once more, and you'll see `ninja: no work to do.`

To go further, both directions are worth a try. Change that PUBLIC line in `src/CMakeLists.txt` to PRIVATE, reconfigure and rebuild, and app immediately can't find `greet/greet.h`, reporting the `fatal error` from the introduction. Or switch `add_library`'s source files to `file(GLOB)` harvesting, add a new `.cpp` and build directly, and watch with your own eyes as the new file fails to enter the build steps — that comparison from the GLOB experiment lands in your own hands.

## References

- [CMake manual, the file() command][cmake-file]. The passage about GLOB harvesting source files not being recommended is quoted verbatim from this page, and CONFIGURE_DEPENDS's syntax line is there too.
- [CMake manual, add_test][cmake-add-test]. The syntax line and the description sentence for add_test are quoted from this page.

[intro-files]: ../chapter00-engineering-intro/01-from-one-file-to-a-project.md
[what-is-cmake]: 01-what-is-cmake.md
[target-model]: 02-target-and-usage-requirements.md
[find-package]: 03-find-package-and-cxx-standard.md
[presets]: 04-cmake-presets.md
[cmake-file]: https://cmake.org/cmake/help/latest/command/file.html
[cmake-add-test]: https://cmake.org/cmake/help/latest/command/add_test.html
