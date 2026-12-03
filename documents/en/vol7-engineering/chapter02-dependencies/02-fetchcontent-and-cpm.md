---
title: "FetchContent and CPM.cmake"
description: "Walk the fetch route all the way through: how GIT_TAG pins the version inside the declaration, what the stamp directory under _deps has to do with a second configure not re-fetching, what the shared CPM_SOURCE_CACHE saves you, and how to pick between the two spellings"
chapter: 7
order: 2
tags:
  - host
  - cpp-modern
  - intermediate
  - CMake
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 18
prerequisites:
  - "vol7 ch02 01: The package management landscape"
related:
  - "What is CMake — the two-stage pipeline of a build system generator"
  - "A C++ Project from Code to Delivery"
translation:
  source: documents/vol7-engineering/chapter02-dependencies/02-fetchcontent-and-cpm.md
  source_hash: f3dbe3f3d1eb8820b991d89416d52a1dc4bb8f47d34bca7a6d30718dc97cd0a4
  translated_at: '2026-12-03T16:14:43+00:00'
  engine: deepseek-flash
  token_count: 5820
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# FetchContent and CPM.cmake

In the last article we took a look at the fetch route: FetchContent brings fmt into the build tree with one block of declaration plus one call to `FetchContent_MakeAvailable`, CPM gets the same thing done in one line, it fetches at configure time and compiles at build time, the three directories under `_deps` each keep to themselves, and the second configure finishes in 0.1 seconds. So we have the map; this article walks the fetch route all the way through. Let me make "all the way through" concrete: you can swap the dependency in the example for another version, you can explain what happens at each step, and you can bring another library in following the same pattern.

Walking it all the way through rests on one promise from the manual: `FetchContent_MakeAvailable` guarantees that the declared dependencies get populated, either by an earlier call or by doing the populating itself. The original English is in the second-configure passage of [the previous article][landscape], and we won't repaste it here. The three questions in this article all grow out of that promise.

- How the version gets pinned down. Is writing a tag in GIT_TAG the same thing as writing a commit hash, what happens if you leave GIT_TAG out, and what happens if you change that line and configure again.
- Where the evidence for not re-fetching lives. The second configure finishes in 0.1 seconds — what does CMake look at to decide it doesn't need to touch the network, and what does it look at to decide that a changed tag means a re-fetch.
- What CPM gives you on top. The one-line form differs only in spelling; the genuinely new thing is a download cache shared across projects.

Each question gets its own set of measured records. Pinning uses three projects, each changing nothing but the GIT_TAG line. The evidence uses one complete copy, plus a single tag change. The cache uses two projects sharing one cache directory. All the records come from the same machine — GCC 16.2.1, CMake 4.4.4, Ninja 1.13.2, git 2.56.0, the same environment as the outputs in the previous article. You have the example directories, so you can redo every one of these experiments yourself.

## Pinning the version on GIT_TAG

The example project fetchcontent-demo's CMakeLists.txt (full text in [the previous article][landscape]) has `GIT_TAG 12.2.1` in its declaration block, taking the 12.2.1 tag made in the fmt repository. We'll try what else that line can say with three projects: one keeps the tag as it is, one swaps in the commit hash the tag points at, and one drops it entirely. These are variants of the example, named tag_pin, hash_pin, and no_tag; all three executables are called pin_demo and print one line with the version number. In the records the configure and git commands carry a `cmake -E chdir` prefix, meaning "go into that directory, then run the rest of the command"; we copy them as they are.

tag_pin's configure went through cleanly in 4.6 seconds. Here's an excerpt (we cut the six compiler-detection lines, which every project prints):

```terminal
$ cmake -E chdir tag_pin cmake -B build -G Ninja
-- {fmt} version: 12.2.1
-- Build type:
-- Configuring done (4.6s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/pkg-pin3.PlLnsE/tag_pin/build
```

