---
title: "User Interfaces and Graphics"
description: "Build a UI framework from scratch with terminal cells in CppTUI or pixels in visor. You can start with either project."
platform: host
tags:
  - cpp-modern
  - host
  - intermediate
translation:
  source: documents/vol8-domains/gui-graphics/index.md
  source_hash: 37a9b80612ca15e3bc035bf5c7f40765cd18846fe9dbf5b441872e989702748a
  translated_at: '2026-12-29T06:13:18+00:00'
  engine: anthropic
  token_count: 261
---

# User Interfaces and Graphics

## What we'll build

Would you like your program to draw an interface in the terminal, or would you rather control individual pixels on the screen? We'll build a framework for each kind of canvas.

- [CppTUI](./cpptui/): Press Add one, drag across to Reset, and release. Which button handles that? We'll use the terminal as our test environment, starting with a single status line and writing our own UI framework in C++23. There are interactive demos in the articles and four programs you can run locally.
- [visor](./visor/): Build a GUI framework that runs on several hosts, starting with pixels. The 44-chapter walkthrough is in Chinese in the companion visor repository. Our guide covers what the project does, what works today, what you'll need, how to run it, and where to start reading.

## If you'd rather use an established GUI library

Our companion repository [Tutorial_AwesomeQt](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeQt) shows you how to use an existing GUI framework. Here we're building one from scratch.

## What's not covered

CppTUI uses Dear ImGui as an example when we look at [how an application and a UI library divide the work](./cpptui/06-widgets/29-widget-state.md). We don't yet have a Dear ImGui user's guide or dedicated articles on 2D or 3D rendering.
