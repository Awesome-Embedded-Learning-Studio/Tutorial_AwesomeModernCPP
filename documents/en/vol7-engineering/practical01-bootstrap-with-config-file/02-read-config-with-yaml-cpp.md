---
title: "Reading it in: reading config with yaml-cpp"
description: "Bring the first third-party library of the practice topic into the project: FetchContent pulls yaml-cpp 0.9.0's source, LoadFile reads greet.yaml into a Node tree, as<T> pulls out the greeting and the repeat count, three predicates identify node types, an iterator walks the recipient list, and configure, build, run, and type checks each have a local record"
chapter: 7
order: 2
tags:
  - host
  - cpp-modern
  - beginner
  - 入门
difficulty: beginner
platform: host
cpp_standard: [20]
reading_time_minutes: 18
prerequisites:
  - "vol7 practice topic 01: What belongs in config"
  - "vol7 ch02 02: FetchContent and CPM.cmake"
related:
  - "What belongs in config"
  - "Mapping nodes onto your own structs"
  - "FetchContent and CPM.cmake"
translation:
  source: documents/vol7-engineering/practical01-bootstrap-with-config-file/02-read-config-with-yaml-cpp.md
  source_hash: 1e75f550a86d3204ce9e187869770c2633ea077684e246d07237584a085abcf7
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 5829
---

# Reading it in: reading config with yaml-cpp

## The file exists, but the program can't read it yet

In the previous article, [What belongs in config](01-what-belongs-in-config.md), we read greet.yaml from line 1 to line 11, named all four keys one by one, and got mapping, sequence, and scalar sorted out. On the program side nothing changed at all: the greeting in the companion example still sits in main.cpp, greet.yaml lies in the directory, and not a line of code touches it.

A file is a file and a program is a program. To connect the two ends we're missing something that reads the bytes in and turns them into something the program can reach for. Indentation, quotes, flow style, type inference, comments, and blank lines — pull any one of YAML's details out and it's enough for its own article; I'm not going to write a parser myself.

This article uses yaml-cpp, the first third-party library the practice topic brings in. Bringing in a library follows roughly the same four steps: find the library you want, read its docs, pull its source into the project with CMake's FetchContent, and call the interface it gives you. Once these four steps go smoothly, adding libraries like spdlog later takes the same road; only the library name and a few lines of declaration change.

We'll go through the four steps. yaml-cpp gets into the project and compiles. The program can read greet.yaml into a node tree, pull out a string and an integer by name, and tell whether each node is a scalar, a sequence, or a mapping. Configure, build, run, and type checks all have records; we'll go through them one at a time.

Let's draw the boundary. Error handling isn't covered in this article; we only note that LoadFile throws when the file doesn't exist. You can see the full try/catch in the next article's example main, but the body here doesn't go into it. As planned, mapping nodes onto your own struct is the next article's job, and writing back to the file is further out. Which of CPM, vcpkg, and Conan to pick was covered in Chapter 2, Article 1; we only point back to it here.

## Bringing yaml-cpp in

yaml-cpp says what it is in the first paragraph of its README<RefLink :id="1" preview="yaml-cpp README, positioning sentence and official wiring" />; let's bring the original sentence out:

> `yaml-cpp` is a YAML parser and emitter in C++ matching the YAML 1.2 spec.

We'll turn it over: a YAML parser and emitter written in C++; the authors say it aligns with the YAML 1.2 spec. The parser handles reading and the emitter handles writing; this article only uses the reading half, and the writing half shows up in Writing it back as planned.

Licensing is something to check when picking a library. yaml-cpp uses MIT<RefLink :id="3" preview="yaml-cpp LICENSE, MIT, Jesse Beder" />, with Jesse Beder as the copyright holder and years from 2008 to 2015. MIT lets us use, modify, and redistribute it in our own projects on the condition that we keep the copyright and license notices; commercial use is allowed too.

For the version we use 0.9.0, released on February 4, 2026<RefLink :id="4" preview="yaml-cpp 0.9.0, GitHub releases, 2026-02-04" />. The version has to be pinned down. Chapter 2's second article, [FetchContent and CPM.cmake](../chapter02-dependencies/02-fetchcontent-and-cpm.md), tried both spellings of GIT_TAG, a tag and the commit hash it points at, and what gets pulled down is the same. We'll follow that article and write the tag.

