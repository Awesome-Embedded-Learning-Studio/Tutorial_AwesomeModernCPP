---
title: "The package management landscape"
description: "The routes for bringing someone else's library into your project: installed system-wide, source in tree, fetched at build time, a standalone package manager — each one's role, who sets the version, what it looks like in the flesh, and the questions to ask when choosing"
chapter: 7
order: 1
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
  - "vol7 engineering-intro 01: From one file to a project"
  - "vol7 ch00 03: Dependencies and the C++ standard — modern ways to write find_package and cxx_std_NN"
  - "vol7 ch00 05: Modern CMake project structure: where directories go and how CMakeLists split"
related:
  - "A C++ Project from Code to Delivery"
  - "CMakePresets.json — from the old cmake -D way to reproducible --preset builds"
translation:
  source: documents/vol7-engineering/chapter02-dependencies/01-package-landscape.md
  source_hash: d549aebec1452948b704dc1e74a7334043afa9465ea7110a66826b6c9af25cce
  translated_at: '2026-12-03T16:14:42+00:00'
  engine: deepseek-flash
  token_count: 6878
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# The package management landscape

With chapter 1 behind you, you have a multi-directory skeleton project in hand: greet is the library, greet_app links it, the tests hang off ctest, and four CMakeLists.txt files each mind their own directory. Every line of code in that skeleton came from us. Real projects aren't like that: logging, reading and writing config, formatting strings, the libraries you reach for are usually written by someone else. How someone else's library gets into your project is chapter 2's business. Let's settle the chapter numbers here: this volume's chapters are numbered from 0, chapter 0 is the two introductory articles, chapter 1 covers builds and CMake (the group the site's table of contents calls CMake fundamentals), chapter 2 is the chapter this article lives in, the group the site calls dependencies and package management, and the chapters march on from there.

This article is a map. It answers one question: to bring someone else's library into your project, what routes are there, what does each look like, and what do you ask when choosing. For each route we give its role and a small look at the real thing; the full usage of any one of them is not taught here. The example is still fmt, our running example through the introduction and chapter 1, and we'll keep using it.

## Where the trouble comes from

The groundwork was laid back in [From one file to a project][intro-one]. A library is two separate halves: the headers go to the compiler, the binary goes to the linker. In that article we built, with our own hands, one incident of the halves not matching: greet-new's header gained an overload that takes two arguments, the library was still built from the old source, the compile step said not a word, and the undefined reference only showed up at link time. If a library's two halves are out of sync, the error waits until the last link in the chain to appear.

On the fmt side, back in the introduction we used the copy installed on the system, and we never asked who installed it. The header's FMT_VERSION is 120200, the library file is called libfmt.so.12.2.0, and the two halves line up because whoever installed the package installed both at once. Change machines and the library might not be installed at all, or a different version might be. [A C++ Project from Code to Delivery][intro-two] files all this under the dependency link and says they're themselves a thing you have to manage.

Bring it down to actually hooking up a library ourselves and the things to manage come to three questions: where the library comes from, what version it is, and who guarantees the two halves match. Chapter 2 walks along these three questions. This article spreads the first one's answer out as a map, takes a look at how to read version numbers for the second, and shows how the third has an answer on each route. With the three questions in hand, you'll know what to ask when choosing a route.

The three questions didn't come out of nowhere; each one drags along an incident we've seen. Where the library comes from drags along fmt, which may be gone when you change machines. What version it is drags along that 120200, a number we don't get a say in. The two halves matching drags along greet-new, which compiled fine and failed to link. Let's carry the questions with us and go look at the routes.

## There are four routes

Bringing in someone else's library, there are four routes in common use. Let's put up a table, each row a route, its role, who sets the version, and a typical look, then walk through them one at a time.

