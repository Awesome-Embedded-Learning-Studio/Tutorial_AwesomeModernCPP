---
title: "Code Quality"
description: "The second layer of checks beyond testing: clang-tidy reports dangling references, missing overrides, and needless by-value copies without running the code, Sanitizer catches memory errors and undefined behavior at runtime, and formatting plus automation string the tools into a pipeline. The first two are required reading; all three are now in place."
chapter: 7
order: 0
tags:
  - host
  - cpp-modern
  - intermediate
  - 实战
sidebar_order: 50
translation:
  source: documents/vol7-engineering/chapter05-code-quality/index.md
  source_hash: 98fe6cc499f36c5d02c6a68fd64273505e952777cc72e58c2016bb89fa7fc8f8
  translated_at: '2026-12-03T16:17:49Z'
  engine: deepseek-flash
  token_count: 214
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# Code Quality

Chapter 4 was about behavior once the program is up and running; this chapter is about the code itself: the dangling references buried in how you write things, a missing `override`, copies you paid for and never used, and the memory errors that only show up at runtime. The first article, "Static Analysis", is already in place — clang-tidy reports problems without running the code, and it walks through how to read the warnings, how to choose which checks to turn on, and how to wire the tool into a CMake project. "Sanitizer" makes the program actually run so it can catch memory errors and undefined behavior; it's required reading, on the same footing as static analysis. "Formatting and Automation" strings this chapter's tools into a pipeline the machine runs on our behalf, and that makes all three.

<ChapterNav variant="sub">
  <ChapterLink href="01-static-analysis">Static Analysis</ChapterLink>
  <ChapterLink href="02-sanitizer">Sanitizer</ChapterLink>
  <ChapterLink href="03-format-and-automation">Formatting and Automation</ChapterLink>
</ChapterNav>
