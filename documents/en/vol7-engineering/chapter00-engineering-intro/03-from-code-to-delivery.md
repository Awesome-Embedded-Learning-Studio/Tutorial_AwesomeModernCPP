---
title: "A C++ Project from Code to Delivery"
description: "A guide to Volume 7: how builds, dependencies, debugging and profiling, tests, code quality, continuous integration, and releases fit together, and how version control supports them all."
chapter: 7
order: 3
tags:
  - host
  - cpp-modern
  - beginner
  - 入门
  - 工程实践
difficulty: beginner
platform: host
cpp_standard: [20]
reading_time_minutes: 22
prerequisites:
  - "From another machine to delivery"
related:
  - "From a single file to using a library"
  - "From another machine to delivery"
  - "What is CMake — the two-stage pipeline of a build system generator"
translation:
  source: documents/vol7-engineering/chapter00-engineering-intro/03-from-code-to-delivery.md
  source_hash: f5420dd9c066318df4cb3b307beec2caa5143d8dd6dd3dd10f6f5a6287f1e780
  translated_at: '2026-12-29T06:42:49+00:00'
  engine: anthropic
  token_count: 6420
---

# A C++ Project from Code to Delivery

In the previous two articles we took our greeting program, `greet`, through five steps. Each step brought a new problem, and I usually spent just a sentence on which chapter would cover it. I'll refer to “From a single file to using a library” and “From another machine to delivery” as articles one and two, respectively. Now let's see where each of those problems fits in. Rather than teaching any particular tool, we'll map out what happens between finishing the code and getting it into users' hands.

## From build to release

Let's draw the whole process. Once we've written the code, we build it, debug and profile it, run tests, and check code quality. Continuous integration ties those steps together and runs them automatically before we release the result. The libraries we depend on are inputs to the build. The dotted lines show how version control supports every stage.

```mermaid
flowchart LR
    D["Dependencies"] --> B["Build"]
    B --> C["Debugging and profiling"]
    C --> T["Testing"]
    T --> Q["Code quality"]
    Q --> I["Continuous integration"]
    I --> R["Release"]
    V["Version control"] -.-> B
    V -.-> C
    V -.-> T
    V -.-> Q
    V -.-> I
    V -.-> R
    V -.-> D
```

Let's see how to read the diagram. Libraries come in from "dependencies" on the left, pass through the middle stages, and go out through "release" on the right. Version control, drawn with dotted lines, connects to every stage.

The order matters, and here are two examples. If the build fails, the later stages have nothing to check. If the tests fail, what you release is a version with a known problem in it. So the result of one stage is what the next stage works from.

The whole line isn't something you run once and finish. Change one line of `greet.cpp`, and the build stage notices it changed and rebuilds both source files. If the compiled program's behaviour changed, the test stage tells us. Once the change is confirmed fine, you commit, and continuous integration runs the whole thing again. In a real project, the line turns many times a day, and every stage has to be fast and has to run with a single command.

The place continuous integration occupies in this loop we'll take from Martin Fowler's definition. He defined it in the article "Continuous Integration", first published in 2000, completely rewritten in 2006, with the current revision published on 18 January 2024. The definition in his words is:

> Continuous Integration is a software development practice where each member of a team merges their changes into a codebase together with their colleagues changes at least daily. Each of these integrations is verified by an automated build (including test) to detect integration errors as quickly as possible.

In plain terms, the gist is this: continuous integration is a software development practice where each member of a team merges their changes into the same codebase, along with their colleagues' changes, at least once a day. Each of those merges is verified by an automated build, and the build includes tests, so that integration errors get found as early as possible. Notice two things in the definition. One is "at least daily", and that's about frequency: if one turn of the loop is too slow, once a day isn't achievable. The other is "an automated build (including test)", and that's about who verifies, and the answer is a machine, not a person. Below we start from the build stage.

## Build: from source to a file you can run

Even with just three files, the compile command was getting long. That's where the build stage comes in. Let's put the command in a `Makefile` and let Make, a build tool, read it and keep track of which files to compile and which are out of date. Here's the one in the `04-another-machine/` example directory:

```make
CXX      := g++
CXXFLAGS := -std=c++20 -Wall -Wextra -Iinclude

hello: main.cpp greet.cpp include/greet.h
	$(CXX) $(CXXFLAGS) main.cpp greet.cpp -o $@

.PHONY: clean
clean:
	rm -f hello
```

In `04-another-machine/`, run `make`, then run it again:

```terminal
$ make
g++ -std=c++20 -Wall -Wextra -Iinclude main.cpp greet.cpp -o hello
$ make
make: 'hello' is up to date.
```

Behind these lines of output, three kinds of role are at work, each at its own layer. We'll go from the bottom up.

The one we're most familiar with is the compiler at the bottom: `g++`, `clang++`, and MSVC from Microsoft on Windows. It's the thing that actually reads source, generates object files, and calls the linker. If we pass `-c` to make it stop after compiling, we can see what it produces:

```terminal
$ g++ -Iinclude -c main.cpp
$ g++ -Iinclude -c greet.cpp
$ ls -l main.o greet.o | awk '{print $5, $9}'
30352 greet.o
22160 main.o
```

The middle layer is the build tool, and Make and Ninja are the two common ones. They read a build file someone has written, use the dependency relationships recorded in it to decide which files need recompiling and which can be left alone, and then call the compiler. Above, `make` said `hello` was already up to date; we just saw it, and that was the build tool making a judgement. In the `Makefile`, `hello` lists three dependencies after it; none of the three is newer than `hello`, so it does nothing.

At the top is the build system generator. The one we'll learn in this volume is CMake. While the compiler reads source code, CMake reads a build description, the `CMakeLists.txt` you write, and generates files for the build tool. The CMake manual describes the `cmake` command as the command-line interface to a cross-platform build system generator. The first line of our `Makefile` hardcodes `g++`, so changing compilers means editing the file. That's just the sort of problem a generator solves. The first article in chapter 1, [What is CMake][what-is-cmake], explains what CMake is and why it came about, so we won't repeat that here. That chapter covers builds and CMake and appears as CMake Fundamentals in the site's table of contents. Since this is the first chapter number I've mentioned, note that we start at 0 with the three introductory articles you're reading now. Kitware built CMake in 2000 for the ITK project at the US National Library of Medicine, which needed a cross-platform build environment.

::: details What's the difference between Make and Ninja
Make decides which files to update based on a file's last modification time; that's what the GNU Make manual says. We ran a measurement. The previous build had `您好` compiled into it, so we changed `greet.cpp` back to `你好` and set its modification time to the year 2000:

```terminal
$ sed -i 's/您好，/你好，/' greet.cpp && grep -n '你好' greet.cpp && touch -d '2000-01-01 00:00:00' greet.cpp
4:    const std::string hello = "你好，";

$ ls -l --time-style=long-iso greet.cpp hello | awk '{print $6, $7, $8}'
2000-01-01 00:00 greet.cpp
2026-11-27 22:24 hello

$ make
make: 'hello' is up to date.

$ ./hello
您好，世界！
您好，Dr.
```

The content is already `你好`, but `make` only looks at the time, decides no rebuild is needed, and what runs is still the `您好` compiled in last time. Ninja is different: its manual opens by saying it takes the dependency relationships between files and schedules builds very fast, with speed as the standout goal. Its files aren't meant for people to write by hand; they're generated by tools like CMake, as this tutorial's CMake article says. CMake can generate both, and which one to pick is chapter 1 content.
:::

Why does C++'s build carry these extra layers that other languages don't? What we can point to is stuff that already appeared in article one.

One thing is that compiling and linking are two steps. `main.cpp` and `greet.cpp` are compiled separately and then put together by the linker. Leave out one source file, and the one that complains is the linker:

```terminal
$ g++ -Iinclude main.cpp -o hello
/usr/bin/ld: /tmp/ccCMhnAh.o: in function `main':
main.cpp:(.text+0x4b): undefined reference to `greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)'
collect2: error: ld returned 1 exit status
```

In article one, when the header and the library didn't match, that's what complained too. Object files going stale is something the build tool has to watch for us, and the two halves not matching is the dependency stage's job.