The tag name carries a prefix: it's yaml-cpp-0.9.0, and 0.9.0 alone won't work. The prefix is set by the repository itself; the README's wiring writes it as the `<tag_name>` placeholder, so when we fill it in we go by the tag name in the repository and don't build it from the version number ourselves.

Here's the official wiring from the README, pasted as is:

```cmake
include(FetchContent)

FetchContent_Declare(
  yaml-cpp
  GIT_REPOSITORY https://github.com/jbeder/yaml-cpp.git
  GIT_TAG <tag_name> # Can be a tag (yaml-cpp-x.x.x), a commit hash, or a branch name (master)
)
FetchContent_MakeAvailable(yaml-cpp)

target_link_libraries(YOUR_LIBRARY PUBLIC yaml-cpp::yaml-cpp) # The library or executable that require yaml-cpp library
```

Two things to watch. The GIT_TAG line takes the tag name just mentioned: 0.9.0 has to be written yaml-cpp-0.9.0. The last line uses `yaml-cpp::yaml-cpp`, an aliased target with a double colon; it brings the header path, compile definitions, and the library file along with it, so you don't have to write the include directory by hand.

CMakeLists.txt is 19 lines in total, with a few additions over the official wiring: a project declaration at the top, GIT_SHALLOW TRUE in the declaration block, the link section split from one example target into the two targets greet and yaml_types, and PUBLIC swapped for PRIVATE. Here it is:

```cmake
cmake_minimum_required(VERSION 3.20)
project(greet LANGUAGES CXX)

include(FetchContent)
FetchContent_Declare(
    yaml-cpp
    GIT_REPOSITORY https://github.com/jbeder/yaml-cpp.git
    GIT_TAG yaml-cpp-0.9.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(yaml-cpp)

add_executable(greet main.cpp)
target_compile_features(greet PRIVATE cxx_std_20)
target_link_libraries(greet PRIVATE yaml-cpp::yaml-cpp)

add_executable(yaml_types types.cpp)
target_compile_features(yaml_types PRIVATE cxx_std_20)
target_link_libraries(yaml_types PRIVATE yaml-cpp::yaml-cpp)
```

Let's line the line numbers up. Lines 4 through 11 are where yaml-cpp lives: include at the top, the declaration takes the six lines in the middle, and FetchContent_MakeAvailable closes it out. Lines 13 through 15 build greet and link it; lines 17 through 19 build yaml_types and link it. The two executables share one copy of the library source; there's only one yaml-cpp in the build tree.

Line 9 is GIT_SHALLOW TRUE, which fetches only the newest layer of commits without dragging the repository history along, saving traffic. Chapter 2's second article mentioned this option but only said shallow clone without going into it; we won't go into it here either.

The first configure has to clone yaml-cpp's source from GitHub. Here's the record:

```console
-- The CXX compiler identification is GNU 16.2.1
-- Detecting CXX compiler ABI info
-- Detecting CXX compiler ABI info - done
-- Check for working CXX compiler: /usr/sbin/c++ - skipped
-- Detecting CXX compile features
-- Detecting CXX compile features - done
-- Configuring done (19.4s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/tmp.h8ty8Tpd5M/build
```

The first six lines are compiler detection, which every machine goes through. On another computer the version number and the `/usr/sbin/c++` path will differ, so what you get will most likely differ from here. The last line gives the build tree location, this time a temporary directory under /tmp.

Next we build. Pasting all the output would be too long, so we take the first five lines:

```console
[0/2] Re-checking globbed directories...
[1/44] Building CXX object _deps/yaml-cpp-build/CMakeFiles/yaml-cpp.dir/src/directives.cpp.o
[2/44] Building CXX object _deps/yaml-cpp-build/CMakeFiles/yaml-cpp.dir/src/binary.cpp.o
[3/44] Building CXX object _deps/yaml-cpp-build/CMakeFiles/yaml-cpp.dir/src/null.cpp.o
[4/44] Building CXX object _deps/yaml-cpp-build/CMakeFiles/yaml-cpp.dir/src/exceptions.cpp.o
```

The `[0/2]` line at the start is a re-check when yaml-cpp collects its source files with glob, which is normal output. Each step after that compiles one source file, and the path carries `_deps/yaml-cpp-build`, so you can tell from the path that it's compiling the source it pulled down. Once the library is built and linked into a static library, it builds the three small tools that ship with yaml-cpp — read, parse, and sandbox — and only then does it get to our greet and yaml_types.

