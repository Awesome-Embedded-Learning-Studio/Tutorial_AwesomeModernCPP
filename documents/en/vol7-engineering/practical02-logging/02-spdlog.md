---
title: "Getting started with spdlog"
description: "Bring spdlog into the greet project: FetchContent adds the library, a stderr logger comes next, set_level switches levels from an argument, set_pattern sets the format, we look at the real output of one config at the debug and warn levels, and we see where the filtering happens"
chapter: 7
order: 2
tags:
  - host
  - cpp-modern
  - intermediate
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 16
prerequisites:
  - "Reading it in: reading config with yaml-cpp"
  - "What logging solves"
related:
  - "What logging solves"
  - "Where the logs go"
translation:
  source: documents/vol7-engineering/practical02-logging/02-spdlog.md
  source_hash: 16841270e26ec02cdcc205e4263eee69030f3006c17e226ed7578dd34d2a8f75
  translated_at: '2026-12-20T14:41:26+00:00'
  engine: deepseek-flash
  token_count: 3400
---

# Getting started with spdlog

The previous article, [What logging solves](01-why-logging.md), covered what logs are for: things the program wants to tell you while it runs go to the log, and normal output keeps only the results the program is supposed to produce. This article puts that into greet, with spdlog as the logging library and the same yaml-cpp config as last time. Follow along and type it in, and you'll see the debug level report the config-reading step as well, the warn level filter it out, and an error show up at both levels.

## Bringing spdlog into the project

spdlog is a C++ logging library. Its README says what it is in one line, Fast C++ logging library<RefLink :id="1" preview="spdlog README, Fast C++ logging library" />. We use v1.17.0, released on January 4, 2026<RefLink :id="2" preview="spdlog v1.17.0, GitHub releases, 2026-01-04" />. It ships with a copy of {fmt}, and the `{}` formatting in the log message is handed to it.

Open `CMakeLists.txt` in the [companion project](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/examples/vol7/practice-logging/02-spdlog), and you'll see that we've kept `FetchContent` from [Reading it in: reading config with yaml-cpp](../practical01-bootstrap-with-config-file/02-read-config-with-yaml-cpp.md) and added spdlog after yaml-cpp:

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

