---
title: "代码质量"
description: "测试之外的第二层检查：clang-tidy 不运行代码就报悬空、漏 override 和按值拷贝，Sanitizer 在运行时抓内存错误和未定义行为，格式化与自动化把工具串成流程。头两篇必读，三篇全部就位。"
chapter: 7
order: 0
tags:
  - host
  - cpp-modern
  - intermediate
  - 实战
sidebar_order: 50
---

# 代码质量

第 4 章管跑起来的行为，这一章咱们管代码本身：写法里埋着的悬空、漏写的 `override`、白花的拷贝，还有运行时才现形的内存错误。头一篇《静态分析》已经就位，clang-tidy 不运行代码就报毛病，警告怎么读、检查集怎么挑、怎么接进 CMake 工程都在里面。《Sanitizer》让程序真跑起来抓内存错误和未定义行为，跟静态分析同列必读。《格式化与自动化》把这一章的工具串成机器帮咱们把守的流程，三篇到此收齐。

<ChapterNav variant="sub">
  <ChapterLink href="01-static-analysis">静态分析</ChapterLink>
  <ChapterLink href="02-sanitizer">Sanitizer</ChapterLink>
  <ChapterLink href="03-format-and-automation">格式化与自动化</ChapterLink>
</ChapterNav>