| Route | Role | Who sets the version | Typical look |
| --- | --- | --- | --- |
| Installed system-wide | Put there by the distro's package manager; CMake finds it with `find_package` | The distro | fmt 12.2.0 installed by apt; `find_package(fmt)` hands you `fmt::fmt` |
| Source in tree | The library's source copied into your own repo, compiled with the project | You — whatever is in the repo is what you get | `greet.cpp` and `main.cpp` handed to `g++` together |
| Fetched at build time | The library's source pulled from the network into the build tree at configure time | You — written in CMakeLists.txt | `FetchContent_Declare` names the repo and tag, or one line of `CPMAddPackage` |
| Standalone package manager | A dedicated tool installs the library into a directory it manages itself | You — written in the manifest | a vcpkg or Conan manifest plus a toolchain file |

Let's say a word about how to read the table: route is the name, role says what it's for, who sets the version says who holds the decision, and the typical look is a real object you can match up. Later on we'll shorten installed system-wide to the system route and fetched at build time to the fetch route; source in tree and standalone package manager get called by their table names. On the fetched-at-build-time row, we'll come back and check it when we reach "what fetching at build time looks like".

The first one, installed system-wide. It comes from the distro's package manager: apt on Debian-family systems, pacman on Arch, often brew on macOS. The fmt from the introduction got here this way, headers into /usr/include/fmt, the library into /usr/lib. Chapter 1 covered how CMake finds it; in [Dependencies and the C++ standard][find-package], what `find_package(fmt)` does is exactly this: a config file left behind at install time gets found, and an imported target called `fmt::fmt` appears in the project out of thin air. The version is not ours to manage: whatever the distro gives, that's what we use — 12.2.0 back in the introduction.

The system route has one more thing to spell out. Some distros split the runtime library and the development headers into two packages, the development half carrying a -dev or -devel suffix; if you've only installed the runtime, the headers aren't on the machine and `find_package` can't find them either. The day a package goes missing, the first thing to check is whether it's installed and whether all of it is installed; [Dependencies and the C++ standard][find-package] lists the troubleshooting path.

Next, source in tree. You copy the library's source into your own repo and compile it alongside your own code. We used its smallest form long ago: `greet.cpp` and `main.cpp` handed to `g++` together, exactly how [From one file to a project][intro-one] got running, the only difference being that both files came from our own hands. The example project in chapter 1's [The target mental model][target-model] did the same thing: the fmt/ directory in that project holds a minimal stand-in implementation of a third-party library, used as a library and compiled along with the project. Keeping the two halves in sync is a freebie on this route: both halves come from the same source. The price is just as plain: the repo carries the library's entire source, upgrading means fetching the new version yourself, swapping out the old one, and verifying it yourself afterwards.

Another one, fetched at build time. CMake ships a module called FetchContent; here's the line from the manual that gives its role:

> This module provides commands to populate content at configure time or as part of the calling script.

Put into our own words: the module provides a set of commands that populate content at configure time, or as part of the calling script. The library's address and version are written in CMakeLists.txt; at configure time CMake pulls the source from the network into the build tree and compiles it with the project.

CPM.cmake is a wrapper layer on top of FetchContent. Look at its README: it describes a cross-platform CMake script that adds dependency management capabilities to CMake, with the version likewise written in CMakeLists.txt, so that anyone who pulls this repo gets the same dependencies. The original line:

> CPM.cmake is a cross-platform CMake script that adds dependency management capabilities to CMake.

One more, the standalone package manager. vcpkg and Conan are the two we commonly see; both are package managers belonging to the C++ world itself, not the same layer as the distro's apt. The positioning line in vcpkg's README is:

> vcpkg is a free and open-source C/C++ package manager maintained by Microsoft and the C++ community

Turn that back around: vcpkg is a free and open-source C/C++ package manager maintained by Microsoft and the C++ community. Conan's README opens with something shorter: a decentralized, MIT-licensed, open-source C/C++ package manager.

This route looks like this: you write in the manifest which library and which version, the standalone package manager installs the library into a directory it manages, and at build time you hang on the toolchain file it gives you, after which `find_package` finds things as usual. The end of [Dependencies and the C++ standard][find-package] gave a configure command like this, with vcpkg's toolchain file in the arguments.

On the machine this article was written on, neither the vcpkg nor the conan command can be found. This route has no real specimen we can show here; all we can offer is the positioning line and that configure command from chapter 1.