Once configure is through, fmt's source is already inside the build tree. We go into its `build/_deps/fmt-src` and ask git: which commit is checked out right now, and what's the nearest tag called. The git command carries `-C build/_deps/fmt-src`, meaning point git at the repository in that directory and run there, the same effect as cd-ing in and typing; from here on we copy it without eliding.

```terminal
$ cmake -E chdir tag_pin git -C build/_deps/fmt-src rev-parse HEAD
208219daff58f2a7438f6931cc2ddc358acf33ef

$ cmake -E chdir tag_pin git -C build/_deps/fmt-src describe --tags
12.2.1
```

Let's spell out each of the two answers. `rev-parse HEAD` asks which commit this repository is currently sitting on, and git answers with a 40-character hexadecimal hash. `describe --tags` asks what the reachable tag is, walking back from the current commit, and git answers 12.2.1. Put the two together and the name lines up with the position: a tag is a name made in the repository for people to read, and underneath it sits a specific commit — under 12.2.1 sits the commit that hash points at. The build is seven steps:

```terminal
$ cmake --build tag_pin/build
[1/7] Building CXX object _deps/fmt-build/CMakeFiles/fmt-c.dir/src/fmt-c.cc.o
[2/7] Building CXX object CMakeFiles/pin_demo.dir/main.cpp.o
[3/7] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/os.cc.o
[4/7] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/format.cc.o
[5/7] Linking CXX static library _deps/fmt-build/libfmt.a
[6/7] Linking CXX static library _deps/fmt-build/libfmt-c.a
[7/7] Linking CXX executable pin_demo
```

We run it, and it prints one line:

```terminal
$ tag_pin/build/pin_demo
FMT_VERSION 120201
```

hash_pin swaps GIT_TAG for the same hash string. Set the two spellings side by side and the difference is one line:

```cmake
GIT_TAG 12.2.1
GIT_TAG 208219daff58f2a7438f6931cc2ddc358acf33ef
```

The hash on the second line is the very string rev-parse reported a moment ago. hash_pin's configure output differs from tag_pin's run in exactly two places: the time goes from 4.6 seconds to 2.4 seconds, and the project name in the paths changes from tag_pin to hash_pin:

```terminal
$ cmake -E chdir hash_pin cmake -B build -G Ninja
-- {fmt} version: 12.2.1
-- Build type:
-- Configuring done (2.4s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/pkg-pin3.PlLnsE/hash_pin/build
```

Let's ask git once more:

```terminal
$ cmake -E chdir hash_pin git -C build/_deps/fmt-src rev-parse HEAD
208219daff58f2a7438f6931cc2ddc358acf33ef
```

Still the same commit. hash_pin's build is also seven steps, running it also reports `FMT_VERSION 120201`, and you can't tell it apart from tag_pin. Write the tag or write the commit hash it points at — GIT_TAG accepts both spellings, and what gets fetched, compiled, and run comes out identical. One more note: the two configure runs differ by a single line of content, and their times differ by nearly a factor of two. That's the network, and we don't use it to draw a conclusion.

Which to write depends on what you want: for readability, write the tag, and whoever reads the declaration sees the version at a glance. For exactness down to the commit itself, write the hash. Under fmt's 12.2.1 sits exactly that hash.

no_tag drops GIT_TAG altogether, everything else unchanged. We run configure once, and it blows up on the opening move (excerpt; the six detection lines are cut):

