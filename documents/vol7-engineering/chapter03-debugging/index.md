---
title: "调试"
description: "程序跑得不对或者干脆崩了，怎么把原因找出来：GDB 的断点、看变量、抓返回值、调用栈看崩溃，LLDB 的定位和命令对照，剖析入门按规划在后"
chapter: 7
order: 0
tags:
  - host
  - cpp-modern
  - intermediate
  - 实战
sidebar_order: 30
---

# 调试

第 2 章把别人的库接进了工程，这一章管程序不对的时候：跑得起来，行为和想的不一样，或者跑一半就崩了。头一篇咱们把 GDB 从头用一遍，断点、看变量、抓返回值、调用栈看崩溃，两个有病的小程序各看一个，LLDB 的定位和命令对照也交代清楚。后面的篇目按规划走深：多线程调试、反向调试、离线 core dump 这些深水区，还有性能分析的入门，一篇一篇跟上。

<ChapterNav variant="sub">
  <ChapterLink href="01-gdb-and-lldb">GDB 与 LLDB</ChapterLink>
  <ChapterLink href="02-advanced-debugging">高级调试</ChapterLink>
  <ChapterLink href="03-profiling-basics">性能分析入门</ChapterLink>
</ChapterNav>
