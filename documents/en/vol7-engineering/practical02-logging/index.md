---
title: "Logging in practice: from greet to spdlog"
description: "The same configuration is missing its greeting, so how do you track down the cause after the program exits? Use greet to observe log levels, output destinations, file rotation, and the async queue."
chapter: 7
order: 0
tags:
  - host
  - cpp-modern
  - intermediate
sidebar_order: 80
translation:
  source: documents/vol7-engineering/practical02-logging/index.md
  source_hash: 77ca100bed4b85dc2e1ebf3a81538078564e50cb0fa410d6df51a47e2e135f5f
  translated_at: '2026-12-20T14:45:09+00:00'
  engine: deepseek-flash
  token_count: 420
---

# Logging in practice: from greet to spdlog

You ask `greet` to say hello to Xiaoming, yet the terminal shows not a single line of greeting. Did the program fail to read the configuration file, or is there simply no greeting in the file? We'll reuse the program from [Handling configuration files](../practical01-bootstrap-with-config-file/index.md), deliberately delete `greeting`, and see what we can still find out after the program exits.

<ChapterNav variant="sub">
  <ChapterLink href="01-why-logging" desc="std::cerr can already report errors, so why do we need logging? Follow along as greet tries cerr four times and see where it starts to fall short">What logging solves</ChapterLink>
  <ChapterLink href="02-spdlog" desc="Bring in spdlog with CMake, change the log level, and check which line disappears">Getting started with spdlog</ChapterLink>
  <ChapterLink href="03-sinks" desc="Set different levels for the console and the file, and observe when the file rotates">Where the logs go</ChapterLink>
  <ChapterLink href="04-async" desc="Let a background thread write the logs, and observe who waits when the queue fills up and which messages get dropped">Speeding it up</ChapterLink>
</ChapterNav>

## Environment

On Linux we build the [four standalone examples](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/examples/vol7/practice-logging) with GCC 16.2.1, C++20, and CMake 4.5.1. Each project uses CMake's `FetchContent` to fetch yaml-cpp 0.9.0, and from *Getting started with spdlog* onward it also fetches spdlog 1.17.0. You need Git and network access to GitHub when you configure a project in a new directory.

Each article's commands start in the corresponding example directory. You can copy the directory before you experiment, so that when you rewrite `greet.yaml` or generate log files, the original input is still there.