```terminal
$ cmake -E chdir no_tag cmake -B build -G Ninja
[1/9] Creating directories for 'fmt-populate'
[1/9] Performing download step (git clone) for 'fmt-populate'
Cloning into 'fmt-src'...
fatal: invalid reference: master
CMake Error at fmt-subbuild/fmt-populate-prefix/tmp/fmt-populate-gitclone.cmake:66 (message):
  Failed to checkout tag: 'master'


FAILED: [code=1] fmt-populate-prefix/src/fmt-populate-stamp/fmt-populate-download /tmp/pkg-pin3.PlLnsE/no_tag/build/_deps/fmt-subbuild/fmt-populate-prefix/src/fmt-populate-download
cd /tmp/pkg-pin3.PlLnsE/no_tag/build/_deps && /usr/sbin/cmake -DCMAKE_MESSAGE_LOG_LEVEL=VERBOSE -P /tmp/pkg-pin3.PlLnsE/no_tag/build/_deps/fmt-subbuild/fmt-populate-prefix/tmp/fmt-populate-gitclone.cmake && /usr/sbin/cmake -E touch /tmp/pkg-pin3.PlLnsE/no_tag/build/_deps/fmt-subbuild/fmt-populate-prefix/src/fmt-populate-stamp/fmt-populate-download
ninja: build stopped: subcommand failed.

CMake Error at /usr/share/cmake/Modules/FetchContent.cmake:1933 (message):
  Build step for fmt failed: 1
Call Stack (most recent call first):
  /usr/share/cmake/Modules/FetchContent.cmake:1622 (__FetchContent_populateSubbuild)
  /usr/share/cmake/Modules/FetchContent.cmake:2160:EVAL:2 (__FetchContent_doPopulation)
  /usr/share/cmake/Modules/FetchContent.cmake:2160 (cmake_language)
  /usr/share/cmake/Modules/FetchContent.cmake:2401 (__FetchContent_Populate)
  CMakeLists.txt:11 (FetchContent_MakeAvailable)


-- Configuring incomplete, errors occurred!
```

Let's read it in order. The two `[1/9]` lines are the fetch sub-project's step output; the number is Ninja's progress marker, and the next section uses it again. `Cloning into 'fmt-src'...` means the clone is running, then git reports `fatal: invalid reference: master` — master is not a reference it knows. CMake then lays out the failure: `Failed to checkout tag: 'master'`, checking out the tag master failed. The block starting with FAILED copies out the target that failed and the command actually executed, and ninja stops. The call stack points back to line 11 of CMakeLists.txt, which is exactly the `FetchContent_MakeAvailable(fmt)` line; the failure travels up from there. At the end, `Configuring incomplete, errors occurred!`, and configure ends in failure.

Why master, of all things? Let's go look the answer up in the manual. FetchContent's GIT options delegate the fetching itself to the ExternalProject module, and the default for GIT_TAG is written on that page:

> GIT_TAG defaults to master, not the default Git branch name

In plain terms: GIT_TAG defaults to the literal value master, not to the repository's default branch name. The two errors in front of us line up exactly: CMake takes master and tries to check it out, git doesn't recognize the reference, the checkout fails, the download step fails along with it, and configure breaks off right there.

The record has one more detail: the clone itself completed, and a commit is left sitting in `_deps/fmt-src`. Let's ask git about it once more:

```terminal
$ cmake -E chdir no_tag git -C build/_deps/fmt-src rev-parse HEAD
eda105459b7be42e72ec6337ccb388b098a2acbe

$ cmake -E chdir no_tag git -C build/_deps/fmt-src describe --tags
fatal: No tags can describe 'eda105459b7be42e72ec6337ccb388b098a2acbe'.
Try --always, or create some tags.
```

The commit answers, so the clone left something behind. Now look at describe's answer: it says no tag can describe this commit. The checkout never got through, and the source sits at a position with no name. Down to practice: don't leave GIT_TAG out. Write a tag or write a commit hash, and the version stays pinned inside our own CMakeLists.txt.

The declaration has one more line, `GIT_SHALLOW TRUE`, and all three projects carry it. With it on, the fetch is a shallow clone, bringing only the topmost layer of commits and saving bandwidth; we won't go deeper into it here.

The tag-changing experiment runs on a different copy. The project is named repo-copy, a complete copy of the example, the executable is still fetch_demo, and it has already been configured once against 12.2.1, taking 3.7 seconds. We use one line of sed to swap 12.2.1 for 11.1.4:

```terminal
$ sed -i 's/GIT_TAG 12.2.1/GIT_TAG 11.1.4/' repo-copy/CMakeLists.txt && grep GIT_TAG repo-copy/CMakeLists.txt
    GIT_TAG 11.1.4
```

