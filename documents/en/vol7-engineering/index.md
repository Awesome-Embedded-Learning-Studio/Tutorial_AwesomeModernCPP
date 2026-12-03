---
title: 'Volume 7: Software Engineering Practices'
description: "From one file to a project: CMake, dependencies and package management, debugging, testing, code quality, continuous integration and release, one chapter each, then a pass with real libraries"
platform: host
tags:
  - cpp-modern
  - host
  - intermediate
translation:
  source: documents/vol7-engineering/index.md
  source_hash: PLACEHOLDER
  translated_at: '2026-12-03T14:27:18+00:00'
  engine: anthropic
  token_count: 560
---
# Volume 7: Software Engineering Practices

This volume answers one question: once you can write C++, how do you turn the code in your hands into a project you can deliver. Chapter 0 opens by explaining what separates a project from a single `.cpp` file, and Chapters 1 to 6 each take one class of tools and answer what it is, how to use it, and what problem it solves. With the methods covered, two practice topics, config files and logging, take the build, dependency, and testing tools you have learned and put them to work on a project with real dependencies. They do not take a chapter number.

In each chapter, reading the first few articles is enough to move on to the next chapter. Articles marked advanced can wait until you run into the problem. Readers going straight through should follow the sidebar order. Readers who already have engineering experience can check for gaps by problem and jump to whichever chapter covers the step that is not working.

## Chapters

<ChapterNav>
  <ChapterLink num="0" href="chapter00-engineering-intro/" desc="From one file to a project, from finished code to delivery">Introduction · Engineering</ChapterLink>
  <ChapterLink num="1" href="chapter01-cmake-fundamentals/" desc="How to turn a set of source files into a project that builds reproducibly">Build · CMake</ChapterLink>
  <ChapterLink num="2" href="chapter02-dependencies/" desc="How other people's libraries get into your project">Dependencies and Package Management</ChapterLink>
  <ChapterLink num="3" href="chapter03-debugging/" desc="The program runs but misbehaves: how to find the cause">Debugging</ChapterLink>
  <ChapterLink num="4" href="chapter04-testing/" desc="You changed the code: how to make sure nothing broke">Testing · Catch2</ChapterLink>
  <ChapterLink num="5" href="chapter05-code-quality/" desc="How to check automatically before handing it to others">Code Quality</ChapterLink>
  <ChapterLink num="6" href="chapter06-ci-release/" desc="How to make the earlier checks run on every commit">Continuous Integration and Release</ChapterLink>
</ChapterNav>

The other chapters are not translated yet. Their Chinese editions are [Introduction · Engineering](/vol7-engineering/chapter00-engineering-intro/), [Dependencies and Package Management](/vol7-engineering/chapter02-dependencies/), [Debugging](/vol7-engineering/chapter03-debugging/), [Testing · Catch2](/vol7-engineering/chapter04-testing/), [Code Quality](/vol7-engineering/chapter05-code-quality/), and [Continuous Integration and Release](/vol7-engineering/chapter06-ci-release/).

To build a complete project from scratch with these tools, go to the sister repository engineering_cpp: <https://github.com/Awesome-Embedded-Learning-Studio/engineering_cpp>.