Four rows in the table, that's the whole landscape. What we actually walked through in chapter 1 was the first row, `find_package` finding the system's fmt. The third row is the route this tutorial's example project picked, and we'll see the real thing in the next section. Source in tree gets its look and its price, the standalone package manager only gets its positioning, and neither of those two has a build to show.

## What fetching at build time looks like

Let's start with the accompanying example, the directory fetchcontent-demo/ under code/examples/vol7/dependencies/, a project of two files, a CMakeLists.txt plus a main.cpp. The full CMakeLists.txt follows:

```cmake
cmake_minimum_required(VERSION 3.20)
project(fetch_demo LANGUAGES CXX)

include(FetchContent)
FetchContent_Declare(
    fmt
    GIT_REPOSITORY https://github.com/fmtlib/fmt.git
    GIT_TAG 12.2.1
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(fmt)

add_executable(fetch_demo main.cpp)
target_link_libraries(fetch_demo PRIVATE fmt::fmt)
```

Let's go line by line. `include(FetchContent)` pulls in the module CMake ships with, the same move as `include(CTest)` in chapter 1. The block in the middle is the body of the declaration: `FetchContent_Declare` names the dependency fmt, `GIT_REPOSITORY` writes the repo address, `GIT_TAG 12.2.1` writes the version, taking the 12.2.1 tag in the fmt repo, and `GIT_SHALLOW TRUE` makes the fetch carry only the latest layer of commits, to save time. `FetchContent_MakeAvailable(fmt)` brings the declared dependency into place: whatever hasn't been fetched gets fetched on the spot, whatever has gets used directly, and what it guarantees is that the dependency is populated.

The last two lines you'll recognize at a glance. `add_executable` makes an executable, `target_link_libraries` still links `fmt::fmt`. In how it's written, [Dependencies and the C++ standard][find-package] linked the system-installed fmt with the very same line. This is where the fetch route saves you trouble: how the library came in is written plainly in CMakeLists.txt. How the library is used is the same spelling as on the system route.

Let's put main.cpp up too; it does something plain, reading the FMT_VERSION macro defined in the fmt headers and printing a line of greeting with fmt::format:

```cpp
#include <fmt/format.h>

#include <iostream>

int main() {
    const int version = FMT_VERSION;
    std::cout << fmt::format("你好，{}！FMT_VERSION 是 {}。", "世界", version) << '\n';
    return 0;
}
```

That `#include <fmt/format.h>` line in main.cpp, let's ask: where does the compile go looking for it? The answer is the include directory of `_deps/fmt-src` in the build tree. `_deps` is where the build tree keeps fetched content, and fmt-src holds fmt's source. That include directory flows onto our target through `fmt::fmt`'s usage requirements. [Dependencies and the C++ standard][find-package] ran through this once with the system-installed fmt: the imported target carries the header path along. Same mechanism on the fetch route, only the path has moved into the build tree.

Let's configure it once. The output, excerpted, follows; the first six lines are the compiler stock-taking, identical to the ones pasted in chapter 1, and left out here:

```terminal
$ cmake -B build -G Ninja
-- {fmt} version: 12.2.1
-- Build type:
-- Configuring done (33.7s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/pkg-fetch.gpx9ak/fetch_demo/build
```

The `-- {fmt} version: 12.2.1` line is printed by fmt's own CMakeLists, running inside our project's configure. What got pulled down is a complete project that can be configured. Let's look at the 33.7 seconds in the parentheses on its own. The minimal project we configured in [What is CMake][what-is-cmake] finished in 0.2 seconds. The extra time went into fetching fmt: CMake takes the address written in `FetchContent_Declare`, fetches fmt's source from GitHub, drops it into the build tree, and carries on configuring it as a subproject. The fetch happens at the configure step, and we'll verify that with a second configure in a moment.