The artifact is at `build/_deps/yaml-cpp-build/libyaml-cpp.a`. yaml-cpp builds a static library by default. The README says that to build a shared library you have to turn `YAML_BUILD_SHARED_LIBS` ON<RefLink :id="1" preview="yaml-cpp README, static library default" />; we didn't flip that switch, so we get a static library, and at link time the object files it uses are merged into the executable.

FetchContent fetching source at configure time, how the `_deps` directories divide the work, and why the second configure doesn't re-fetch were all covered in [FetchContent and CPM.cmake](../chapter02-dependencies/02-fetchcontent-and-cpm.md). This part does one thing only: wire yaml-cpp in following that pattern and see that it compiles. fmt and yaml-cpp sit in the same layout in the build tree, with the same directory names and stamp files; swapping libraries doesn't change the process.

## Reading the file in one line

Once yaml-cpp is in the project, reading the file is down to one line of code. Line 13 of main.cpp is it:

```cpp
YAML::Node config = YAML::LoadFile("greet.yaml"); // 这一步，从文件中读取完毕之后直接解析得到结果
```

`LoadFile` opens the file at the path, parses the whole YAML document, and returns the root node of the tree. Its return type, `YAML::Node`, is the catch-all name for a node in yaml-cpp: the root, the mappings in the middle, and the scalars at the ends are all represented by it — different shapes, same type. Getting config means getting the entry point to the whole greet.yaml.

Values come out through `as<T>`, one value per line on lines 14 and 15. Let's look at the code:

```cpp
// 拿东西
const std::string greeting = config["greeting"].as<std::string>();
const int repeat = config["repeat"].as<int>();
```

Let's read these two lines. `config["greeting"]` takes the greeting branch from the root by name, and `as<std::string>()` says to take it as a string. Writing `as<int>()` takes it as an integer; the type in the angle brackets is the C++ type we want, and the number we get can go straight into a for loop without another conversion.

main.cpp is 27 lines in total; here it is:

```cpp
#include <yaml-cpp/yaml.h>

#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
  if (argc != 2) {
    std::cerr << "用法：greet <名字>\n";
    return 1;
  }
  const std::string name = argv[1];

  YAML::Node config = YAML::LoadFile("greet.yaml");
  const std::string greeting = config["greeting"].as<std::string>();
  const int repeat = config["repeat"].as<int>();

  for (int i = 0; i < repeat; ++i) {
    std::cout << greeting << "，" << name << "！\n";
  }

  for (YAML::const_iterator it = config["default_recipients"].begin();
       it != config["default_recipients"].end(); ++it) {
    std::cout << greeting << "，" << it->as<std::string>() << "！\n";
  }

  return 0;
}
```

Let's walk the program's structure. Lines 6 through 11 take the command-line argument and print one line of usage and exit if no name is given. Line 13 reads the file, and lines 14 and 15 pull out the two values. Lines 17 through 19 print the greeting repeat times; the name on line 18 comes from the command line. Lines 21 through 24 walk the default list and print each name in it too. Line 26 returns 0.

We run it in the example directory with a name on the command line:

```console
$ ./build/greet Alice
你好，Alice！
你好，Alice！
你好，小明！
你好，小红！
你好，小刚！
```

Let's count: five lines of output. The names on the first two lines are Alice, and repeat in greet.yaml is 2, so the loop turns twice. The last three lines are the three names in default_recipients, one per person. The greeting “你好” comes from line 2 of greet.yaml; main.cpp doesn't hard-code it.

You can change the greeting on line 2 of greet.yaml yourself, save, and run the same command again; the output changes with it, and the executable doesn't get rebuilt by a single byte. The previous article said changing a value doesn't need a rebuild; here is where we see it.

::: warning Relative paths resolve against the working directory
`"greet.yaml"` has no directory, so when you run the program it looks for the file relative to its working directory. Run it in the example directory and the file is right there. Move to another directory and the program looks for greet.yaml in that directory; if it doesn't find it, `LoadFile` throws.
:::

Let's run it with no arguments. The program prints one line of usage and exits, taking the branch on lines 7 through 10:

```console
$ ./build/greet
用法：greet <名字>
```

## Recognizing node types

yaml-cpp also keeps a Tutorial wiki that covers the new API, and we look at one sentence in it<RefLink :id="5" preview="yaml-cpp Tutorial wiki, Basic Parsing and Node Editing" />:

> All nodes in a YAML document (including the root) are represented by `YAML::Node`.