The other thing is still that `Makefile` from above with `g++` hardcoded. The C++ international standard specifies the language and the standard library; it says nothing about the format of build files. Why generators exist and how to use them is chapter 1, Build and CMake, and you can get in from [that chapter's front page][ch00-index].

## Dependencies: where libraries come from, how versions are identified

The dependency stage is about libraries other people wrote. In a real project, the common libraries for logging, for reading and writing config files, and the like are mostly written by others, and where they come from and which version they are is what this stage answers. There are a few common sources; let's take them one at a time.

One is libraries already installed on the system. fmt was like that when we wrote this: headers in `/usr/include/fmt`, the library in `/usr/lib`:

```terminal
$ ls -l /usr/lib/libfmt.so*
lrwxrwxrwx 1 nobody nobody     12 Jun 18 23:51 /usr/lib/libfmt.so -> libfmt.so.12
lrwxrwxrwx 1 nobody nobody     16 Jun 18 23:51 /usr/lib/libfmt.so.12 -> libfmt.so.12.2.0
-rwxr-xr-x 1 nobody nobody 170024 Jun 18 23:51 /usr/lib/libfmt.so.12.2.0
```

The good thing about this source is that it's easy: the library isn't yours to manage, you don't have to care how it got installed, the system handles it.

Another is putting the library's source into the project and compiling it along with the project. In article one we handed `greet.cpp` and `main.cpp` to `g++` together, which is the smallest possible version of doing that.

Another is using a dedicated package manager; Conan and vcpkg are the two common ones, both open-source C++ package managers, with vcpkg maintained by Microsoft. You write down which library and which version you want in the project, and it usually gets the library ready for you.

Whichever source it comes from, a library is two halves: headers for the compiler to see, and the binary for the linker to use. In article one we built a mismatched pair once: the header had gained a two-parameter `greet`, the library was still the old one, compilation passed, and linking reported `undefined reference`. Using `nm` to look at that old library in `greet-new/` that hadn't been redone, there was only the one-parameter `greet` in it:

```terminal
$ nm -C greet-new/libgreet.a | grep greet
greet.o:
0000000000000000 T greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)
```

So one thing the dependency stage has to handle is making both halves of every library come from the same version. Look back at the `nm` output above: there's only one name, `greet`, in it. Who else the library you're using sits on top of is something you have to check when you use it.

::: details Why the two halves have to match, one level deeper
Let's look one level deeper. The declarations in the header and the code in the binary have to agree on the function's name, on how arguments are passed, and on how big the types are; that agreement is called the ABI. What you saw above is the name after `nm -C` restored it; the name in the binary has the parameter types encoded into it, and `-C` translates it back. Without `-C`, `greet` in `main.o` and in the library look like this:

```text
                 U _Z5greetRKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE
0000000000000000 T _Z5greetRKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEE
```

Now look back at the header: there's an extra overload, the binary has no matching name, and the linker can't line them up.
:::

The two halves also travel two separate paths; we ran into that when filling in `-I`, `-L`, and `-l`. The compiler looks in one set of directories for headers, the linker looks in another set for libraries, and the library name `-lgreet` is a separate thing again. In article one we gave `-lgreet` but not `-L`; the linker knew what to look for but not where:

```terminal
$ g++ -I../greet/include main.cpp -lgreet -o app
/usr/bin/ld: cannot find -lgreet: No such file or directory
collect2: error: ld returned 1 exit status

$ g++ -I../greet/include main.cpp -L../greet -lgreet -o app
$ ./app
你好，世界！
```

The binary half comes in two forms. A static library is a group of ordinary object files, as the Program Library HOWTO puts it. A shared library loads when the program starts. The first entry on `app_dyn`'s list is `libgreet.so`. In article two, we copied the executable without that library and the program wouldn't start. Which form we choose affects what we need to ship. We'll come back to that at the release stage.

On identifying versions, let's start from a common scheme, Semantic Versioning. The spec was originally drafted by Tom Preston-Werner, and the current version number is 2.0.0. It writes a version number in three parts: major, minor, and patch. fmt's 12.2.0 on this machine is the three-part shape; the header has `FMT_VERSION` as 120200, the library file is called `libfmt.so.12.2.0`, and programs that link it record `libfmt.so.12` in their list, carrying the major version number.

How packages should be managed, we don't have a standard to go by yet. The C++ standards committee (WG21) has a proposal called C++ Ecosystem IS, intending to write dependencies and package management into the international standard.

Where libraries come from and how versions get decided is chapter 2, Dependencies and Package Management; we'll expand on it there. How to use a library once it's there belongs to the practice-topic articles on config files and logging, which come after continuous integration and don't take a chapter number.

## Debugging and profiling: when the program does the wrong thing, or just runs slow

We reach for a debugger when a program behaves differently from what we expected. In article two we changed `"你好，"` to `"你好 "`, and our check reported the wrong result:

```terminal
$ ./test_greet
greet("世界") 得到 "你好 世界！"，期望 "你好，世界！"
```

It says the result is wrong, not why. To know why, you have to stop the program where things go wrong and look at what each variable holds at that moment. The tool for that is a debugger, `gdb` or `lldb`, and under many IDEs' debug buttons it's the same thing. Breakpoints let the program stop at a given line, stepping moves it one line at a time, and watching a variable shows the value while stopped partway. On the `greet` example, we'd put a breakpoint on the line inside the `greet` function that assembles the string, let the program stop, look at `name`, then look at the assembled result, and the step where it goes wrong shows up. How to use a debugger is chapter 3, Debugging.

::: details Debugging needs a binary compiled with debug information
The debugger can map machine code back to source line numbers and variable names because of the debug information the compiler writes into the executable. The GCC manual says debug information is written into the executable by the compiler according to level. When debugging we usually use an unoptimised build with debug information, and use another build for release; how to switch between the two belongs to chapter 1, Build and CMake.
:::

A debugger needs the program to stop before you can look. Sometimes the program can't stop, or the problem only appears after it's been running for several minutes; then we rely on logging, where the program writes down what it did as it goes, and you go back and read it when something goes wrong. You can also print to the screen with `std::cout`, and what a logging library adds is levels, timestamps, and where the output goes, so the lines around a failure can be picked out of a pile of output. Using a logging library belongs to the practice-topic article on logging.

There's another kind of error you can't see by reading the code with your eyes. It compiles, it even looks like it runs: reading past the end of an array, using memory that's already been freed, uninitialised variables. These belong to memory errors and undefined behaviour, and undefined behaviour means code whose result the standard doesn't specify. A sanitizer is a kind of check built into the compiler: turn it on when compiling, and many of these errors get reported when they happen. Using one belongs to chapter 5, Code Quality.

Profiling is about slowness. The program runs, it's just slow. A profiler measures which functions the program's time goes into, so we know what to change; guessing isn't reliable. The introduction to profiling is in chapter 3, Debugging, with the deeper material in volume six, reachable from [Performance Mindset and Correctness First][vol6-mindset].

## Testing: turning checks into a suite

The `test_greet.cpp` we wrote in article two is already a test. It calls `greet` once, compares the result with the expected value, and exits with status 1 if they differ. That's about as simple as a check on a program's behavior gets. Let's look again at the lines in the middle:

```cpp
    if (got != want) {
        std::cerr << "greet(\"世界\") 得到 \"" << got << "\"，期望 \"" << want << "\"\n";
        return 1;
    }
```

Look at these four lines: it's an assertion, asserting that `got` equals `want`, and if that doesn't hold it prints and exits with 1.

A real project has more than one test, and we have to manage them. A function has several inputs, a class has several states, and together that's dozens or hundreds of checks. Done by hand, one `main` per check, or dozens of `if`s in one `main`, you can't tell which one corresponds to which. What a test framework does is manage them: organise checks into named cases, give each check an assertion, and print a report when it's done showing which passed and which didn't. In a framework those four lines become one line, and failure messages are printed by the framework, without every check writing its own. GoogleTest, Catch2, and doctest are all C++ test frameworks.

Think back to the two runs in article two. When we broke `greet`, the test exited with status 1. When we fixed it, the test printed `greet: ok`. Tests also catch changes that break something that used to work. We call these checks regression tests. If I change the implementation of `greet`, even just to assemble the string differently, I still run the test to check that the same call gives the right result. Chapter 4, Testing, shows how to turn tests into a suite.

On how to layer test cases, there's a widely circulated idea called the test pyramid. Most people learned about it from Mike Cohn's 2009 book "Succeeding with Agile"; that's how Martin Fowler introduced it in a 2012 article, and his summary is: do more unit tests, fewer end-to-end UI tests. We read it as three layers. The bottom is the most numerous, unit tests, checking one function at a time. Above that are tests that check several units together. Above that are tests that run the whole program from start to finish. The higher you go, the fewer there are and the slower they run. `test_greet.cpp` sits at the bottom layer.

Bottom-layer tests run fast, so every commit can afford to run them. Upper-layer tests are slow, so they don't suit every commit. Which layer runs in which turn of the loop is something we'll run into in the testing and CI chapters.

## Code quality: give the machine what the machine can check

Code quality checks maintainability: how much effort it takes a person to read, and how safe it is to change. Whether the program runs is the previous stages' business. The first item is formatting. We ran clang-format on `test_greet.cpp` in three different styles and saved the three results as `f_file.cpp` (using this repo's `.clang-format`), `f_google.cpp`, and `f_gnu.cpp`, then compared the first against the other two, and against the original file as well:

```terminal
$ diff f_file.cpp test_greet.cpp | grep -c '^[<>]'
0
$ diff f_file.cpp f_google.cpp | grep -c '^[<>]'
17
$ diff f_file.cpp f_gnu.cpp | grep -c '^[<>]'
20
```

Against this repo's format it's 0 lines, meaning the file was already formatted with the repo's `.clang-format`. Against Google's style it's 17 lines, against GNU's style 20 lines. The tool for looking at the difference between two versions is Git. Now switch to Google's style and change that same line of logic, and compare with Git; the counts become:

```text
 1 file changed, 9 insertions(+), 8 deletions(-)
```

Look at the numbers: 9 insertions, 8 deletions, when the actual change is still that one line; the real change drowned in the formatting. The good thing about formatting is that a machine can decide it entirely: the tool follows one config file, people no longer have to argue about where braces go or how many spaces to indent, and reviewers don't have to hunt for logic inside formatting.

Then there are compiler warnings. We've seen how quiet the compiler can be. In article two, it said nothing about the unused parameter `factor` until we added `-Wall -Wextra`:

```text
warn.cpp:1:26: warning: unused parameter ‘factor’ [-Wunused-parameter]
```

Compiler warnings are the cheapest layer of checking. One layer up is called static analysis, and clang-tidy is a common one. Its documentation says it's a clang-based C++ checking tool for diagnosing and fixing typical programming errors, such as style issues, interface misuse, and defects that static analysis can deduce. The fmt repo we counted has a `.clang-tidy` right in its root. Formatting, static analysis, and sanitizers are chapter 5, Code Quality.

