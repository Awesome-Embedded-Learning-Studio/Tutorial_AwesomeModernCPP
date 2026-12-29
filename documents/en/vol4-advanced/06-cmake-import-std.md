---
chapter: 11
contributors:
- github: Charliechen114514
  roles:
  - idea
cpp_standard:
- 20
- 23
description: As of CMake 4.5, import std is official. A plain C++20 project needs zero
  extra configuration, but generator and toolchain boundaries apply, with real test
  runs included
difficulty: intermediate
order: 6
platform: host
prerequisites:
- 'MSVC C++ Modules, Explained: Principles, Motivation, and Engineering Practice'
reading_time_minutes: 8
tags:
- cpp-modern
- host
- intermediate
- CMake
- 工具链
title: 'CMake 4.5 and the Standard Library Modules: import std Goes Official'
translation:
  source: documents/vol4-advanced/06-cmake-import-std.md
  source_hash: 38859cb3b25939b8f15a3841430adf4d34e45a3105baa3b4c1fe19ee8000cabe
  translated_at: '2026-12-29T06:36:31+00:00'
  engine: anthropic
  token_count: 2413
---

# CMake 4.5 and the Standard Library Modules: import std Goes Official

In [the previous post on MSVC C++ Modules](./msvc-cpp-modules) we talked about `import std;` itself: the standard library's interface gets compiled into a BMI, and macro pollution and repeated parsing disappear along with it. That post deliberately skipped build systems, though, because in a fresh Visual Studio project MSVC takes care of everything for you, and you never really notice when the interface files get built.

CMake projects haven't enjoyed that treatment. `import std;` spent more than two years wearing an "experimental" badge in CMake: to use it, you had to set `CMAKE_EXPERIMENTAL_CXX_IMPORT_STD` to a UUID string, and that string changes with every major CMake upgrade, so your build goes red the moment you bump the version. When I first ran into that setup, I quietly retreated to the world of `#include`, and I doubt I was the only one.