One line of the declaration changed, so we configure again. Output excerpt (no detection lines this time; the record never had them):

```terminal
$ cmake -E chdir repo-copy cmake -B build -G Ninja
-- {fmt} version: 11.1.4
-- Build type:
-- Configuring done (1.2s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/pkg-anat2.JJGyZS/repo-copy/build
```

The version line now says 11.1.4. This run wasn't a no-op: the declaration changed, the fetched source changed with it, and only then does configure print a different version. It took 1.2 seconds. What decides that a re-fetch is needed is the evidence, and we go look at it in the next section. Then we rebuild (the record keeps the last three steps):

```terminal
$ cmake --build repo-copy/build | tail -3
[3/5] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/format.cc.o
[4/5] Linking CXX static library _deps/fmt-build/libfmt.a
[5/5] Linking CXX executable fetch_demo
```

fmt's format.cc was compiled again, the library was linked again, and the executable was linked again. We run it:

```terminal
$ repo-copy/build/fetch_demo
你好，世界！FMT_VERSION 是 110104。
```

110104 splits into 11, 01, 04, which reads as 11.1.4. The three steps we just walked are the complete evidence for the previous article's line "on the fetch route, the version is in your hands": sed changes one line of the declaration, configure re-fetches, and running reports the new version number. On the fetch route, upgrading is that one action. The version changed, yet the headers and the binary still come from the same fetch, so the two halves stay matched without anything extra to worry about.

## The evidence inside _deps

The division of labour across the three directories under `_deps` is: fmt-src holds the source, fmt-build holds fmt's own build, fmt-subbuild drives the fetching — there's an `ls` output in [the previous article][landscape]. What lets a second configure skip the re-fetch, and what makes a changed GIT_TAG trigger one, is decided from evidence kept in fmt-subbuild. We go into the stamp directory inside repo-copy's build tree, where the fetch step markers and the evidence files live (the listing below is the state left behind by the 12.2.1 fetch):

```terminal
$ ls repo-copy/build/_deps/fmt-subbuild/fmt-populate-prefix/src/fmt-populate-stamp
fmt-populate-build
fmt-populate-configure
fmt-populate-done
fmt-populate-download
fmt-populate-gitclone-lastrun.txt
fmt-populate-gitinfo.txt
fmt-populate-install
fmt-populate-mkdir
fmt-populate-patch
fmt-populate-patch-info.txt
fmt-populate-test
fmt-populate-update-info.txt
```

The rest of the names in the listing — mkdir, patch, configure, build, install, test, done, besides download — read plainly as step names: fetching goes step by step, each finished step leaves a marker of the same name, and patch-info.txt and update-info.txt are text files that travel with the steps. The target FAILED in the error output, fmt-populate-download, is the marker for the download step. Let's pick three of the files and go through them.

- `fmt-populate-download` is the download step's completion marker. The command that the FAILED block copied out in the previous section ends with `cmake -E touch` plus this file's full path; only after the download step runs to success does this file show up.
- `fmt-populate-gitclone-lastrun.txt` — the name says it's about the last run of the gitclone script. What it actually records was never opened in this article's records, and we won't pretend to know.
- `fmt-populate-gitinfo.txt` — the evidence for deciding whether to re-fetch is recorded inside it. We read the whole thing out (the contents come from a separate capture, so the path prefix differs from the repo-copy group, but the fields are the same set):