There are two small lines in the output we should also read. The `-- Build type:` line is empty, because the example's CMakeLists.txt sets no build type; Debug or Release, the article in chapter 1 on CMakePresets gives it a home, and leaving it empty doesn't affect the two things we want to see, the version line and the elapsed time. The last line's /tmp/pkg-fetch.gpx9ak/fetch_demo/build is where the build tree is. /tmp/pkg-fetch.gpx9ak was the working directory when we measured it, and CMake created build/ under it; run in another directory and the last line will be another path.

Let's build; seven steps:

```terminal
$ cmake --build build
[1/7] Building CXX object _deps/fmt-build/CMakeFiles/fmt-c.dir/src/fmt-c.cc.o
[2/7] Building CXX object CMakeFiles/fetch_demo.dir/main.cpp.o
[3/7] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/os.cc.o
[4/7] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/format.cc.o
[5/7] Linking CXX static library _deps/fmt-build/libfmt.a
[6/7] Linking CXX static library _deps/fmt-build/libfmt-c.a
[7/7] Linking CXX executable fetch_demo
```

Out of the seven steps our own code takes only two, compiling main.cpp and linking fetch_demo, that's [2/7] and [7/7]. The other five are all fmt's: three .cc files compiled one step each, two static libraries libfmt.a and libfmt-c.a packaged one step each. The paths make it plain too: fmt's steps all sit under `_deps/fmt-build`. The fetch route hands you source, and source has to be compiled along with your project; the resulting libraries and your executable all land in the same build tree.

The order of the steps is worth a look too. [2/7] compiles our main.cpp, slotted among fmt's three .cc files; the only thing waiting for everything else is the final link. Ninja schedules steps by dependency: whatever doesn't depend on something else runs in parallel. In chapter 1's [The target mental model][target-model] we watched it order steps. Until fmt's libraries are linked, our fetch_demo can't link, which is why [7/7] comes last.

Let's run it:

```terminal
$ ./build/fetch_demo
你好，世界！FMT_VERSION 是 120201。
```

120201 split as 12, 02, 01 reads as 12.2.1. The system-installed fmt from the introduction had FMT_VERSION 120200, which splits as 12.2.0. The two numbers differ in the last segment, and we call that segment the patch number.

Let's see where the fetched stuff went. Under the build tree's `_deps` directory, three directories:

```terminal
$ ls build/_deps
fmt-build
fmt-src
fmt-subbuild
```

Let's look inside fmt-src:

```terminal
$ ls build/_deps/fmt-src | head -8
ChangeLog.md
CMakeLists.txt
CONTRIBUTING.md
doc
include
LICENSE
README.md
src
```

CMakeLists.txt, include, src, doc, this is what the fmt repo looks like in full. The introduction [From one file to a project][intro-one] counted it at the end: 148 files on the default branch. fmt-build is fmt's build tree; go back to the build output and those paths prefixed `_deps/fmt-build` point at it. fmt-subbuild is a sub-build that exists purely to drive the fetching; once it's done it rests. All three directories are under build/, and the out-of-source build discussed in [Modern CMake project structure][project-structure] is unbroken: fmt's fetched source and products stay inside the build tree.

Let's not touch anything and configure once more:

```terminal
$ cmake -B build -G Ninja
-- {fmt} version: 12.2.1
-- Build type:
-- Configuring done (0.1s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/pkg-fetch.gpx9ak/fetch_demo/build
```

The 33.7 seconds become 0.1 seconds, and we don't see any fetching happen again. Everything in `_deps` is still there, and CMake recognizes it. The manual has a line for FetchContent_MakeAvailable:

> FetchContent_MakeAvailable() command ensures the named dependencies have been populated, either by an earlier call, or by populating them itself.

The gist: this command ensures the named dependencies have been populated, either by an earlier call or by populating them itself. What's in front of us is a footnote to exactly that: the second configure takes the first half of the sentence, the dependency was populated earlier. From here on, as long as you don't delete the build directory or change the declaration in `FetchContent_Declare`, configure won't touch the network.

Same job written with CPM.cmake; the accompanying examples have another directory, code/examples/vol7/dependencies/cpm-demo/, whose full CMakeLists.txt follows:

```cmake
cmake_minimum_required(VERSION 3.20)
project(cpm_demo LANGUAGES CXX)

include(cmake/CPM.cmake)
CPMAddPackage("gh:fmtlib/fmt#12.2.1")

add_executable(cpm_demo main.cpp)
target_link_libraries(cpm_demo PRIVATE fmt::fmt)
```

`include(cmake/CPM.cmake)` pulls in a single-file script, 46027 bytes; the example repo carries it, and it comes from CPM.cmake's release assets, the file offered for download on its releases page, version v0.43.2 in this article. Declaring a dependency — the whole declaration plus MakeAvailable on the FetchContent side — is done in one line here: `CPMAddPackage("gh:fmtlib/fmt#12.2.1")`, the repo written in the gh: short form, fmtlib after gh: saying whose account the repo sits under, fmt after the slash being the repo name, and the tag following the hash. main.cpp is character-for-character identical to the file of the same name in fetchcontent-demo, so we won't paste it again.

Let's think about what's extra in cpm-demo. Compared with fetchcontent-demo, the repo has a cmake/ directory and the CPM.cmake inside it. A foreign file entering the repo means it now goes through the repo's version control, the same kind of thing as source in tree, only much smaller.

Let's configure it once; output excerpted (the six stock-taking lines left out again):

```terminal
$ cmake -B build -G Ninja
-- CPM: Adding package fmt@12.2.1 (12.2.1)
-- {fmt} version: 12.2.1
-- Build type:
-- Configuring done (25.4s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/pkg-cpm3.3HjSB7/cpm_demo/build
```

`-- CPM: Adding package fmt@12.2.1 (12.2.1)` is a line CPM prints itself, reporting which version of which package it's adding. Look at the time: 25.4 seconds the first time, the same order as FetchContent's 33.7 seconds, both spent pulling fmt from GitHub. The build is five steps:

```terminal
$ cmake --build build
[1/5] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/os.cc.o
[2/5] Building CXX object CMakeFiles/cpm_demo.dir/main.cpp.o
[3/5] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/format.cc.o
[4/5] Linking CXX static library _deps/fmt-build/libfmt.a
[5/5] Linking CXX executable cpm_demo
```

Five steps against seven, and the two missing ones are both compiling fmt. The same fmt 12.2.1, yet the build steps differ on the two sides; where the difference comes from we won't chase, since the executables linked on both sides report the same FMT_VERSION. The run output is identical to the FetchContent one, character for character:

```terminal
$ ./build/cpm_demo
你好，世界！FMT_VERSION 是 120201。
```

Still 120201, still 12.2.1. Let's look at the _deps layout too:

```terminal
$ ls build/_deps
fmt-build
fmt-src
fmt-subbuild
```

Three directories, same names, same division of labor. That's no coincidence. CPM uses FetchContent underneath: `CPMAddPackage` expands a short form like `gh:fmtlib/fmt#12.2.1` into the full declaration plus MakeAvailable, then takes over the cache check and the version formatting for us. We don't touch anything and configure once more; the excerpted output is:

```terminal
$ cmake -B build -G Ninja
-- CPM: Adding package fmt@12.2.1 (12.2.1)
-- Configuring done (0.1s)
-- Build files have been written to: /tmp/pkg-cpm3.3HjSB7/cpm_demo/build
```

The CPM line prints as usual, the time drops back to 0.1 seconds, fmt isn't fetched again. Let's pull the fetched-at-build-time row of the table back out: underneath it's the same route, and FetchContent and CPM are its two spellings. One uses the module CMake ships with and writes the declaration in a block. The other uses a foreign script and writes the declaration in one line, at the price of carrying a 46KB script file in the repo. How to pick between the two and how to set the parameters is the next article, "FetchContent and CPM.cmake".

## Reading the version

None of the four routes can dodge the same word: version. On the system route we use 12.2.0, on the fetch route CMakeLists.txt says 12.2.1. How to read those three numbers: the common notation is called semantic versioning, the spec lives at semver.org, current version 2.0.0. It fixes a version number as three segments, major, minor, patch. When each one goes up, the spec's rules 6, 7, and 8 say, in their original lines:

> Patch version Z (x.y.Z | x > 0) MUST be incremented if only backward compatible bug fixes are introduced.
>
> Minor version Y (x.Y.z | x > 0) MUST be incremented if new, backward compatible functionality is introduced to the public API.
>
> Major version X (X.y.z | X > 0) MUST be incremented if any backward incompatible changes are introduced to the public API.

Put into our words: if only backward-compatible bugs were fixed, the patch number goes up by one. If new backward-compatible functionality was added, the minor number goes up by one. If incompatible changes appeared in the public interface, the major number goes up by one.

The spec's MUST is a mandatory tone; all three sentences are requirements you have to follow. Let's use it to read fmt's change from 12.2.0 to 12.2.1: only the last segment moved, which reads as a version that fixed bugs only.

Let's compare how the two routes read versions. On the system route, the version follows the distro. The system's fmt is 12.2.0, so we use 12.2.0; the chain we saw in the introduction is libfmt.so pointing at libfmt.so.12, then libfmt.so.12.2.0. If fmt upstream puts out 12.2.1, whether to follow and when is the distro's call; we neither decide nor necessarily know. On the fetch route the version is in our hands: the `GIT_TAG 12.2.1` line pins it down, and everyone who pulls the CMakeLists.txt from the repo gets 12.2.1, colleagues, CI, the person digging out the old repo three years later, all get the same copy. Upgrading is ours to do too: change that line, run a clean build once more.

Let's line up where the two numbers come from while we're at it. 120200 came from the headers in /usr/include/fmt; we looked at them in the introduction. 120201 comes from the headers pulled into `_deps/fmt-src`, and that's what this article's run output reports. Both versions passed through our build on the same machine; which one enters the compile is CMakeLists.txt's call.

The third question, the two halves matching. We've seen what it looks like broken in the introduction, and what it looks like good in chapter 1. On the system route, whoever installs the package installs headers and library together; the `fmt::fmt` that `find_package` finds is an imported target that brings the whole set of usage requirements over. In [Dependencies and the C++ standard][find-package] we picked it apart and read its four properties one at a time. On the fetch route, both halves come from the same source and the same build tree: headers in `_deps/fmt-src`'s include, the compiled libraries in `_deps/fmt-build`, and the match is produced by the same fetch, not by anyone remembering it.

Versions have a deeper layer still, how several dependencies' versions constrain each other and how to pin them, and we won't touch it in this article.

## What to ask before choosing

All the routes are laid out; next comes choosing. Let's list the questions worth going through here. They have no standard answers; you have to answer from your own project's situation:

- Can the configure step reach the network? The fetch route's first configure pulls the library from the network; if the build server is isolated, it stalls at the very first step.
- Do you want the version pinned? Pinning buys everyone getting the same dependency, at the price of upgrading by hand.
- Do you want source or precompiled binaries? The fetch route and source in tree hand you source, and compiling it takes time; our first configure measured around half a minute. A standalone package manager can give you precompiled binaries, saving compile time, at the price of the platform and build config having to line up.
- Who manages upgrades? On the system route the distro does; the other three routes are yours.
- Who decides on the team and in CI? The day a newcomer clones the repo, with nothing else installed, can they configure and build right away?

Let's run the questions against the routes roughly. The network one: only the fetch route needs it, the first configure pulling from the network; the other three don't touch the network during a build. The pin-the-version one: the fetch route and the standalone package manager write it in a file, source in tree writes it in the repo, the system route follows the distro. The source-or-binary one: the fetch route and source in tree give source, and the standalone package manager's precompiled packages can be had too. Who manages upgrades, listed above. Who decides: source in tree, fetched at build time, and the standalone package manager, all three are decided by a file; the system route by the distro. These answers are only a starting point; in your own project you still have to weigh each one.

The last question on the list, CI, is the strictest setting. Whether a newcomer can build after cloning; CI asks the same thing on every run: in a clean environment, with one command, does the project come up. How to set up continuous integration is chapter 6's material; here we only put it on the question list.

