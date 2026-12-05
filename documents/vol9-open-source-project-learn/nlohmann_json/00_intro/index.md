---
title: 第零章：开始之前
description: 这个库是什么、怎么用一遍、代码放在哪儿
---

# 第零章：开始之前

读源码之前，先把库用一遍。

第一篇说这是个什么库、读之前得会点什么，还有几条约定。第二篇做个游戏存档，把接口跑一遍，顺便看看 `operator[]` 的两个问题。第三篇跟着官方架构页走一遍数据流，`input adapter`、`SAX interface` 这些词就落到了具体的解耦点上，末尾再说仓库目录。

代码在 `code/volumn_codes/vol9/nlohmann_json_design/`，CMake 配 `FetchContent`，`cmake --build build` 之后直接跑。

<ChapterNav variant="sub">
  <ChapterLink href="00-1-before-reading">项目简介与约定</ChapterLink>
  <ChapterLink href="00-2-first-contact-game-save">json 库使用案例</ChapterLink>
  <ChapterLink href="00-3-architecture-and-repo-map">json 库架构速览</ChapterLink>
</ChapterNav>
