---
title: "2. 字节、字素与中文排版"
description: "从两个没排齐的勾选框出发，手算 UTF-8，给组合重音分组，再用终端里的一排竖线核对列宽。"
sidebar_order: 2
platform: host
tags: [host, cpp-modern, beginner, 实战]
---

# 2. 字节、字素与中文排版

在[给通道状态写测试](../01-terminal/07-test-status.md)的时候，笔者给两个名字都留了八个字节。结果 `SCK` 后面的勾选框比 `时钟` 后面的往右多走了两格。要是咱们干脆给每个汉字多补一个空格呢？您可以试试，眼下这两行倒是齐了。

可程序从字符串里取到一个 `0xe6`，怎么知道它后面还跟着几个字节，合起来又是不是个汉字？

<ChapterNav variant="sub">
  <ChapterLink num="08" href="08-utf8">把一个“雪”字读成一个码点</ChapterLink>
  <ChapterLink num="09" href="09-width">为什么 A中B 有五个字节却只占四列？</ChapterLink>
  <ChapterLink num="10" href="10-clusters">给字母加上重音，光标要多走一格吗？</ChapterLink>
  <ChapterLink num="11" href="11-width-probe">拿自己的终端核对列宽</ChapterLink>
  <ChapterLink num="12" href="12-alignment">数字变长了，怎么让单位留在原位？</ChapterLink>
</ChapterNav>

## 给下一个字找个位置

请保留您在 `~/my-tui` 里写的那份程序和测试。咱们从[一个“雪”字的编码](./08-utf8.md)开始，把能认出一个字的代码留在 `base` 目录里。等它读到[夹在两个英文字母之间的“中”](./09-width.md)，就轮到排版的代码决定右边那个字母从哪一列写起了。

笔者还准备了两个看起来一模一样的 `é`。要是您只给汉字补了空格，[这两个字母](./10-clusters.md)可就要给您找麻烦了。等它们也排齐了，咱们再[画一排竖线](./11-width-probe.md)，看看您常用的终端同不同意程序算出来的宽度。

回到 [CppTUI](../index.md) 的逻辑分析仪，除了通道名，还得给[会变长的读数和单位](./12-alignment.md)留个位置。要是想单独改动这张表里的某一格，偏偏那一格里只有半个汉字呢？这就得请出[画布](../03-canvas/index.md)了。