This tutorial's example project chose fetching at build time. The reason is written plainly: the example wants clone-and-build. The system route requires the reader's own machine to already have fmt, and the introduction's setup was the state of the author's machine; other machines may not have it. The standalone package manager requires the reader to install vcpkg or Conan ahead of time, one more precondition on the machine. The fetch route asks only for CMake, git, and a network, and the first configure brings the dependencies into place by itself. This is our own choice. Change the constraints and the answer changes with them: in an offline environment the fetch route won't go, and a standalone package manager with binaries installed ahead of time fits better. When repo size is sensitive and dependencies are many, putting all the source in tree makes life hard for reviewers, and the standalone package manager is another way out.

Where each route goes deeper is in one place: FetchContent and CPM's parameters, caching, and the trade-offs in the details are the next article, "FetchContent and CPM.cmake". How to install vcpkg and Conan and how to write the manifests is covered in later articles in this chapter. How to settle on one among the routes is another article, "Choosing a route".

## The accompanying example

This article's accompanying examples are under code/examples/vol7/dependencies/, two directories. fetchcontent-demo/ holds two files, CMakeLists.txt and main.cpp, declaring the dependency with CMake's built-in FetchContent. cpm-demo/ has an extra cmake/ directory holding the CPM.cmake script, 46027 bytes, carried in the repo; you don't need to download it. Both directories build the same way: get in, `cmake -B build -G Ninja`, then `cmake --build build`; the executable is under build/.

::: tip The first build needs a network connection
Both examples' dependencies are pulled from GitHub at configure time. The first configure needs the network; in our measurements it took 33.7 seconds and 25.4 seconds respectively. Once the fetch finishes, a cache is left in _deps, and later configures don't touch the network again.
:::

Your output will differ from what's pasted here in two places. The build tree's path carries the working directory from the measurement, /tmp/pkg-fetch.gpx9ak and /tmp/pkg-cpm3.3HjSB7 those two times, and running in your own directory puts another path on the last line. The configure and build times follow the machine and the network. Every other line, including the greeting and the FMT_VERSION number, should be identical character for character.

If you want to do more, change `GIT_TAG 12.2.1` to 12.2.0, delete the build directory, and configure again; the output will tell you what FMT_VERSION reports. That's the smallest upgrade move on the fetch route: change one line of declaration, run a clean configure again.

## References

- [CMake manual, the FetchContent module][cmake-fetchcontent]. The two original lines quoted in this article, "populate content at configure time" and the MakeAvailable one, come from this page.
- [CPM.cmake's README][cpm-readme]. The positioning line "a cross-platform script that adds dependency management capabilities to CMake" comes from here.
- [CPM.cmake's releases page][cpm-releases]; the v0.43.2 release assets are on this page.
- [vcpkg's README][vcpkg-readme]. The positioning line comes from here.
- [Conan's README][conan-readme]. The positioning comes from here.
- [semver.org, Semantic Versioning 2.0.0][semver]. The three original lines on what each segment means are quoted from rules 6, 7, and 8.

[intro-one]: ../chapter00-engineering-intro/01-from-one-file-to-a-project.md
[intro-two]: ../chapter00-engineering-intro/02-from-code-to-delivery.md
[find-package]: ../chapter01-cmake-fundamentals/03-find-package-and-cxx-standard.md
[target-model]: ../chapter01-cmake-fundamentals/02-target-and-usage-requirements.md
[project-structure]: ../chapter01-cmake-fundamentals/05-modern-project-structure.md
[what-is-cmake]: ../chapter01-cmake-fundamentals/01-what-is-cmake.md
[cmake-fetchcontent]: https://cmake.org/cmake/help/latest/module/FetchContent.html
[cpm-readme]: https://github.com/cpm-cmake/CPM.cmake
[cpm-releases]: https://github.com/cpm-cmake/CPM.cmake/releases
[vcpkg-readme]: https://github.com/microsoft/vcpkg
[conan-readme]: https://github.com/conan-io/conan
[semver]: https://semver.org/
