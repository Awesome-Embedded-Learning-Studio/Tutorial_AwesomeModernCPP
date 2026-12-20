---
title: "Where the logs go"
description: "Give greet its own sinks: stderr and a basic file sink, each with its own level threshold, so one run shows only error on the terminal while the file keeps everything from debug to info, then add size-based rotation with a rotating file sink and let a 48-byte experiment show the difference between exactly full and about to overflow"
chapter: 7
order: 3
tags:
  - host
  - cpp-modern
  - intermediate
  - 进阶
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 16
prerequisites:
  - "Getting started with spdlog"
  - "What logging solves"
related:
  - "Getting started with spdlog"
  - "Speeding it up"
translation:
  source: documents/vol7-engineering/practical02-logging/03-sinks.md
  source_hash: 398e30eca00216c28f7863055d54d1054d1dcfb4d27b28a62f22bb3eab9a4cc6
  translated_at: '2026-12-20T14:42:48+00:00'
  engine: deepseek-flash
  token_count: 3900
---

# Where the logs go

In [Getting started with spdlog](02-spdlog.md), you set the logger to `warn`, and only errors were left on the terminal. Then someone asks which file the program read before the error, and we discover that the `debug` line naming that file is gone too. Can the terminal report only errors while the file keeps the record of reading the config?

## A sink is an output destination

We give the logger two objects that handle output, that is, two sinks. One writes to the standard error stream and the other to a file. Both implement the `sink` interface<RefLink :id="1" preview="log, flush, and set_level in sink.h" />, and each has its own minimum level. The logger goes through the list and checks `should_log` for each one; only when a message reaches a destination's minimum level does it call that sink's `log`<RefLink :id="2" preview="the level comparison in sink-inl.h" /><RefLink :id="3" preview="the sink list in logger.h" />.

We keep the last article's `CMakeLists.txt` in the [two-destination example](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/examples/vol7/practice-logging/03-sinks) and change only `main.cpp`.

## Giving greet two destinations

Here is the whole of main.cpp; let's read it from top to bottom:

```cpp
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_sinks.h>
#include <spdlog/spdlog.h>

#include <yaml-cpp/yaml.h>

#include <iostream>
#include <memory>
#include <string>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "用法：greet <名字>\n"
                  << "      greet --rotate\n";
        return 1;
    }
    const std::string arg = argv[1];

    if (arg == "--rotate") {
        auto sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
            "greet.log", 48, 2);
        spdlog::logger logger("rotate", sink);
        logger.set_pattern("%v");
        for (int i = 1; i <= 10; ++i) {
            char round = static_cast<char>('A' + (i - 1));
            logger.info("msg {:03d} round {}", i, round);
        }
        return 0;
    }

    const std::string name = arg;

    auto stderr_sink = std::make_shared<spdlog::sinks::stderr_sink_mt>();
    stderr_sink->set_level(spdlog::level::warn);

    auto file_sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(
        "greet.log", true);
    file_sink->set_level(spdlog::level::debug);

    spdlog::logger logger("greet", {stderr_sink, file_sink});
    logger.set_level(spdlog::level::debug);
    logger.set_pattern("[%l] %v");

    logger.debug("正在读配置 greet.yaml");

    YAML::Node config;
    std::string greeting;
    int repeat = 1;
    try {
        config = YAML::LoadFile("greet.yaml");
        if (!config["greeting"] || !config["greeting"].IsScalar()) {
            logger.error("greet.yaml: 缺少必填项 greeting");
            return 1;
        }
        greeting = config["greeting"].as<std::string>();
        if (config["repeat"]) {
            repeat = config["repeat"].as<int>();
        }
        if (greeting.empty()) {
            logger.error("greet.yaml: greeting 不能为空");
            return 1;
        }
        if (repeat < 1 || repeat > 10) {
            logger.error("greet.yaml: repeat 要在 1 到 10 之间");
            return 1;
        }
        for (int i = 0; i < repeat; ++i) {
            std::cout << greeting << "，" << name << "！\n";
        }
        logger.info("问候 {} 次完成", repeat);
    } catch (const YAML::Exception& e) {
        logger.error("读 greet.yaml 失败：{}", e.what());
        return 1;
    }

    return 0;
}
```

