---
title: Project Introduction and Conventions
description: "Meet the single-header nlohmann/json library and set the conventions for this source-reading series: use search, be data-driven, read the code yourself, and follow your curiosity"
chapter: 0
order: 1
tags:
  - host
  - cpp-modern
  - intermediate
  - 工程实践
difficulty: intermediate
platform: host
cpp_standard: [11]
reading_time_minutes: 3
related:
  - nlohmann/json Usage Examples
  - nlohmann/json Architecture at a Glance
contributors:
  - github: TianShuai-NUIST
    name: S.Tian
    roles: [author]
translation:
  source: documents/vol9-open-source-project-learn/nlohmann_json/00_intro/00-1-before-reading.md
  source_hash: b04684ce01ead748bfe3f64ac7163a19f2affd340976bde7d1d0026b9557c6a0
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 1263
---

# Project Introduction and Conventions

Welcome to the reading chapters on the nlohmann/json library. Next, I will take you through the source code of this project.

Before we start reading a project, let's lay down some simple conventions, then do two things you should do before seriously reading code. First use the library, then look at the architecture documentation the official project provides.

## A Brief Introduction to the json Library

Let's introduce the library briefly. It's a library written in Modern C++ that makes heavy use of **template metaprogramming, type traits, SFINAE, and compile-time type checking**, and it offers a very intuitive way to use it, just like C++'s native data types.

The exciting part is that it's a single-header library, which means it's very easy to integrate. When I use this library I usually only need one `wget` and I can start writing code; it really couldn't be more convenient.

In real projects, you generally use CMake's *FetchContent* to pull the header, then `#include <nlohmann/json.hpp>` in your source and you're ready to use it.

The example code uses v3.12.0, and the behavior described in the text is based on that version.

## Prerequisites

1. Know what json is
2. Have some C++ foundation
3. Be able to use basic Linux commands
4. Be able to use a code editor

## Conventions

### Use Search Well

As said above, this project uses a lot of TMP techniques, so while reading you will definitely run into plenty of things you don't understand. We strongly suggest readers open a new window and use `Ctrl+K` to search for the relevant knowledge to help understand the project.

I currently lean toward explaining the source code clearly, so I won't spend ink on syntax. When a chapter is finished and I come back to revise it, I may fill in the missing parts; before that, please look up the syntax you're missing yourself.

**Formatting conventions**

I'll try to indicate which terms you can search for, using *italics* for example: a concept like this can be searched with `Ctrl+K`, for instance *static polymorphism*.

The *static polymorphism* example is in Volume 4, [CRTP: Static Polymorphism with the Curiously Recurring Template Pattern](/vol4-advanced/vol1-basics-cpp11-14/09-crtp#静态多态-编译期就知道具体类型), where the concrete type is known at compile time.

### Be Data-Driven

What I want to offer is **a perspective**, a **data-oriented** perspective, rather than an explanation of the code. I hope that after reading, you can understand the project's design decisions and even manage to implement a json library yourself, instead of memorizing how this library is implemented.

But this is not **a tutorial on implementing a json library**; it's just a source-reading project. After finishing reading the project, I may write a tutorial on implementing a json library, but at the very least, not now.

### Use Your Tools

I won't strictly dictate which version of the repository you should read, then point out in detail which file you should read. You should probably have some basic prior knowledge, such as using `rg` and `fd`?

Later I may write an article dedicated to tools and ways of reading source code? (crossed out)

The example code used in this series is all under `code/volumn_codes/vol9/nlohmann_json_design/`, one subdirectory per chapter; later articles won't repeat the location.

### Read the Code, Not the Articles

`clone` the code! Instead of only reading these articles, go look with your own hands at how the code is written! That's far more effective than only reading explanations.

### Follow Your Own Curiosity

You don't need to try to strictly follow the order of my articles to read this project; you can follow your **curiosity** to read it. When something makes you curious, you can jump to that part to read the source, or the article, without being constrained by the author's linear flow. You can absolutely read this project in a **non-linear** way.

Enjoy the process, and I hope readers have fun.

## References

- [nlohmann/json official site](https://json.nlohmann.me/)
- [nlohmann/json repository](https://github.com/nlohmann/json)
- [JSON format — Wikipedia](https://zh.wikipedia.org/zh-cn/JSON)