On November 13, 2026, [CMake 4.5 shipped](https://www.kitware.com/cmake-4-5-0-available-for-download/), and the badge came off. This post covers two things: how much configuration `import std;` actually needs now, and the boundary conditions from the official manual that didn't make it into the release summary. Every example here was run on a real machine; the environment is described below.

## All It Takes Is a Plain Project

In CMake 4.5, if you have a plain C++20 project, you don't need to write a single extra line for modules.

Our demo project is just two files. The entire `main.cpp`:

```cpp
import std;

int main() {
    std::vector<int> v{1, 2, 3};
    std::println("sum = {}", std::ranges::fold_left(v, 0, std::plus<>{}));
}
```

The `CMakeLists.txt` should look familiar too:

```cmake
cmake_minimum_required(VERSION 3.30)
project(import_std_demo CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(demo main.cpp)
```

My machine runs Arch Linux with CMake 4.5.1, Ninja 1.13.2, and GCC 16.2.1. Configure, build, run:

```text
$ cmake -B build -G Ninja
$ cmake --build build
$ ./build/demo
sum = 6
```

That's it. Search the configuration all you want; you won't find a UUID or `CMAKE_CXX_MODULE_STD`, and `CXX_SCAN_FOR_MODULES` never shows up either. If you switch the standard to 20 and swap `println` for `cout`, it still compiles. I ran both: `import std;` doesn't require C++23, it works from C++20 onward, and the CMake 4.5 manual states this plainly, every language standard that supports module scanning (that is, C++20 and newer) qualifies.

You may have noticed that we didn't write any module-related configuration, so who turned scanning on? CMake itself did. Under 4.x, as long as the compiler and generator support it, sources using C++20 and newer get scanned by default, which is the behavior policy `CMP0155` establishes. Not a single module-related word in the configuration doesn't mean the build system did nothing; it just means none of that work is ours to do anymore.

## Support Conditions, One by One

Runs here and runs everywhere are two different things. The [cmake-cxxmodules(7) manual](https://cmake.org/cmake/help/latest/manual/cmake-cxxmodules.7.html) lays out the boundaries of `import std;` clearly, so let's walk through them:

- CMake 4.5 or newer. This is the version line where the feature went official. 4.4 and earlier all require the experimental gate; what that old configuration looked like is covered in the last section.
- The generator must be Ninja or Ninja Multi-Config, and ninja itself must be 1.11 or newer. This is the easiest one to trip over right now; it deserves its own section, coming up next.
- The compiler and standard library must be supported as a pair, a new compiler alone isn't enough:

| Toolchain combination | Version floor |
| --------------------- | ------------- |
| Clang + libc++ or libstdc++ | 18.1.2 and up |
| MSVC toolset (ships with VS 17.6 and up) | 14.36 and up |
| GCC (Linux and Windows) | 15 and up |
| GCC (macOS) | 16 and up |

GCC 15 is a 2025 release. If you're still on GCC 14, installing CMake 4.5 won't get you `import std;`. When the errors show up, don't rush to blame CMake; running `gcc --version` against this table gets you further.

The manual also records a distribution problem, so you don't end up blaming CMake for that one either. Ubuntu releases before 26.04 ship a broken `libstdc++.modules.json`; the full story is in [Ubuntu issue 2141579](https://bugs.launchpad.net/ubuntu/+source/gcc-15/+bug/2141579). That JSON is the manifest GCC hands to the build system, stating where the standard library module sources live. Once it's broken, no amount of toolchain freshness helps. The good news is that CMake 4.5 adds the `CMAKE_CXX_STDLIB_MODULES_JSON` variable, so we can manually point the build at a correct manifest file and work around it. Consider that the official escape hatch.

## The Counterintuitive One: Visual Studio Generators Don't Work

MSVC was among the first compilers to fully support standard library modules, and yet CMake's `import std;` doesn't support the Visual Studio generators at all, it only accepts the Ninja family. The first time I saw that restriction, I sat there stunned for a few seconds.

The reason lies in BMI compatibility. As we covered in the previous post, a BMI is an interface description serialized by the compiler frontend, and it is extremely sensitive to compile options and standard versions, the same module often needs separate BMIs compiled for different consumers. CMake prepared a synthetic-target mechanism for exactly this with imported (IMPORTED) targets, but the Visual Studio generators don't support building BMIs for IMPORTED targets, and `import std;` depends on precisely that machinery. So the manual is blunt: only the Ninja generators currently support `import std;`.

For those of us on MSVC, this isn't bad news, it just calls for a different posture. The Ninja generator and the MSVC toolchain don't conflict; `cl.exe` still gets invoked by CMake as usual. Visual Studio's "Open Folder" workflow already supports CMake projects with the Ninja generator (see [the Microsoft docs](https://learn.microsoft.com/en-us/cpp/build/cmake-projects-in-visual-studio?view=msvc-170)), so our editing and debugging experience in the IDE stays intact. There's exactly one thing to avoid: don't take the `.sln`-style Visual Studio generators and pair them with `import std;`.

## What CMake Does Behind the Scenes

Not a single module-related word in the configuration, so what is CMake actually doing behind our backs? This is worth expanding on, because it answers a question left hanging in the previous post.

In the header era, compilation order didn't matter; each `.cpp` copies in everything it includes and off it goes. The modules era breaks that: `import` dependencies hide inside the sources, and B has to wait for A's BMI before it can compile. Here's CMake's approach: insert a scanning step at build time, where the compiler scans every source file, writes "who imports whom, who exports what" into a P1689R5-format dependency manifest, then aggregates and sorts the scan results and patches them into the build graph dynamically.

Build-time dependency patching is exactly what the dynamic dependency (dyndep) mechanism added in Ninja 1.11 supports. Unix Makefiles has no such machinery; in my test, the Makefile generator with `import std;` failed straight at compile time. That's the other half of the generator requirement.

So where does the standard library's BMI come from? In the MSVC-direct scenario in the previous post, we said what gets loaded is the `.ifc` file precompiled by the STL. On the CMake side, the build system rolls up its sleeves: GCC and Clang ship a module manifest with the compiler (the `libstdc++.modules.json` file mentioned earlier), telling CMake where the standard library module sources are, and CMake compiles the `std` module's BMI on the spot at build time and feeds it to your translation unit. The MSVC toolset goes through a similar flow under CMake. So in the build log you'll see the `std` module being compiled before your own sources, don't read it as a misconfiguration; it's the normal behavior.

## What Happens When Scanning Is Off, and When to Turn It Off

The curious might ask: scanning is on by default, so what happens if we turn it off? I tried it on the same project, `cmake -B build -G Ninja -DCMAKE_CXX_SCAN_FOR_MODULES=OFF`, and the error arrived without ceremony:

```text
main.cpp:1:1: error: 'import' does not name a type
main.cpp:2:19: error: 'println' is not a member of 'std'
```

The compiler has no idea what `import` is, which tells us module semantics depend entirely on the compile options fed in by the scanning step. That error also reminds us of something else: if your project doesn't use modules at all, CMake 4.x scanning by default means paying a scanning cost for nothing. The manual's advice is to write `set(CMAKE_CXX_SCAN_FOR_MODULES 0)` in the top-level `CMakeLists.txt`, and keep it out of the cache so it doesn't leak to others through `FetchContent`. That's exactly how this repo's vendored tomlplusplus handles it; third-party libraries that skip modules can do the same.

## What the Old Pre-4.5 Configuration Looked Like

Friends maintaining older projects need one more point of reference. Between CMake 3.30 and 4.4, getting `import std;` to work meant writing two things into the configuration. One was `CMAKE_EXPERIMENTAL_CXX_IMPORT_STD`, the experimental gate, whose value is a UUID string that changes across CMake versions. The other was `CMAKE_CXX_MODULE_STD`, which had to be set to ON before targets using C++23 would get the standard library module dependency attached.

In CMake 4.5, that whole apparatus exits the stage: `import std;` is handled automatically on all sources with scanning enabled, and `CMAKE_CXX_MODULE_STD` no longer has any effect. If you run into them in an older project, just know they're historical artifacts; deleting them after upgrading to 4.5 won't affect the build.

That covers configuration, boundaries, mechanics, and history. If you want to try it on your own machine, start with the two-file project above, and once it runs, go back and look at the lines in the build log where the `std` module gets compiled, they tie everything in this post together.