The part machines can't check depends on people reading it, and that's review. We think of it as another kind of check: one person's change gets read by another before it's merged, and the reader looks for what a machine can't see, whether a name is right, whether there's a simpler way to do it.

## CI and release: let the whole line turn by itself

All the stages above were things one person does on their own computer. Continuous integration moves them to a place every change passes through. Back to Fowler's definition from the start: every merge has to be verified by an automated build, and the build includes tests. The server or service that does this is the CI system.

A run usually goes like this; let's follow one commit through. Someone commits code, the system takes the code, builds it in a clean environment, runs the tests, and notifies the person who committed. If a step fails, the committer has to go deal with it. Kent Beck, known for extreme programming and JUnit, has a line that Fowler quotes in the same article: no one has a task more important than fixing the build. When the build is broken, fixing it is the most urgent work on everyone's hands. How to set up CI is chapter 6, CI and Release.

Chapter 6 also covers releases. In the last step of article two we saw that we need to deliver a set of files: `hello` and the libraries it lists. Here's the list that `hello` keeps:

```terminal
$ readelf -d hello | grep NEEDED
 0x0000000000000001 (NEEDED)             Shared library: [libstdc++.so.6]
 0x0000000000000001 (NEEDED)             Shared library: [libm.so.6]
 0x0000000000000001 (NEEDED)             Shared library: [libgcc_s.so.1]
 0x0000000000000001 (NEEDED)             Shared library: [libc.so.6]
```

