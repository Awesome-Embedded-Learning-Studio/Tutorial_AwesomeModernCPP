---
title: "日志实践：从 greet 到 spdlog"
description: "同一份配置缺了问候语，程序退出后怎么查原因？用 greet 观察日志级别、输出目标、文件轮换和异步队列。"
chapter: 7
order: 0
tags:
  - host
  - cpp-modern
  - intermediate
sidebar_order: 80
---

# 日志实践：从 greet 到 spdlog

您让 `greet` 给小明打个招呼，终端里却连一行问候都没有。程序没读到配置文件，还是文件里没写问候语？咱们沿用[配置文件处理](../practical01-bootstrap-with-config-file/index.md)里的程序，故意删掉 `greeting`，看看程序退出后还能查到什么。

<ChapterNav variant="sub">
  <ChapterLink href="01-why-logging" desc="std::cerr 已经能报错，为什么还要日志？跟着 greet 用 cerr 试四回，看它在哪里开始不够用">日志解决什么问题</ChapterLink>
  <ChapterLink href="02-spdlog" desc="用 CMake 引入 spdlog，改变日志级别，核对哪一行消失了">spdlog 入门</ChapterLink>
  <ChapterLink href="03-sinks" desc="给控制台和文件设置不同的级别，观察文件何时轮换">写到哪里去</ChapterLink>
  <ChapterLink href="04-async" desc="让后台线程写日志，观察队列满时谁要等、哪些消息会丢">快起来</ChapterLink>
</ChapterNav>

## 实验环境

咱们在 Linux 下用 GCC 16.2.1、C++20 和 CMake 4.5.1 构建[四个独立示例](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/examples/vol7/practice-logging)。每个工程都用 CMake 的 `FetchContent` 获取 yaml-cpp 0.9.0，从《spdlog 入门》起还要获取 spdlog 1.17.0。您在新目录里配置工程时，需要 Git 和能访问 GitHub 的网络。

每篇的命令都从对应示例目录开始。您可以复制一份目录再做实验，这样改写 `greet.yaml` 或生成日志文件时，原来的输入还在。
