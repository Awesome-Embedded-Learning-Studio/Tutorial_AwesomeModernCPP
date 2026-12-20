---
title: "What logging solves"
description: "std::cerr can already report errors, so why do we still need logging? We run greet through four rounds with cerr: what gets printed doesn't survive, the format is assembled by hand, the switch depends on rebuilding, and progress is mixed in with errors. Every rough edge corresponds to something a logging library does for you"
chapter: 7
order: 1
tags:
  - host
  - cpp-modern
  - intermediate
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 18
prerequisites:
  - "Matching your own struct"
related:
  - "Matching your own struct"
  - "Getting started with spdlog"
translation:
  source: documents/vol7-engineering/practical02-logging/01-why-logging.md
  source_hash: 2563c51b156f2e271db032adf69d9284874bc54902cd20569411d24ecace2618
  translated_at: '2026-12-20T14:42:13+00:00'
  engine: deepseek-flash
  token_count: 4000
---

# What logging solves

## cerr can already report errors, so what is still missing

A classic question we often hear: hey, CharlieChen114514, don't we already have IOStream? Why do we need logging?

Okay, back to it. We put the `greet` from the previous project into a scheduled task that greets Xiaoming in the early hours of every day. In the morning we open the task record: yesterday it still had two lines of greeting, today only one line is left:

```text
greet exited with status 1
```

What is this supposed to mean? Jeez, this is a background task. If `std::cout` or `std::cerr` isn't redirected, you will never know what happened.

So why do we still need to give logging its own article?

## Round one: the text on screen is gone the next day

Let's run `greet` and see. Open `main.cpp` in the [companion project](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/examples/vol7/practice-logging/01-why-logging). The build follows the config-file example, pulling in yaml-cpp with CMake's `FetchContent`<RefLink :id="2" preview="yaml-cpp's CMake usage" />. In the example directory, run:

```terminal
$ cmake -S . -B build
$ cmake --build build
```

The `greet.yaml` in the example directory deliberately keeps only one line, `repeat: 2`, and leaves out `greeting`. Let's run it:

```terminal
$ ./build/greet 小明
[error] greet.yaml: 缺少必填项 greeting
$ echo $?
1
```

There's one line of error on screen, and the exit code is 1. For a manual run in a terminal, that's already enough. `cerr` has `unitbuf` on by default, so it requests a flush after every write<RefLink :id="1" preview="std::cerr defaults to unitbuf" />; the error therefore doesn't get stuck in the buffer waiting for the program to end before it comes out. It does this very well; below we won't speak badly of it, only about what it can't cover.

But a scheduled task doesn't run with you sitting in front of the screen. The task starts at three in the morning, the error goes to a terminal nobody is watching, and when the task ends those lines go with it. The next morning, all you can look up is the single line `greet exited with status 1` in the task record.

You've probably already thought of a way: have the script save standard error. One `2>` in Bash is enough:

```terminal
$ ./build/greet 小明 2> err.txt
$ echo $?
1
$ cat err.txt
[error] greet.yaml: 缺少必填项 greeting
```

All right, the text is saved. Round one gets past `cerr` with a redirect.

But notice what you just did: outside `greet`, you had the shell open a file for it and route the output there. The program itself knows nothing about this; it only knows to write to standard error. The file's name, where it goes, and when it is big enough to be cleared are all up to the script. This is fine when `greet` has only one caller. If a colleague starts it some other way and forgets the `2>`, the text is gone again.

## Round two: every line has to be assembled by hand

The text is saved. Let's look at it a bit more closely.

The error now reads `[error] greet.yaml: 缺少必填项 greeting`. You can find a matching line in `main.cpp` for the square brackets, the file name, and the colon:

```cpp
std::cerr << "[error] greet.yaml: 缺少必填项 greeting\n";
```

We wrote it that way on purpose. In the previous article, `greet` reported only the words `greeting 不能为空`. With that line alone, you had to go back to the source to know which file to open. So we added the file name, and also `[error]` to mark it as an error.

But that format is assembled by hand. Count the `std::cerr` calls in `main.cpp`: one for usage, one for reading, one for a missing required field, one for the value of `greeting`, one for the `repeat` range, one for the greeting count, and one in the `catch`. Seven places, and at every one you have to write `"[error] "` or `"[info] "` yourself, remember to add the newline yourself, and remember to get the file name right yourself. One day you want to put a timestamp at the start of every line, and all seven have to change. One day a new colleague writes `[Error]` at an eighth spot, and the capitalization is different from the first seven.

Now for the content. In the `catch`, we wrote:

```cpp
std::cerr << "[error] greet.yaml: " << e.what() << "\n";
```

`e.what()` is the exception text yaml-cpp gives us, and it includes line and column numbers, which is great. But the other errors don't have line or column numbers. For `repeat 要在 1 到 10 之间`, you have to search the file yourself to find which line `repeat` is on. In the same program, some errors include a position and some don't, all depending on whether the person who wrote that line remembered at the time.

That's the second rough edge: what each message looks like depends on every piece of code writing it out all over again.