FetchContent_Declare(
    spdlog
    GIT_REPOSITORY https://github.com/gabime/spdlog.git
    GIT_TAG v1.17.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(spdlog)

add_executable(greet main.cpp)
target_compile_features(greet PRIVATE cxx_std_20)
target_link_libraries(greet PRIVATE yaml-cpp::yaml-cpp spdlog::spdlog)
```

Each library takes one `FetchContent_Declare` plus `FetchContent_MakeAvailable` block. Line them up and the code is identical; only the name, address, and version number change. `target_link_libraries` gains one more entry, `spdlog::spdlog`, the target name spdlog defines for itself. Link against it and the header path and library file come along.

We build inside the example directory, with two commands:

```terminal
$ cmake -S . -B build
$ cmake --build build
```

## Creating a logger and getting to know levels

The whole of the example's main.cpp is here; let's read it from top to bottom:

```cpp
#include <spdlog/sinks/stdout_sinks.h>
#include <spdlog/spdlog.h>

#include <yaml-cpp/yaml.h>

#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "用法：greet <名字> <日志级别>\n"
                  << "日志级别只认 debug 和 warn\n";
        return 1;
    }
    const std::string name = argv[1];
    const std::string level_arg = argv[2];

    auto logger = spdlog::stderr_logger_mt("greet");
    logger->set_pattern("[%l] %v");

    if (level_arg == "debug") {
        logger->set_level(spdlog::level::debug);
    } else if (level_arg == "warn") {
        logger->set_level(spdlog::level::warn);
    } else {
        std::cerr << "不认识的日志级别：" << level_arg << "\n";
        return 1;
    }

    logger->debug("正在读配置 greet.yaml");

    YAML::Node config;
    std::string greeting;
    int repeat = 1;
    try {
        config = YAML::LoadFile("greet.yaml");
        if (!config["greeting"] || !config["greeting"].IsScalar()) {
            logger->error("greet.yaml: 缺少必填项 greeting");
            return 1;
        }
        greeting = config["greeting"].as<std::string>();
        if (config["repeat"]) {
            repeat = config["repeat"].as<int>();
        }
        if (greeting.empty()) {
            logger->error("greet.yaml: greeting 不能为空");
            return 1;
        }
        if (repeat < 1 || repeat > 10) {
            logger->error("greet.yaml: repeat 要在 1 到 10 之间");
            return 1;
        }

        for (int i = 0; i < repeat; ++i) {
            std::cout << greeting << "，" << name << "！\n";
        }
    } catch (const YAML::Exception& e) {
        logger->error("读 greet.yaml 失败：{}", e.what());
        return 1;
    }

    return 0;
}
```

We call `spdlog::stderr_logger_mt("greet")` to create a logger named `greet`<RefLink :id="3" preview="the stderr_logger_mt declaration in stdout_sinks.h" />. The `stderr` in the name means standard error, and `mt` means it can be used from multiple threads.

A logger holds a sink. A sink is the object that actually writes the log to its destination: a console is one kind, a file is another. greet uses the console sink that `stderr_logger_mt` picks for us, and its only destination is standard error.

We wrap the file read and the value lookups in the same try block. greeting has to be a non-empty scalar; if the key is absent, or the value is written as a sequence or mapping, we report it as a missing required field and exit 1. If `repeat` isn't written, we run once; if it is, we read it as an int. Give it a non-number like "twice" and yaml-cpp throws at `as<int>()`; `catch` picks it up and reports a read failure, with line and column numbers. The values we get still have to pass greet's own two checks: greeting can't be an empty string, and repeat has to be between 1 and 10. Values that go past that also exit 1, with the message coming from `logger->error`.

`logger->debug(...)` and `logger->error(...)` are the two calls that hand messages to the logger. The levels are listed in order in the source's `common.h`; from lowest to highest the enum values are trace, debug, info, warn, err, critical, plus an off that turns everything off<RefLink :id="4" preview="spdlog v1.17.0, common.h, the level enum and level names" />. The same source file also defines the level names right beside them: the enum is called `warn` and prints as `warning`, and the enum is called `err` and prints as `error`. Every message carries a level, and a logger carries a threshold of its own. `set_level` sets that threshold; messages below it never reach the output. The transcripts later on all rely on this filtering.

When you pass `debug` or `warn` on the command line, the program passes the matching enum value to `set_level`. Note that both runs execute `logger->debug("正在读配置 greet.yaml")`; what changes is the logger's minimum level.

::: tip The compile-time switch only covers macros
In the source, the `SPDLOG_ACTIVE_LEVEL` switch works with macros such as `SPDLOG_DEBUG` to trim code at compile time: when the level is too low, the macro expands to an empty statement<RefLink :id="6" preview="spdlog v1.17.0, spdlog.h, the SPDLOG_DEBUG macro and SPDLOG_ACTIVE_LEVEL" />. `logger->debug()` is an ordinary member function, so keep in mind that macro trimming doesn't apply to it. It's present in every build, and whether it goes out is up to `set_level` at runtime. All of greet's levels are decided at runtime.
:::

## Setting a format

`logger->set_pattern("[%l] %v")` controls what the log looks like. The recommended way to change the format is a pattern string, which the source handles in `pattern_formatter-inl.h`<RefLink :id="5" preview="spdlog v1.17.0, pattern_formatter-inl.h, %l, %v, and the default format" />. A pattern is ordinary characters mixed with placeholders that start with `%`. Count them: there are two here. `%l` is replaced by the message's level name, and `%v` by the message body. The square brackets print as they are.

To add a timestamp to the log, try `[%Y-%m-%d %H:%M:%S.%e] [%l] %v`, where `%e` stands for milliseconds. We left the time out of the example so the lines are easy to compare.

## The same input, two levels

The example directory holds two configs. greet.yaml has just one line, `repeat: 2`, and is missing the required greeting, so it's a bad config. good.yaml adds `greeting: 你好` and is a good one. We cross the two configs with the two levels, run four combinations, and paste the output word for word below:

First, we run the bad config at the debug level:

```terminal
$ ./build/greet 小明 debug
[debug] 正在读配置 greet.yaml
[error] greet.yaml: 缺少必填项 greeting
$ echo $?
1
```

Second, keeping the bad config, we switch to the warn level:

```terminal
$ ./build/greet 小明 warn
[error] greet.yaml: 缺少必填项 greeting
$ echo $?
1
```

Third, we fix the config with `cp good.yaml greet.yaml` and run again at the debug level:

```terminal
$ cp good.yaml greet.yaml
$ ./build/greet 小明 debug
[debug] 正在读配置 greet.yaml
你好，小明！
你好，小明！
```

Fourth, we switch the fixed config to the warn level and run it once more:

```terminal
$ ./build/greet 小明 warn
你好，小明！
你好，小明！
```

The difference is all in the debug line, so let's go through the four runs. The first and second use the same bad config and the same `logger->error` call, so their error lines match character for character and both exit codes are 1. At the debug level there's one extra line up front, `[debug] 正在读配置 greet.yaml`; at the warn level it's gone. The message's level is debug, the logger's threshold is warn, and warn is higher than debug, so the logger stops the message there, without even formatting it. Error is above warn and goes out as usual.

The two greeting lines are printed by `std::cout` to standard output and have nothing to do with logging, so both levels print two of them. Add `2>/dev/null` after the command and the debug and error lines all disappear while the greetings still print: standard output delivers the results, standard error delivers the logs, and a redirect keeps the two apart.

<LoggingLab mode="dispatch" />

In the panel we've added one more target, a file. At the start, the message and the logger are both at `debug`; the file receives it, and the console requires at least `warn`, so it doesn't show. Turn the logger up to `warn` and neither destination gets this `debug` line anymore. Keep the thresholds where they are and change the message to `error`, and both sides will write it.

::: warning Relative paths are looked up from the working directory
`"greet.yaml"` has no directory in it, so the program looks for it relative to the working directory. Run from the example directory and the file is right there beside you. Run from another directory and you have to take the config file with you, or change the path to an absolute path.
:::

## Where the logs go

greet's logs have only one destination, one sink. When you want logs going to a terminal and a file at the same time, or a separate threshold for the file, you have to work the sinks yourself and let the logger carry several targets that each go their own way. The next article, [Where the logs go](03-sinks.md), covers that.

## References

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Gabi Melman"
    title="spdlog: Fast C++ logging library"
    publisher="GitHub"
    chapter="README"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/README.md"
  />
  <ReferenceItem
    :id="2"
    author="Gabi Melman"
    title="Release v1.17.0"
    publisher="GitHub Releases"
    :year="2026"
    chapter="Released 2026-01-04"
    url="https://github.com/gabime/spdlog/releases/tag/v1.17.0"
  />
  <ReferenceItem
    :id="3"
    author="Gabi Melman"
    title="spdlog v1.17.0 source"
    publisher="GitHub"
    chapter="include/spdlog/sinks/stdout_sinks.h, stderr_logger_mt and the mt and st suffixes"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/sinks/stdout_sinks.h"
  />
  <ReferenceItem
    :id="4"
    author="Gabi Melman"
    title="spdlog v1.17.0 source"
    publisher="GitHub"
    chapter="include/spdlog/common.h, the level enum and SPDLOG_LEVEL_NAME level names"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/common.h"
  />
  <ReferenceItem
    :id="5"
    author="Gabi Melman"
    title="spdlog v1.17.0 source"
    publisher="GitHub"
    chapter="include/spdlog/pattern_formatter-inl.h, the %l and %v placeholders and the default format %+"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/pattern_formatter-inl.h"
  />
  <ReferenceItem
    :id="6"
    author="Gabi Melman"
    title="spdlog v1.17.0 source"
    publisher="GitHub"
    chapter="include/spdlog/spdlog.h, the SPDLOG_DEBUG macro and the SPDLOG_ACTIVE_LEVEL compile-time switch"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/spdlog.h"
  />
</ReferenceCard>