The executable doesn't include those libraries. It expects the other machine to have sufficiently recent versions of them. In article two we copied just the executable, and the program wouldn't even start:

```text
./app_dyn: error while loading shared libraries: libgreet.so: cannot open shared object file: No such file or directory
```

At release time, we package those files, make them available to users, and record exactly which versions of which components each release contains. This is also where the trade-off between static and shared libraries comes in. In article two we tried linking some or all of the runtime libraries into the executable. Here's how the sizes compared:

```terminal
$ ls -l hello hello_semi hello_static | awk '{print $5, $9}'
30792 hello
1560272 hello_semi
2524984 hello_static
```

Let's take the two levels separately. `hello_semi`, with only the C++ runtime inside, is over 50 times `hello`; `hello_static`, with everything inside, is around 82 times. Stuff them in, and whether the other machine has these libraries stops mattering. What makes them completely irrelevant is `hello_static`; `hello_semi`'s list still has `libm`, `libc`, and the loader itself.

Reproducible builds set a higher bar than “it builds the same way for everyone.” We touched on the definition at the end of article two. Here's how reproducible-builds.org puts it:

> A build is reproducible if given the same source code, build environment and build instructions, any party can recreate bit-by-bit identical copies of all specified artifacts.

In other words, anyone with the same source code, build environment, and build instructions can recreate every specified artifact bit for bit. The `Makefile` we wrote earlier makes sure everyone runs the same command. To get identical files on different machines, we still need to account for the build environment. The same source can produce different bytes in different environments, with timestamps the biggest source of variation. Once we've addressed that, someone else with the same source, environment, and instructions can reproduce the files bit for bit.

## The things running underneath

The dotted lines connect version control to every stage. Take it away and the process breaks down. Without a shared codebase, CI has nothing to build. Without a record of each change, there's nothing to review. We couldn't even see the single insertion and single deletion that showed up when we changed one line in article two. In article one I left it at this: Git tracks the source, and we keep build artifacts out of the repository.

There are a few other things that, like version control, every stage depends on. Let's go through them one by one.

- Reproducible builds let what you release be made again by someone else the same way.
- Automation lets checks like tests and static analysis run with one command, which is what gives CI something to call.
- Documentation puts how to install dependencies, how to run the build, and where the tests are into the repo, so someone else can follow it too.

Look back at the diagram. None of these three produces the output of any particular stage. Leave one out and the pipeline won't immediately report an error. But sooner or later someone will find they're remembering things for the machine, just what we've been trying to put a stop to since the first step of this introduction.

## How to read this volume

This volume runs from chapter 0 to chapter 6. Chapter 0 consists of the three introductory articles you're reading now. Chapter 1 covers builds and CMake, chapter 2 covers dependencies and package management, and chapters 3 and 4 cover debugging and testing, respectively. Chapter 5 deals with code quality, including formatting, static analysis, and sanitizers. Chapter 6 covers continuous integration and release. We then put these techniques to work with real libraries in two unnumbered sections on configuration files and logging. The chapters don't map one-to-one to the stages in our diagram. CI and release share chapter 6, profiling starts in chapter 3 and continues in depth in Volume 6, and the hands-on topics don't appear in the diagram.

Three paths, depending on where you're coming from:

- Readers going straight through: follow the sidebar order. Once you've read the earlier articles in each chapter you can move to the next; the ones marked advanced can wait until you hit a problem, and the detailed list is on the [volume 7 front page][vol7-index].
- Readers with engineering experience: fill gaps by problem. Whichever stage is rough, go to that chapter; there's no need to read from the start.
- Readers heading to volume 8 for embedded work: besides going straight through, read the two advanced articles in chapter 1, cross-compilation and toolchain files, and linker in practice; you'll need them in volume 8.