That means every node in a YAML document, the root included, is represented by `YAML::Node`. The Tutorial shows `IsSequence()`; `IsScalar()` and `IsMap()` are the same kind of predicate on Node, and all three work in a real test on 0.9.0, so we ask a node all three questions at once: is it a scalar, a sequence, or a mapping?

types.cpp does exactly this; it's 20 lines in total, here it is:

```cpp
#include <yaml-cpp/yaml.h>

#include <iostream>

void report(const YAML::Node& node, const char* name) {
  std::cout << name << ": IsScalar=" << node.IsScalar()
            << " IsSequence=" << node.IsSequence()
            << " IsMap=" << node.IsMap() << "\n";
}

int main() {
  YAML::Node config = YAML::LoadFile("greet.yaml");
  report(config, "整份文件");
  report(config["greeting"], "greeting");
  report(config["repeat"], "repeat");
  report(config["default_recipients"], "default_recipients");
  report(config["output"], "output");
  report(config["output"]["color"], "output.color");
  return 0;
}
```

Lines 5 through 9 are the report function: it takes a node and a name and prints the three predicate results next to each other. iostream prints true as 1 and false as 0 by default, so the output has only 0s and 1s. Let's count: line 12 reads the file, lines 13 through 18 pass six nodes in one by one, and for output.color it passes `config["output"]["color"]`.

Let's run it:

```console
$ ./build/yaml_types
整份文件: IsScalar=0 IsSequence=0 IsMap=1
greeting: IsScalar=1 IsSequence=0 IsMap=0
repeat: IsScalar=1 IsSequence=0 IsMap=0
default_recipients: IsScalar=0 IsSequence=1 IsMap=0
output: IsScalar=0 IsSequence=0 IsMap=1
output.color: IsScalar=1 IsSequence=0 IsMap=0
```

Let's read it line by line. Of the three numbers for the whole file, only IsMap is 1, so the root node is a mapping. greeting and repeat have IsScalar 1, so both values are scalars. default_recipients has IsSequence 1, so the list is a sequence. output has IsMap 1 for itself; it's a mapping too, with color nested inside. output.color has IsScalar 1, so the color switch is a scalar.

Let's set this against the three basic building blocks from Article 1<RefLink :id="2" preview="YAML 1.2.2 spec, Chapter 1 Introduction to YAML" />: three rows against three things, matching one to one:

| Name in Article 1 | How it's written in YAML | Predicate in the program | Example in greet.yaml |
| ----------------- | ------------------------ | ------------------------ | --------------------- |
| Mapping           | key-value pair, value after the colon | IsMap()      | the whole file, output |
| Sequence          | starts with a dash, one per line | IsSequence()        | default_recipients    |
| Scalar            | a single value           | IsScalar()               | 你好, 2, true          |

Nested lookup is the same thing as reading down the indentation in Article 1; we just swapped the reader for a program. output.color is written `config["output"]["color"]` in code: the first set of brackets enters the output layer, the second enters color. One level deeper in indentation means one more set of brackets in the program; the levels and positions line up.

Writing config, people don't think much of knowing the types; reading config, a program cares a lot. When you get a YAML document you've never seen, ask what the root node is, then keep asking down layer by layer which branch is a sequence and which is a mapping; ask first and then take, and what you take out won't surprise you.

## Walking the list

The list is called default_recipients in greet.yaml, and the branch in the program is a sequence of length three. The Tutorial gives two ways to walk a sequence, one by index and one with an iterator<RefLink :id="5" preview="yaml-cpp Tutorial wiki, Basic Parsing and Node Editing" />; we'll follow the iterator version. In the excerpt, `primes` is the sequence read earlier in the Tutorial by `YAML::Load("[2, 3, 5, 7, 11]")`; we only take the latter half:

```cpp
for (YAML::const_iterator it=primes.begin();it!=primes.end();++it) {
  std::cout << it->as<int>() << "\n";
}
```

main.cpp uses the same spelling:

```cpp
for (YAML::const_iterator it = config["default_recipients"].begin();
     it != config["default_recipients"].end(); ++it) {
  std::cout << greeting << "，" << it->as<std::string>() << "！\n";
}
```

Let's separate the three actions. `begin()` gives an iterator pointing at the first entry, `end()` gives the position at the end that can't be dereferenced, and `++it` moves the iterator one step forward; moving to end() means you've walked it all. In the loop body, `it->as<std::string>()` takes the current entry as a string, and what you get is one name from the list.