## Round three: wanting a closer look means rebuilding

By now `greet`'s error messages can be saved to a file, and the format is consistent. You put the task back on schedule. A few days later, Xiaoming says the greeting is wrong: what gets printed is the line from the old config. You want to see what `greet` actually read.

The program doesn't say what it read. You can only add a line:

```cpp
std::cerr << "[info] greeting = " << greeting << "\n";
```

Then rebuild and run again. Once you see the output, comment that line out again and rebuild again. This is where the `--verbose` switch in this article's companion project comes from:

```cpp
bool verbose = false;
// ...
if (std::strcmp(argv[i], "--verbose") == 0) {
    verbose = true;
}
// ...
if (verbose) {
    std::cerr << "[info] 正在读取 greet.yaml\n";
}
```

We've wrapped all three progress messages in `if (verbose)`. Run once with `--verbose`:

```terminal
$ cp good.yaml greet.yaml
$ ./build/greet 小明 --verbose
[info] 正在读取 greet.yaml
[info] greeting = 你好
你好，小明！
你好，小明！
[info] 一共问候了 2 次
```

You can see what it read, and the problem is quickly pinned down.

But think back to how this switch came about. You hand-wrote it in the code: one `bool`, one `strcmp`, three `if`s. Without writing these, every time you add a line of progress information you have to comment it out and rebuild by hand. And this switch has only two positions, on and off. If you want to see "reading the file" but not "how many greetings ran", both are wrapped in the same `bool`, and you can't turn one off by itself.

Take it one step further. Your program grows to twenty functions, and you want to note each entry and exit. Every `if (verbose)` is typed by you, and every switch covers only one program. This is still a small project, and you are already having trouble keeping up with it.

## Round four: progress and errors go into the same file

`--verbose` is convenient while it's on, but you can't leave it on every day for a scheduled task. You turn it off, the task runs for a week, and `err.txt` has collected seven days of errors. You open it and see:

```text
[error] greet.yaml: 缺少必填项 greeting
[error] greet.yaml: repeat 要在 1 到 10 之间
[error] greet.yaml: yaml-cpp: error at line 2, column 9: bad conversion
...
```

All `[error]`. To find out what actually happened on Tuesday, you can only read line by line.

What if `--verbose` is on? Let's connect both streams to the same file and try:

```terminal
$ printf 'repeat: 2\n' > greet.yaml
$ ./build/greet 小明 --verbose > run.log 2>&1
$ echo $?
1
$ cat run.log
[info] 正在读取 greet.yaml
[error] greet.yaml: 缺少必填项 greeting
```

The bad config is fine this time; there is only a single `[info]` line. We fix the config, run it again, then run it two hundred times in a row:

```terminal
$ cp good.yaml greet.yaml
$ ./build/greet 小明 --verbose > run.log 2>&1
$ for i in $(seq 200); do ./build/greet 小明 --verbose >> run.log 2>&1; done
$ wc -l run.log
1005 run.log
$ grep -c '\[error\]' run.log
0
$ grep -c '\[info\]' run.log
603
```

One thousand and five lines, over six hundred of them progress information, and not a single error. If you want to find one error in there, `grep` can pick out the `[error]` lines, because we wrote the prefix well. But after `grep` picks them out, then what? You get a lonely `[error] greet.yaml: 缺少必填项 greeting`. Where are the `[info]` lines before and after it, and which run was it from? You still have to go back and look.

We tried keeping them in two separate files. With `2> err.txt 1> out.txt`, standard error goes to one file and standard output to the other. The greetings are separated, but `[info]` and `[error]` both go to standard error, so they stay in the same file. `cerr` has only one stream, and it can't tell "this is progress" from "this is an error".

That's the fourth rough edge. You can use `grep` to pick through it after the fact, and `--verbose` to turn all of it on or off beforehand, but there's no way to say "I want the progress information, but not mixed in with errors, and ideally each going to its own file".

## Four rough edges, each answered by one logging-library feature

You can see how awkward it is without a logging library! Sure, with what the standard library gives us we can report errors in the end, save them to a file with the shell, unify the format by hand, and control what is shown with a hand-written switch. By round four, every step has you write code and maintain the convention yourself. But is it convenient? **It isn't convenient. Recording what a program does is what we call logging**. What we need is a logging library.

For saving to a file, a logging library has sinks. Console, file, and rotating file sinks that roll over by size are all ready-made, managed by the program itself, so the caller doesn't have to remember to add `2>`.

For the format, a logging library has a pattern. You write `[%l] %v` once: the library fills in the level `%l` and the message `%v`, so every message automatically looks the same. To add a timestamp, you change one place.

For the switch, a logging library has levels. Every message carries its own level in the code; whether it is `info` or `debug` is set when you write the code, and up to which level to show is set at runtime. You don't have to hand-write a `bool verbose` for each program, and you certainly don't have to rebuild for one line of progress information.

For routing, it's sinks and levels again. One console sink accepts only `warn` and above, one file sink accepts everything from `debug` up, and the same logger sends to both. Progress and errors naturally part ways, without changing the program.

