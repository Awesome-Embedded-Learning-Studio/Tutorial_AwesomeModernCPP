---
title: "Why an RTOS: From the Super Loop to ZerOS"
description: "The three structural problems of a foreground/background system, a concept map for the whole series, why this kernel keeps C++23, and the division of labor among four verification environments"
chapter: 0
order: 0
tags:
  - stm32f1
  - intermediate
  - 嵌入式
  - 入门
difficulty: intermediate
platform: stm32f1
cpp_standard: [23]
translation:
  source: documents/vol8-domains/embedded/zeros/00-why-rtos/index.md
  source_hash: 502058eb502ed9c6fb5ed3659c7110d1760546965ceb1f6910f7043b7bd92f4c
  translated_at: '2026-12-29T06:41:29+00:00'
  engine: anthropic
  token_count: 231
---

# Why an RTOS: From the Super Loop to ZerOS

> Status: rolling out progressively

## Overview

If you're coming from the F103 series, you can already write bare-metal code and use Renode, but you've never worked on a kernel. Here we look at three structural problems with a foreground/background system: there's no guaranteed response time, tasks have no priorities, and we have to handle all synchronization by hand. We'll see how the ideas behind our RTOS fit together, why we keep C++23 on bare metal, and what we verify on the host, in Renode and QEMU, and on real hardware.

## Articles in This Station

<ChapterNav variant="sub">
  <ChapterLink href="01-rtos-concept-map">From the Super Loop to an RTOS: Why We Need One, and How to Verify It</ChapterLink>
  <ChapterLink href="02-bringup-and-linker-bans">Project Bring-up: From an Empty Repo to the First Line of Renode Output</ChapterLink>
</ChapterNav>

The first station, *The World Without a Heap*, is already live: head into [01-heapless-memory/](../01-heapless-memory/) and let's hand-roll the memory pool.
