---
title: 'Volume 8: Domain Applications'
description: Embedded development, network programming, systems programming, a
  hand-rolled operating system, user interfaces and graphics, data storage, algorithms, and data structures
platform: host
tags:
  - cpp-modern
  - host
  - intermediate
translation:
  source: documents/vol8-domains/index.md
  source_hash: 3c643b550a9e955af96a1d413ce2ae72f5aee503bbadf4d9d1e8eb35f771618e
  translated_at: '2026-12-29T06:13:18+00:00'
  engine: anthropic
  token_count: 366
---
# Volume 8: Domain Applications

> Status: Planned

## Overview

This volume covers practical applications of modern C++ across various domains, spanning ten sub-domains:

- **Embedded Development**: Resource constraints, zero-overhead abstraction, peripheral programming, RTOS, STM32 hands-on
- **Network Programming**: Socket, HTTP, asynchronous I/O, WebSocket, RPC
- **Systems Programming**: Modern C++ wrappers over application-layer OS APIs on Linux and Windows, both camps carried along in parallel
- **Hand-Rolling an Operating System**: Follow the sister repo Cinux-Book and write an x86-64 kernel in C++23, from the boot sector to a graphical desktop. The follow-along text lives there, and this domain provides the guide and the prerequisite path
- **AI and TinyML**: Hand-roll a toy neural-network inference engine from scratch in modern C++, and understand how TinyML inference actually runs on an MCU
- **User Interfaces and Graphics**: Experiment with GUI layout, drawing, and event dispatch in the terminal with [CppTUI](./gui-graphics/cpptui/), or build a graphical interface on a pixel canvas in our companion project visor. You can follow either project independently.
- **Data Storage**: Serialization, file formats, SQLite, key-value storage
- **Algorithms and Data Structures**: Complexity analysis, classic algorithms, advanced data structures
- **Hand-Rolling mini STL**: A container library in practice, from a raw buffer that only manages capacity to an LRU cache
- **C++ Deep Dives**: Deep dives into language mechanisms that span multiple domains (pointer semantics, weak reference design, and more)

An estimated 80 to 100 articles.

## Sub-domain Navigation

<ChapterNav variant="sub">
  <ChapterLink href="embedded/">Embedded Development</ChapterLink>
  <ChapterLink href="networking/">Networking</ChapterLink>
  <ChapterLink href="systems-programming/">Systems Programming</ChapterLink>
  <ChapterLink href="operating-system/">Building an Operating System</ChapterLink>
  <ChapterLink href="ai/">AI & TinyML</ChapterLink>
  <ChapterLink href="gui-graphics/">User Interfaces and Graphics</ChapterLink>
  <ChapterLink href="data-storage/">Data Storage — Planned</ChapterLink>
  <ChapterLink href="algorithms/">Algorithms and Data Structures — Planned</ChapterLink>
  <ChapterLink href="data-structure/">Hand-Rolling mini STL: A Container Library in Practice</ChapterLink>
  <ChapterLink href="cpp-deep-dives/">C++ Deep Dives</ChapterLink>
</ChapterNav>
