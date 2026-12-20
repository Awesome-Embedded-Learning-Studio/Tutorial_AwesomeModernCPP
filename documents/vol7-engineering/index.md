---
title: "卷七：软件工程实践"
description: "把一个 .cpp 长成能交付的工程：CMake、依赖与包管理、调试、测试、代码质量、持续集成与发布，各占一章，最后拿真库练一遍"
platform: host
tags:
  - cpp-modern
  - host
  - intermediate
---

# 卷七：软件工程实践

这一卷回答一个问题：会写 C++ 之后，怎么把手里的代码变成能交付的项目。第 0 章开篇讲清楚一个工程和一个 `.cpp` 文件差在哪，第 1 章到第 6 章每章对应一类工具，回答它是什么、怎么用、解决什么问题。方法讲完，配置文件和日志两个实践话题把学过的构建、依赖、测试拿到带真依赖的工程上用一遍，它们不占章号。

每章靠前的几篇读过就可以进下一章，标着进阶的等遇到问题再回来。顺着读的照侧栏的顺序走，已经有工程经验的按问题查漏，哪一环不顺就翻哪一章。

## 章节导航

<ChapterNav>
  <ChapterLink num="0" href="chapter00-engineering-intro/" desc="跟着 greet 长成工程，再摊开交付的地图">开篇 · 工程导论</ChapterLink>
  <ChapterLink num="1" href="chapter01-cmake-fundamentals/" desc="怎么把一组源文件变成能重复构建的工程">构建 · CMake</ChapterLink>
  <ChapterLink num="2" href="chapter02-dependencies/" desc="别人的库怎么引进自己的工程">依赖与包管理</ChapterLink>
  <ChapterLink num="3" href="chapter03-debugging/" desc="程序跑起来不对，怎么找到原因">调试</ChapterLink>
  <ChapterLink num="4" href="chapter04-testing/" desc="改了代码，怎么保证没有改坏">测试 · Catch2</ChapterLink>
  <ChapterLink num="5" href="chapter05-code-quality/" desc="交给别人之前，怎么自动查一遍">代码质量</ChapterLink>
  <ChapterLink num="6" href="chapter06-ci-release/" desc="怎么让前面的检查每次提交自动跑">持续集成与发布</ChapterLink>
  <ChapterLink href="practical01-bootstrap-with-config-file/" desc="程序里会变的值为什么放到代码外面，配置文件长什么样">实践话题 · 配置文件处理</ChapterLink>
  <ChapterLink href="practical02-logging/" desc="从 greet 读配置失败查起，用 spdlog 过滤消息、轮换文件，再看异步队列满了怎么办">实践话题 · 日志</ChapterLink>
</ChapterNav>

想拿这些工具从零做一个完整的项目，去姊妹仓库 engineering_cpp：<https://github.com/Awesome-Embedded-Learning-Studio/engineering_cpp>。