We'll use a small panel to simulate that last part. From lowest to highest, `trace`, `debug`, `info`, `warn`, `error`, `critical`: every message carries a level, and you adjust the minimum level to see which stay:

<LoggingLab mode="levels" />

Set the minimum level to `error`, and the first four lines are all marked as filtered. Set it to `debug`, and only `trace` is below the threshold. `off` means everything is off. This is the switch a logging library gives you; no rebuild and no commenting out code.

## Mapping it back to greet

Let's look at the code from all four rounds side by side. Here is `main.cpp` in full:

```cpp
#include <yaml-cpp/yaml.h>

#include <cstring>
#include <iostream>
#include <string>

// Continuing the series: greet reads a greeting from greet.yaml and greets the name on the command line repeat times.
// This article uses only std::cerr; the rough edges of going without a logging library stay in the code for the reader to see:
// The level and source are put together by hand with <<, progress messages depend on the --verbose switch, and the format is written out at every site.

int main(int argc, char* argv[]) {
    bool verbose = false;
    const char* name = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--verbose") == 0) {
            verbose = true;
        } else {
            name = argv[i];
        }
    }
    if (name == nullptr) {
        std::cerr << "用法：greet <名字> [--verbose]\n";
        return 1;
    }

    try {
        if (verbose) {
            std::cerr << "[info] 正在读取 greet.yaml\n";
        }
        const YAML::Node config = YAML::LoadFile("greet.yaml");
        // greeting must be a non-empty scalar: a missing key, a null value (YAML null), and an empty string all count as a missing required field,
        // Without this check, a blank `greeting:` would be read by as<std::string> as the literal "null".
        const YAML::Node& greetingNode = config["greeting"];
        // The condition short-circuits from left to right: IsDefined catches a missing key, IsScalar rules out a null value,
        // and only if all pass do we convert to a string and check for an empty one.
        if (!greetingNode.IsDefined() || !greetingNode.IsScalar() ||
            greetingNode.as<std::string>().empty()) {
            std::cerr << "[error] greet.yaml: 缺少必填项 greeting\n";
            return 1;
        }

        const std::string greeting = greetingNode.as<std::string>();
        if (verbose) {
            std::cerr << "[info] greeting = " << greeting << "\n";
        }
        const int repeat = config["repeat"] ? config["repeat"].as<int>() : 1;
        if (repeat < 1 || repeat > 10) {
            std::cerr << "[error] greet.yaml: repeat 要在 1 到 10 之间\n";
            return 1;
        }
        for (int i = 0; i < repeat; ++i) {
            std::cout << greeting << "，" << name << "！\n";
        }
        if (verbose) {
            std::cerr << "[info] 一共问候了 " << repeat << " 次\n";
        }
    } catch (const YAML::Exception& e) {
        std::cerr << "[error] greet.yaml: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
```

Count the `std::cerr` calls again. Seven places: three wrapped in `if (verbose)`, four for errors and usage. Every prefix is hand-written, and every `if` is hand-written. And this is still `greet`, a program only a few dozen lines long.

We covered the checks after `greetingNode` in the previous article. If `greeting` is not found, `IsDefined()` returns false. If the key is there and the value is YAML's null, `IsScalar()` rules it out. An empty string is still a scalar, so convert it to a string and check it again with `empty()`.

For the remaining bad configs, run them yourself and you'll see:

```terminal
$ printf 'greeting: 你好\nrepeat: 两次\n' > greet.yaml
$ ./build/greet 小明
[error] greet.yaml: yaml-cpp: error at line 2, column 9: bad conversion
$ echo $?
1
$ printf 'greeting: 你好\nrepeat: 99\n' > greet.yaml
$ ./build/greet 小明
[error] greet.yaml: repeat 要在 1 到 10 之间
$ echo $?
1
```

Both errors carry the `[error]` prefix, in the same format. Did you notice that the first has line and column numbers and the second doesn't? That's not an oversight on our part: `e.what()` happens to contain them, while the `repeat` range message is a sentence we put together ourselves. In one program, even the level of detail in errors is inconsistent. That's what round two was about.

## Handing over the manual work

After four rounds, `cerr` can always get through if you write a few more lines of code. Saving to a file relies on the shell, a consistent format on hand assembly, the switch on a `bool`, and routing on `grep`. Each one works, and each one needs you to look after it yourself.

In [Getting started with spdlog](02-spdlog.md), we replace these seven `std::cerr` calls in `greet` with calls to spdlog. You'll see how the level, format, and switch move from your code into the library, and `greet`'s `main.cpp` ends up shorter than it is now.

## References

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference community"
    title="std::cerr"
    publisher="cppreference.com"
    chapter="Object definition and the unitbuf flag"
    url="https://en.cppreference.com/w/cpp/io/cerr"
  />
  <ReferenceItem
    :id="2"
    author="Jesse Beder"
    title="yaml-cpp README"
    publisher="GitHub"
    chapter="Official FetchContent wiring"
    url="https://github.com/jbeder/yaml-cpp/blob/yaml-cpp-0.9.0/README.md"
  />
</ReferenceCard>
