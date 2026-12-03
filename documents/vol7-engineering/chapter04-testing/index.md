---
title: "测试"
description: "程序改完有没有把别处弄坏：GoogleTest、Catch2、doctest 三家各写一遍，接进 CMake、用 CTest 跑，再按构建开销和失败信息挑。第 2 篇 Catch2 入门必读，后三篇讲进阶写法、mock 和 fake 的分工、覆盖率与交叉覆盖。"
chapter: 7
order: 0
tags:
  - host
  - cpp-modern
  - intermediate
  - 实战
sidebar_order: 40
---

# 测试

第 3 章管程序不对的时候，这一章咱们管改完以后的检查：代码动了一处，原来对的地方还对不对。头一篇《测试框架选型》把同一个 `add`/`join` 小库在 GoogleTest、Catch2、doctest 里各写一遍，接进 CMake，用 CTest 跑，再拿构建时间和失败信息给选型判断。第 2 篇《Catch2 入门》是必读。《高级技巧》讲了 matcher、生成器、fixture 和 BDD，《Mock 与测试隔离》把依赖抽成接口，配了 mock 和 fake 两套测试。《覆盖率与嵌入式测试》教看行覆盖的数字，又把同一套机制送进交叉编译的场景。

<ChapterNav variant="sub">
  <ChapterLink href="01-framework-selection">测试框架选型</ChapterLink>
  <ChapterLink href="02-catch2-basics">Catch2 入门</ChapterLink>
  <ChapterLink href="03-catch2-advanced">高级技巧</ChapterLink>
  <ChapterLink href="04-mock-and-isolation">Mock 与测试隔离</ChapterLink>
  <ChapterLink href="05-coverage-and-embedded-testing">覆盖率与嵌入式测试</ChapterLink>
</ChapterNav>
