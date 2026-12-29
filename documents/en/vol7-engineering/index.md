---
title: 'Volume 7: Software Engineering Practices'
description: "Turn a single .cpp file into a project you can ship, with a chapter each on CMake, dependencies and package management, debugging, testing, code quality, and CI and release, then put it all to work with real libraries."
platform: host
tags:
  - cpp-modern
  - host
  - intermediate
translation:
  source: documents/vol7-engineering/index.md
  source_hash: aa081c64f15405a504ad4ce24e6f4d5d2b9820ba5ba1497b60d81e28c9350ce1
  translated_at: '2026-12-29T06:42:49+00:00'
  engine: anthropic
  token_count: 533
---
# Volume 7: Software Engineering Practices

Once you can write C++, how do you turn your code into a project you can ship? Chapter 0 looks at what separates a project from a single `.cpp` file. Chapters 1 through 6 each cover one group of tools: what they do, how to use them, and what problems they solve. We finish with two hands-on topics, configuration files and logging, where we apply what we've learned about builds, dependencies, and testing to a project that uses real libraries. These two topics sit outside the numbered chapters.

In each chapter, reading the first few articles is enough to move on to the next chapter. Articles marked advanced can wait until you run into the problem. Readers going straight through should follow the sidebar order. Readers who already have engineering experience can check for gaps by problem and jump to whichever chapter covers the step that is not working.

## Chapters

<ChapterNav>
  <ChapterLink num="0" href="chapter00-engineering-intro/" desc="Watch greet grow into a project, then map out the steps to delivery">Introduction to Engineering</ChapterLink>
  <ChapterLink num="1" href="chapter01-cmake-fundamentals/" desc="How to turn a set of source files into a project that builds reproducibly">Build · CMake</ChapterLink>
  <ChapterLink num="2" href="chapter02-dependencies/" desc="How other people's libraries get into your project">Dependencies and Package Management</ChapterLink>
  <ChapterLink num="3" href="chapter03-debugging/" desc="The program runs but misbehaves: how to find the cause">Debugging</ChapterLink>
  <ChapterLink num="4" href="chapter04-testing/" desc="You changed the code: how to make sure nothing broke">Testing · Catch2</ChapterLink>
  <ChapterLink num="5" href="chapter05-code-quality/" desc="How to check automatically before handing it to others">Code Quality</ChapterLink>
  <ChapterLink num="6" href="chapter06-ci-release/" desc="How to make the earlier checks run on every commit">Continuous Integration and Release</ChapterLink>
  <ChapterLink href="practical01-bootstrap-with-config-file/" desc="Why keep values that can change outside the code, and what does a configuration file look like?">Hands-on · Configuration Files</ChapterLink>
  <ChapterLink href="practical02-logging/" desc="Find out why greet can't read its configuration, use spdlog to filter messages and rotate files, then see what happens when the async queue fills up">Hands-on · Logging</ChapterLink>
</ChapterNav>

To build a complete project from scratch with these tools, go to the sister repository engineering_cpp: <https://github.com/Awesome-Embedded-Learning-Studio/engineering_cpp>.