```terminal
$ cat build/_deps/fmt-subbuild/fmt-populate-prefix/src/fmt-populate-stamp/fmt-populate-gitinfo.txt
# This is a generated file and its contents are an internal implementation detail.
# The download step will be re-executed if anything in this file changes.
# No other meaning or use of this file is supported.

method=git
command=/usr/sbin/cmake;-DCMAKE_MESSAGE_LOG_LEVEL=VERBOSE;-P;/tmp/pkg-gi.4S1bFa/rc/build/_deps/fmt-subbuild/fmt-populate-prefix/tmp/fmt-populate-gitclone.cmake
source_dir=/tmp/pkg-gi.4S1bFa/rc/build/_deps/fmt-src
work_dir=/tmp/pkg-gi.4S1bFa/rc/build/_deps
repository=https://github.com/fmtlib/fmt.git
remote=origin
init_submodules=TRUE
recurse_submodules=--recursive
submodules=
CMP0097=NEW
```

The first three lines are the file's own explanation, so let me put them into other words: this is a generated file and its contents are an internal implementation detail. If anything in this file changes, the download step will be re-executed. No other meaning or use of this file is supported. The key-value pairs below record this fetch's parameters: method=git, so it comes in through git. The repository line is the URL written in CMakeLists.txt. source_dir and work_dir record where fmt-src and _deps sit in the build tree. The command line is the command actually executed, running a script under fmt-populate-prefix/tmp called gitclone. The no_tag errors came out of that gitclone script; the tag is written into the script, and when the tag changes, this whole neighborhood gets regenerated.

Match the rule against the measurements. For the second configure we changed nothing, so nothing variable is in gitinfo, the download step doesn't rerun, and the opening line "the second configure finishes in 0.1 seconds" is what that looks like. In the tag-change run, the declaration goes from 12.2.1 to 11.1.4, fmt-subbuild gets regenerated along with it, the download step reruns, and the new version comes down inside those 1.2 seconds, after which the build and the run all switch to 11.1.4. Whether a fetch needs to happen again is decided from the contents of these local files, not by asking the network, and not by guessing.

fmt-subbuild itself deserves a look too. The records list it with ls: CMakeLists.txt, CMakeCache.txt, and build.ninja are all there, so it's a fully configured little project. When it runs, Ninja drives it: the two `[1/9]` lines at the start of the no_tag error output are its step output, Creating directories and Performing download step, and those are its own step names. Underneath, fetching is a small project with its own build files, driven by the outer project when configure runs.

## What CPM gives you on top

CPM's spelling folds the whole declaration block into one line: `include` a script, and one `CPMAddPackage` line expands `gh:fmtlib/fmt#12.2.1` into a complete declaration. The full CMakeLists and the README's positioning line are in [the previous article][landscape], so we won't repeat them. This section looks at what it genuinely gives you on top: the cache.

What this cache layer solves, we start from the default behavior the README describes. CPM's README leaves one sentence in its Limitations section:

> For every new build directory, all dependencies are initially downloaded and built from scratch. To avoid extra downloads it is recommend to set the CPM_SOURCE_CACHE environmental variable.

Let me put that into other words: for every new build directory, all dependencies get downloaded and built from scratch. To avoid extra downloads, set the CPM_SOURCE_CACHE environment variable. CPM sits on top of FetchContent (in [the previous article][landscape], cpm-demo's `_deps` is identical to fetchcontent-demo's), so this default behavior is also what FetchContent looks like used on its own: each project fetches its own copy, one source tree for one build tree. The two examples are exactly that — each has its own fmt sitting in its own build/_deps.

The previous article's line "after the fetch completes, a cache is left in _deps and later configures don't go online" was talking about the cache inside the build tree: fmt-src sits under build/_deps, one per project, and if you delete the build directory it's gone, and other projects can't use it. CPM_SOURCE_CACHE is a different layer: its directory sits outside the build tree, and every project on the machine that sets it shares one copy. The README's "every new build directory downloads from scratch" describes exactly the place the former layer can't reach.

We arrange the measurement in two steps: two projects each carry a copy of CPM.cmake (v0.43.2, the same version as in cpm-demo), named proj1 and proj2, both fetching the same fmt 12.2.1 with CPM, both setting `CPM_SOURCE_CACHE` to the same directory, configured one after the other. The first project faces a cold cache (output excerpt; the six detection lines are cut):