Each entry comes out as a scalar, the same kind as greeting, just attached under a sequence. To the program the names are unfamiliar strings; `std::string` takes them fine, and we don't need to change code for them.

We could walk by index too; the Tutorial's `primes[i].as<int>()` means the same thing, and `config["default_recipients"][0]` gets the first name. This article uses an iterator because the sequence length is written in the config file and the program doesn't know it ahead of time; the iterator doesn't ask for the length, it takes one at a time and stops when it hits end().

The three names in the list each appear once in the output above, matching lines 6 through 8 of greet.yaml one to one. Swap the list and the program still walks it all; not a character of code changes.

## Four steps done, the yaml-cpp pattern works

Looking back and counting, this article leaves us with a fair amount. yaml-cpp is in the project; lines 4 through 11 of CMakeLists.txt are where it lives, and swapping the library for spdlog or something else later touches the same block.

On the program side, `LoadFile` reads greet.yaml into a Node tree in one line, `as<T>` pulls the greeting and the count out of the tree, and the three predicates tell scalar, sequence, and mapping apart. Getting yaml-cpp into the project and reading config out of it: that pattern works now.

The next library takes the same road; we'll do these four steps again: find the library, read its docs, bring it in with FetchContent, and call its interface. The trouble spot differs from library to library: yaml-cpp's trouble is that there are many node types and you have to ask the shape before you take, while fmt needs just one format call.

As planned, the next article, Mapping nodes onto your own structs, maps nodes onto your own types. When you write your struct, a key in greet.yaml that doesn't match a member, a missing key, and a wrong type all need an answer. Further out, Writing it back covers writing a Node out as a YAML file.

We'll also account for what this article didn't touch. Writing back to a file isn't touched yet, and the comparison of package managers was covered in Chapter 2, Article 1 and isn't repeated here.

## Companion example

The four files are in `code/examples/vol7/practice-config/02-yaml-read/`. Let's count them: CMakeLists.txt, main.cpp, types.cpp, and greet.yaml, byte-for-byte the same as in Article 1. The build happens in the example directory, two commands:

```console
$ cmake -B build -G Ninja
$ cmake --build build
```

Both executables land under build/. Run greet with a name and it prints five greetings; with no arguments it prints one line of usage. yaml_types takes no arguments and prints the type table. Both programs find greet.yaml by relative path, so running them in the example directory is the simplest.

::: tip The first build needs a network connection

FetchContent is a network operation, so building this CMake project requires an internet connection; otherwise configure fails.

From the second time on it doesn't need one! Because the pulled source stays in build/_deps. So if you find what got pulled is broken, the fix is to delete the build directory and configure again, which pulls it once more.
:::

## References

The external documents cited in the body are all in the cards below, and their numbering matches the citation markers in the body. The example source and build records aren't in the cards; they come from the example directory in the repository and local runs, with locations and commands in the previous section.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Jesse Beder"
    title="yaml-cpp README"
    publisher="GitHub"
    chapter="positioning sentence, official FetchContent wiring, static library default"
    url="https://raw.githubusercontent.com/jbeder/yaml-cpp/master/README.md"
  />
  <ReferenceItem
    :id="2"
    author="YAML Language Development Team"
    title="YAML Ain't Markup Language (YAML™) Specification, Revision 1.2.2"
    publisher="yaml.org"
    :year="2021"
    url="https://yaml.org/spec/1.2.2/"
  />
  <ReferenceItem
    :id="3"
    author="Jesse Beder"
    title="yaml-cpp LICENSE (MIT)"
    publisher="GitHub"
    chapter="Copyright (c) 2008-2015 Jesse Beder"
    url="https://raw.githubusercontent.com/jbeder/yaml-cpp/master/LICENSE"
  />
  <ReferenceItem
    :id="4"
    author="Jesse Beder"
    title="yaml-cpp 0.9.0"
    publisher="GitHub releases"
    :year="2026"
    chapter="yaml-cpp-0.9.0, 2026-02-04"
    url="https://github.com/jbeder/yaml-cpp/releases/tag/yaml-cpp-0.9.0"
  />
  <ReferenceItem
    :id="5"
    author="Jesse Beder"
    title="yaml-cpp Tutorial (wiki)"
    publisher="GitHub Wiki"
    chapter="Basic Parsing and Node Editing"
    url="https://raw.githubusercontent.com/wiki/jbeder/yaml-cpp/Tutorial.md"
  />
</ReferenceCard>