We build both sinks directly with `std::make_shared`. `stderr_sink->set_level(spdlog::level::warn)` sets a threshold for this destination on its own. The last article used `set_level` on the logger; here it is used on a sink, and the mechanism is the same: a message that doesn't reach the threshold is stopped on the spot. Below debug there is one more level, trace, which greet doesn't use; the messages it actually emits are only debug, info, and error. The file destination is set at debug, so it takes debug, info, and error alike. The two sinks each pick from the same sequence of messages.

Next, the line that puts the sinks into the logger: `spdlog::logger logger("greet", {stderr_sink, file_sink})` builds the logger on the stack and passes both sinks through a brace-enclosed list. In logger.h you can find this constructor that takes a sink list<RefLink :id="3" preview="logger.h, the sinks_init_list constructor" />. From then on, logging always uses dot calls.

The line `logger.set_level(spdlog::level::debug)` is easy to miss. The logger itself also has a threshold, info by default. If we don't lower it to debug, the messages from `logger.debug(...)` are stopped at the logger and neither sink ever sees them. greet's filter chain has three thresholds in all: one at the logger and one at each sink. In the experiment we'll watch how each one does its job.

Now the pattern line. `set_pattern("[%l] %v")` is applied to the logger, so the format for both sinks changes together. It is still the level plus the message.

The long config-reading part matches the last article: greeting must be a non-empty scalar, repeat defaults to 1 and is limited to 1 through 10, and going past a limit logs an error and exits with 1, so we won't go into it again. After the normal greetings are printed, we've added a line: `logger.info("问候 {} 次完成", repeat)`. It reports one small thing beyond the result, which makes it handy material for the experiment: its level sits between the two sinks' thresholds.

The entry point is in main's argument check: `./build/greet <name>` takes the normal path with two sinks, and `./build/greet --rotate` enters the rotation experiment. We build inside the example directory, with two commands:

```terminal
$ cmake -S . -B build
$ cmake --build build
```

While you look at the file sink construction, note the second argument: true means greet.log is cleared and rewritten on every run, so we can run the normal path repeatedly without old content from earlier runs piling up in the file.

## The console and the file keep separate logs

greet.yaml is still the bad config missing greeting. We run it once, and the terminal shows only the one error line:

```terminal
$ ./build/greet 小明
[error] greet.yaml: 缺少必填项 greeting
$ echo $?
1
```

There is a greet.log in the same directory. We open it:

```terminal
$ cat greet.log
[debug] 正在读配置 greet.yaml
[error] greet.yaml: 缺少必填项 greeting
```

Of the two log lines from the same run, the terminal takes one and the file takes both; the debug line is only in the file. This run also checks the separation of the streams. Let's drop standard error and look again:

```terminal
$ ./build/greet 小明 2>/dev/null
$ echo $?
1
```

The terminal has not a character left, and the exit code is still 1. Only the terminal destination was dropped; the two lines in greet.log are still there, and we can see them by opening the file after the redirect. The greetings go to standard output, with no interference with logging.

Let's restore the greeting and run again:

```terminal
$ cp good.yaml greet.yaml
$ ./build/greet 小明
你好，小明！
你好，小明！
$ cat greet.log
[debug] 正在读配置 greet.yaml
[info] 问候 2 次完成
```

Not even an error line is left on the terminal; the greetings are printed by `std::cout`, nothing to do with logging. The file gains an info line reporting how many greetings were printed. This line is invisible on the terminal because info is below the stderr sink's warn threshold, while the file sink is set at debug and takes it. We can put the two runs in a table:

| Config | On the terminal | In greet.log | Exit code |
| ------ | --------------- | ------------ | --------- |
| bad    | one error line  | debug and error, two lines | 1 |
| good   | two greeting lines | debug and info, two lines | 0 |

If you'd also like to see the greeting count on the terminal, just lower `stderr_sink`'s minimum level to `info`. We haven't touched the file's setting, so the file still keeps `debug`.

## The 48-byte rotation experiment

You may have noticed that the example clears the normal log file on every start. To keep records from earlier runs while keeping the file from growing without bound, we can rotate by size.