```terminal
$ CPM_SOURCE_CACHE=/tmp/pkg-cach.Qgwsdp/shared-cache cmake -E chdir proj1 cmake -B build -G Ninja
-- CPM: Adding package fmt@12.2.1 (12.2.1 to /tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682)
-- {fmt} version: 12.2.1
-- Build type:
-- Configuring done (2.9s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/pkg-cach.Qgwsdp/proj1/build
```

Let's read that output line a little more closely. `CPM: Adding package fmt@12.2.1` reports which package at which version it's adding. The parentheses carry source and destination: `12.2.1 to /tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682` — what follows "to" is the location in the cache, one level for the package name, one for e682. configure took 2.9 seconds. After the fetch we measured the cache directory:

```terminal
$ du -sh /tmp/pkg-cach.Qgwsdp/shared-cache | cut -f1
6.8M

$ find /tmp/pkg-cach.Qgwsdp/shared-cache -maxdepth 3 | head -8
/tmp/pkg-cach.Qgwsdp/shared-cache
/tmp/pkg-cach.Qgwsdp/shared-cache/fmt
/tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682
/tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682/test
/tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682/support
/tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682/src
/tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682/include
/tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682/doc
```

6.8M, with one level called e682 under fmt, and inside that include, src, doc, test, support — a complete copy of fmt's source has moved into the cache. Now the second project, same cache (the six detection lines are cut as usual; the extra Found Git line is git detection output, and the call that prints it in CPM.cmake v0.43.2 sits on the cache-hit branch, so that line is the trace of proj2 taking the cached path):

```terminal
$ CPM_SOURCE_CACHE=/tmp/pkg-cach.Qgwsdp/shared-cache cmake -E chdir proj2 cmake -B build -G Ninja
-- Found Git: /usr/sbin/git (found version "2.56.0")
-- {fmt} version: 12.2.1
-- Build type:
-- CPM: Adding package fmt@12.2.1 (12.2.1 at /tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682)
-- Configuring done (0.2s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/pkg-cach.Qgwsdp/proj2/build
```

Same CPM output line, one preposition changed: `12.2.1 at /tmp/pkg-cach.Qgwsdp/shared-cache/fmt/e682`, the path character-for-character the same as the first line. "to" means it fetched and put it in the cache; "at" means the thing is already there. The second project downloaded nothing, and configure took 0.2 seconds. What CPM uses to decide the cache holds the source it wants isn't fully said by two output lines, and what we can see is the result: the paths match, and no download happened. Let's look at the `_deps` in its build tree:

```terminal
$ ls proj2/build/_deps
fmt-build
```

Only fmt-build is in the listing, and fmt-src is gone. The source stays in the cache, and the build tree doesn't keep a duplicate copy. fmt still has to be compiled, so let's look at the build output:

```terminal
$ CPM_SOURCE_CACHE=/tmp/pkg-cach.Qgwsdp/shared-cache cmake --build proj2/build
[1/5] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/os.cc.o
[2/5] Building CXX object CMakeFiles/proj2.dir/main.cpp.o
[3/5] Building CXX object _deps/fmt-build/CMakeFiles/fmt.dir/src/format.cc.o
[4/5] Linking CXX static library _deps/fmt-build/libfmt.a
[5/5] Linking CXX executable proj2
```

Counting it up: five steps, fmt takes three, proj2's own main.cpp and the link take two, and running reports `FMT_VERSION 120201`. The cache saves the download, not the compile; each project's build tree compiles its own copy.

Let's glance back at proj1's record too: the build is five steps, and running reports `FMT_VERSION 120201` as well. The cache changes where the source comes from; what gets compiled comes out the same on both sides.

For timing we only compare within one record: 2.9 seconds against 0.2 seconds, cold cache against warm cache. As for why 2.9 seconds is an order of magnitude faster than the 33.7 seconds in the previous article — same machine, the network fluctuates a lot, and absolute numbers across records don't count.

## How to pick between the two spellings

