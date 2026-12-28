---
title: "没有堆的世界：用位图管理定长块池"
description: "用位图管理定长块池，在桌面测试 Make 和 Destroy，再用 Blue Pill 固件检查裸机链接和内存占用。"
chapter: 1
order: 0
tags:
  - stm32f1
  - intermediate
  - 嵌入式
  - 内存管理
  - expected
difficulty: intermediate
platform: stm32f1
cpp_standard: [23]
---

# 没有堆的世界：用位图管理定长块池

## 概述

内核不用堆，任务控制块和消息放哪儿？咱们预留一块内存，把它分成大小相同的小块，用位图记下哪些块还空着。等您写完 `Make` 和 `Destroy`，就能在池里构造对象，用完再把空间还回去。

桌面测试通过了，换到 Blue Pill 上还缺什么？咱们把同一个池编进固件，看看谁来提供 `memset`，再从链接结果里查出池子占了多少 RAM。

## 实验环境

裸机实验用 Arm GNU 工具链（`arm-none-eabi-g++` 16.2.0），按 ZerOS 的 CMake 配置编译 C++23 固件（`-Os`），咱们在 Renode 1.17.1 的 Blue Pill 模型上看串口输出。

## 站内文章

<ChapterNav variant="sub">
  <ChapterLink href="01-why-pool-and-bitmap">没有堆的世界:内存怎么发,位图是什么</ChapterLink>
  <ChapterLink href="02-write-the-bitmap">把位图写出来:定容量的 Bitmap</ChapterLink>
  <ChapterLink href="03-block-pool">定长块池:一块一个 bit 的分配器</ChapterLink>
  <ChapterLink href="04-make-destroy-and-guards">Make/Destroy:类型化的出生入死与编译期防线</ChapterLink>
  <ChapterLink href="05-pool-on-blue-pill">把内存池搬到 Blue Pill：从链接错误到串口验证</ChapterLink>
</ChapterNav>