In `--rotate` mode we set the size limit of `greet.log` to 48 bytes and keep two backups. The pattern is only `%v`, and each line, newline included, is 16 bytes. Look at `:03d` in `msg {:03d} round {}`: it pads the number to three digits, so writing as far as number 10 doesn't add a byte.

Where does the backup number go? In `calc_filename` we can see that spdlog puts the number before the extension<RefLink :id="4" preview="calc_filename in rotating_file_sink-inl.h" />, so the backups are called `greet.1.log` and `greet.2.log`.

Rotation mode keeps appending to an existing file. We'll create another empty directory inside the example directory, so that a `greet.log` left by earlier runs doesn't change when rotation happens. To repeat the experiment, just use a new directory name.

```terminal
$ mkdir rotate-run
$ cd rotate-run
$ ../build/greet --rotate
$ echo $?
0
$ cat greet.log
msg 010 round J
$ cat greet.1.log
msg 007 round G
msg 008 round H
msg 009 round I
$ cat greet.2.log
msg 004 round D
msg 005 round E
msg 006 round F
$ wc -c greet.log greet.1.log greet.2.log
 16 greet.log
 48 greet.1.log
 48 greet.2.log
112 total
```

We wrote 10 lines, 160 bytes in all. Why are only 112 bytes left? Start reading from the oldest file, `greet.2.log`, and its first line is already number 4. Writing number 10 caused the third rotation: the backup that held numbers 1 through 3 gave up its slot, which accounts for exactly 48 bytes.

The rotation decision is in the source. Before writing each message, v1.17.0's `sink_it_` adds the new line's byte count to the current size, and rotates only when the result would exceed the limit and the file on disk is actually non-empty<RefLink :id="4" preview="rotating_file_sink-inl.h, the rotation check in sink_it_" />. The new line's 16 bytes come from 15 ASCII characters of text plus one byte for the LF newline on Linux. Let's walk through it with the limit of 48:

| Line | Size after adding | Against 48 | Action |
| ---- | ----------------- | ---------- | ------ |
| 1    | 16                | under      | stays in greet.log |
| 2    | 32                | under      | stays in greet.log |
| 3    | 48                | equal      | stays in greet.log, file stops at 48 bytes |
| 4    | 64                | over       | rotate; 1 to 3 are renamed to greet.1.log, 4 goes into the new greet.log |
| 5    | 32                | under      | stays in greet.log |
| 6    | 48                | equal      | stays in greet.log |
| 7    | 64                | over       | rotate; the old greet.1.log is renamed to greet.2.log, 4 to 6 are renamed to greet.1.log, 7 goes into greet.log |
| 8    | 32                | under      | stays in greet.log |
| 9    | 48                | equal      | stays in greet.log |
| 10   | 64                | over       | third rotation; 7 to 9 go into greet.1.log, 4 to 6 into greet.2.log, 1 to 3 are pushed out, 10 stays in greet.log |

In the demo below, stop after writing number 3. The file already holds 48 bytes and its name is still `greet.log`. One more line is what takes it over the limit, so number 4 becomes the first line of a new file.

<LoggingLab mode="rotate" />

If writing to a file is slow, the thread calling `logger.info(...)` has to wait for the file output to finish. The next article, [Speeding it up](04-async.md), hands the writing to a background thread and looks at when the caller can get back to work.

## References

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Gabi Melman"
    title="sink.h"
    publisher="GitHub"
    chapter="the sink interface, v1.17.0"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/sinks/sink.h"
  />
  <ReferenceItem
    :id="2"
    author="Gabi Melman"
    title="sink-inl.h"
    publisher="GitHub"
    chapter="should_log and set_level, v1.17.0"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/sinks/sink-inl.h"
  />
  <ReferenceItem
    :id="3"
    author="Gabi Melman"
    title="logger.h"
    publisher="GitHub"
    chapter="the sinks_init_list constructor, v1.17.0"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/logger.h"
  />
  <ReferenceItem
    :id="4"
    author="Gabi Melman"
    title="rotating_file_sink-inl.h"
    publisher="GitHub"
    chapter="sink_it_ and calc_filename, v1.17.0"
    url="https://github.com/gabime/spdlog/blob/v1.17.0/include/spdlog/sinks/rotating_file_sink-inl.h"
  />
</ReferenceCard>