For picking, let me give you two concrete judgments. With only one project on hand, one or two dependencies, and no appetite for extra foreign files in the repository, FetchContent is enough: CMake ships it, the declaration is one block, and it carried every experiment in the previous article and this one. The other way round: several projects on one machine repeatedly fetching the same batch of libraries, or CI starting from a cold environment every time, where downloads are slow — that's where CPM's cache earns its keep, 0.2 seconds against 2.9 seconds in the same record. The cost is plain too: a 46027-byte script goes into the repository and gets version-controlled along with it, which is exactly what cpm-demo does. If you want to convert existing FetchContent declarations to CPM, do it the way cpm-demo does: add a cmake/ directory in the repository holding CPM.cmake, replace the include line, and turn the declaration into one CPMAddPackage line. This tutorial's examples are configured both ways, one directory per spelling, and you can run whichever you like.

For the deeper trade-offs, how to settle among several routes, this article stops at those two judgments; the full discussion is left to the planned "Choosing a Route" article in this chapter.

The next article covers vcpkg, where the standalone package manager of the four routes gets its start. It's also in chapter 2, dependencies and package management, but positioned later; installing and configuring vcpkg and Conan both come in later articles of this chapter. What the standalone package manager has in hand right now is the positioning line and one configure command ([the previous article][landscape]); we start pasting the real thing in the next article.

## The accompanying examples

This article's accompanying examples are still the two directories under code/examples/vol7/dependencies/, with the full CMakeLists in [the previous article][landscape]. fetchcontent-demo/ declares its dependency with CMake's built-in FetchContent, while cpm-demo/ has an extra cmake/ directory holding the CPM.cmake script, 46027 bytes, carried in the repository so you don't have to download it elsewhere.

The build steps are the same as the previous article's: go into the directory, `cmake -B build -G Ninja`, then `cmake --build build`, and the executable is under build/. To redo this article's experiments, the example directories are all the material you need: copy one, change the GIT_TAG line, delete build and configure again. Swapping in a hash, leaving GIT_TAG out, and changing the tag to a different version all start the same way. To swap fmt for another library, the two places to change are the GIT_REPOSITORY address and the dependency name, and GIT_TAG still has to be written; this article didn't measure a second library, so the spelling is what you can read off the declaration block.

::: tip The first build needs a network connection
Both examples' dependencies are fetched from GitHub at configure time, so the first configure needs a network connection; after the fetch completes a cache is left in _deps, and later configures don't go online. This article's measured configures run anywhere from 0.2 seconds to 4.6 seconds, and the previous article's two runs were 33.7 seconds and 25.4 seconds — same machine, the difference is the network, and we only compare timings within one record.
:::

Your output will differ from what this article pastes in two places. The project names in the paths — tag_pin, hash_pin, no_tag, repo-copy, proj1, proj2 — and that `/tmp/pkg-` prefix are the working directories at measurement time, so running it yourself gives you your own paths. The configure and build timings follow your machine and your network. Every other line — version numbers, hashes, error text — should match character for character.

## References

- [CMake manual, FetchContent module][cmake-fetchcontent]. The semantics of `FetchContent_MakeAvailable` come from this page; the original English is in [the previous article][landscape].
- [CMake manual, ExternalProject module][cmake-externalproject]. The sentence about GIT_TAG's default comes from here, and FetchContent's GIT options delegate fetching to it.
- [CPM.cmake's README][cpm-readme]. The original sentence about CPM_SOURCE_CACHE in the Limitations section comes from here.
- [CPM.cmake's releases page][cpm-releases]. The v0.43.2 release assets are on this page.

[landscape]: 01-package-landscape.md
[cmake-fetchcontent]: https://cmake.org/cmake/help/latest/module/FetchContent.html
[cmake-externalproject]: https://cmake.org/cmake/help/latest/module/ExternalProject.html
[cpm-readme]: https://github.com/cpm-cmake/CPM.cmake
[cpm-releases]: https://github.com/cpm-cmake/CPM.cmake/releases