This volume answers what the tools are, how to use them, and what problem they solve. If you want to take these tools and build a complete project from scratch, go to the sister repo engineering_cpp: <https://github.com/Awesome-Embedded-Learning-Studio/engineering_cpp>.

The examples in this volume are written against C++20. The output you saw in the two articles was produced on this setup:

| Tool | Version |
| --- | --- |
| Operating system | Linux 6.18.33.2-microsoft-standard-WSL2, x86_64 |
| GCC | 16.2.1 |
| Clang | 23.1.3 |
| GNU Make | 4.4.1 |
| clang-format | 23.1.3 |
| GNU ld | 2.47 |
| CMake | 4.4.4 |
| fmt | 12.2.0 |

The examples are all under `code/examples/vol7/`, so you can run them as you read. Chapter 1, Build and CMake, starts at [What Is CMake][what-is-cmake].

## References

- [Martin Fowler, Continuous Integration][fowler-ci], the source of the continuous integration definition and of Kent Beck's line.
- [Wikipedia, Kent Beck][kent-beck], known for extreme programming and JUnit.
- [CMake manual, cmake(1)][cmake-manual], CMake is the command-line entry point to a cross-platform build system generator.
- [CMake's official history page][cmake-history], CMake was made in 2000 for the ITK project.
- [GNU Make manual][make-manual], Make decides which files to update based on their last modification time.
- [Ninja manual][ninja-manual], Ninja takes the dependency relationships between files, and its standout goal is speed.
- [Program Library HOWTO][program-library-howto], what static libraries and shared libraries each are.
- [vcpkg's README][vcpkg-readme] and [Conan's README][conan-readme], the positioning of the two C++ package managers.
- [Catch2's README][catch2-readme], [the clang-tidy docs][clang-tidy-doc], [the clang-format docs][clang-format-doc], the positioning of the test framework and the two checking tools.
- [semver.org, Semantic Versioning 2.0.0][semver].
- [Martin Fowler, Test Pyramid][fowler-pyramid], 1 May 2012.
- [reproducible-builds.org, the definition of reproducible builds][repro-def], and [the page on timestamps][repro-timestamps].
- [GNU binutils manual, nm][binutils-nm], what `nm` lists is the symbols in an object file.
- [WG21 P2656, C++ Ecosystem IS][p2656].
- [engineering_cpp][engineering-cpp], the sister repo.

[what-is-cmake]: ../chapter01-cmake-fundamentals/01-what-is-cmake.md
[ch00-index]: ../chapter01-cmake-fundamentals/index.md
[vol6-mindset]: ../../vol6-performance/ch00-performance-mindset/index.md
[vol7-index]: ../index.md
[fowler-ci]: https://martinfowler.com/articles/continuousIntegration.html
[kent-beck]: https://en.wikipedia.org/wiki/Kent_Beck
[cmake-manual]: https://cmake.org/cmake/help/latest/manual/cmake.1.html
[cmake-history]: https://cmake.org/history/
[make-manual]: https://www.gnu.org/software/make/manual/make.html
[ninja-manual]: https://ninja-build.org/manual.html
[program-library-howto]: https://tldp.org/HOWTO/Program-Library-HOWTO/static-libraries.html
[vcpkg-readme]: https://github.com/microsoft/vcpkg
[conan-readme]: https://github.com/conan-io/conan
[catch2-readme]: https://github.com/catchorg/Catch2
[clang-tidy-doc]: https://clang.llvm.org/extra/clang-tidy/
[clang-format-doc]: https://clang.llvm.org/docs/ClangFormat.html
[semver]: https://semver.org/
[fowler-pyramid]: https://martinfowler.com/bliki/TestPyramid.html
[repro-def]: https://reproducible-builds.org/docs/definition/
[repro-timestamps]: https://reproducible-builds.org/docs/timestamps/
[binutils-nm]: https://sourceware.org/binutils/docs/binutils/nm.html
[p2656]: https://wg21.link/P2656
[engineering-cpp]: https://github.com/Awesome-Embedded-Learning-Studio/engineering_cpp
