---
title: "Debugging"
description: "When the program misbehaves or just crashes, how to find the cause: GDB breakpoints, watching variables, catching return values, reading the call stack at a crash, where LLDB fits and its command comparison, with an intro to profiling planned for later"
chapter: 7
order: 0
tags:
  - host
  - cpp-modern
  - intermediate
  - 实战
sidebar_order: 30
translation:
  source: documents/vol7-engineering/chapter03-debugging/index.md
  source_hash: 48fc50b6627a145b347f826415b9040cad7fdb434d06c70b79f6b1f7729639da
  translated_at: '2026-12-03T16:14:44Z'
  engine: deepseek-flash
  token_count: 162
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# Debugging

Chapter 2 brought other people's libraries into the project. This chapter is about when the program isn't right: it runs, but it doesn't behave the way you wanted, or it crashes partway through. In the first article we take GDB through the whole routine — breakpoints, watching variables, catching return values, reading the call stack when something crashes — with two broken little programs, one each. We'll also lay out where LLDB sits and a command-by-command comparison. The articles after it go deeper on the plan: multithreaded debugging, reverse debugging, offline core dumps, and an introduction to profiling, one after another.

<ChapterNav variant="sub">
  <ChapterLink href="01-gdb-and-lldb">GDB and LLDB</ChapterLink>
  <ChapterLink href="02-advanced-debugging">Advanced Debugging</ChapterLink>
  <ChapterLink href="03-profiling-basics">Profiling Basics</ChapterLink>
</ChapterNav>
