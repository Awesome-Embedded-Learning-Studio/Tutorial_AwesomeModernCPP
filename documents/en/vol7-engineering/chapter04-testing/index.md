---
title: "Testing"
description: "Whether a change to the program broke something elsewhere: write the same library once each in GoogleTest, Catch2, and doctest, wire it into CMake, run it with CTest, then pick by build cost and failure output. Article 2 on Catch2 basics is required reading; the last three cover advanced techniques, the split between mocks and fakes, and coverage plus cross coverage."
chapter: 7
order: 0
tags:
  - host
  - cpp-modern
  - intermediate
  - 实战
sidebar_order: 40
translation:
  source: documents/vol7-engineering/chapter04-testing/index.md
  source_hash: a4f880144c58c98a46e929d296aea160928b68e8fd71fc5857b32d7ad90ea288
  translated_at: '2026-12-03T16:16:31Z'
  engine: deepseek-flash
  token_count: 228
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# Testing

Chapter 3 was about when the program is wrong. This chapter is about the check you run after a change: you touched one place in the code, and you want to know whether everything that used to be right is still right. The first article, "Choosing a Test Framework", writes the same little `add`/`join` library once each in GoogleTest, Catch2, and doctest, wires them into CMake, runs them with CTest, and then uses build time and failure messages to make the call. Article 2, "Catch2 Basics", is required reading. "Advanced Techniques" covers matchers, generators, fixtures, and BDD; "Mocks and Test Isolation" pulls dependencies out into interfaces and ships both a mock suite and a fake suite. "Coverage and Embedded Testing" teaches you to read the line-coverage numbers and then takes the same machinery into a cross-compilation setting.

<ChapterNav variant="sub">
  <ChapterLink href="01-framework-selection">Choosing a Test Framework</ChapterLink>
  <ChapterLink href="02-catch2-basics">Catch2 Basics</ChapterLink>
  <ChapterLink href="03-catch2-advanced">Advanced Techniques</ChapterLink>
  <ChapterLink href="04-mock-and-isolation">Mocks and Test Isolation</ChapterLink>
  <ChapterLink href="05-coverage-and-embedded-testing">Coverage and Embedded Testing</ChapterLink>
</ChapterNav>
