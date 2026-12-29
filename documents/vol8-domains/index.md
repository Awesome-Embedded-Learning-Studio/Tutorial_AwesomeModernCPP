---
title: "卷八：领域应用"
description: "嵌入式开发、网络编程、系统编程、手搓操作系统、用户界面与图形、数据存储、算法与数据结构"
platform: host
tags:
  - cpp-modern
  - host
  - intermediate
---

# 卷八：领域应用

> 状态：规划中

## 概述

本卷覆盖现代 C++ 在各领域的实际应用，包含十个子领域：

- **嵌入式开发**：资源约束、零开销抽象、外设编程、RTOS、STM32 实战
- **网络编程**：Socket、HTTP、异步 I/O、WebSocket、RPC
- **系统编程**：Linux/Windows 应用层 OS API 的 Modern C++ 封装，两大阵营两侧并行
- **手搓操作系统**：跟着姊妹仓库 Cinux-Book 用 C++23 写 x86-64 内核，从引导扇区写到图形桌面，跟跑正文在那边，本域给导读与前置路线
- **AI 与 TinyML**：用现代 C++ 从零手搓玩具级神经网络推理器，理解 TinyML 推理在 MCU 上怎么跑
- **用户界面与图形**：在 [CppTUI](./gui-graphics/cpptui/) 里用终端实验 GUI 的布局、绘制和事件分发，或到姊妹仓库 visor 从像素画布搭起图形界面。两个项目可以独立选读。
- **数据存储**：序列化、文件格式、SQLite、键值存储
- **算法与数据结构**：复杂度分析、经典算法、高级数据结构
- **手搓 mini STL**：容器库实战，从只管容量的裸缓冲写到 LRU 缓存
- **C++ 深度专题**：横跨多领域的语言机制深度探讨（指针语义、弱引用设计等）

预计 80-100 篇文章。

## 子领域导航

<ChapterNav variant="sub">
  <ChapterLink href="embedded/">嵌入式开发</ChapterLink>
  <ChapterLink href="networking/">网络编程</ChapterLink>
  <ChapterLink href="systems-programming/">系统编程</ChapterLink>
  <ChapterLink href="operating-system/">手搓操作系统</ChapterLink>
  <ChapterLink href="ai/">AI 与 TinyML</ChapterLink>
  <ChapterLink href="gui-graphics/">用户界面与图形</ChapterLink>
  <ChapterLink href="data-storage/">数据存储 — 规划中</ChapterLink>
  <ChapterLink href="algorithms/">算法与数据结构 — 规划中</ChapterLink>
  <ChapterLink href="data-structure/">手搓 mini STL:容器库实战</ChapterLink>
  <ChapterLink href="cpp-deep-dives/">C++ 深度专题</ChapterLink>
</ChapterNav>
