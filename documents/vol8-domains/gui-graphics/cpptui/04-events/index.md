---
title: "4. 终端会话与事件循环"
description: "从不按回车也能收到的一个 A 出发，把按键和鼠标报告交给界面，再试试没人敲键盘时怎样让窗口跟着尺寸重画。"
sidebar_order: 4
platform: host
tags: [host, cpp-modern, intermediate, 实战]
---

# 4. 终端会话与事件循环

您在[那张波形图](../03-canvas/17-signals.md)上按一下空格，终端里倒是多了个空格，MOSI 却没有打开。往左边看看，命令行提示符都回来了。刚才的程序早就退了，哪儿还有人等着您呢？

<ChapterNav variant="sub">
  <ChapterLink num="18" href="18-input-mode">不按回车，程序也能收到按键吗？</ChapterLink>
  <ChapterLink num="19" href="19-session">退出程序后，谁来恢复终端？</ChapterLink>
  <ChapterLink num="20" href="20-decoder">分三次读到一个“中”字</ChapterLink>
  <ChapterLink num="21" href="21-mouse">鼠标点的是画布上哪一格？</ChapterLink>
  <ChapterLink num="22" href="22-loop">没人按键时，程序在做什么？</ChapterLink>
  <ChapterLink num="23" href="23-preview">把一帧界面保存成纯文本</ChapterLink>
</ChapterNav>

不妨让程序多留三秒，问问它[等不等得到一个 A](./18-input-mode.md)。为了省掉敲回车的麻烦，咱们要改 Linux 的终端设置。笔者可不想每次试完程序都得重新开个窗口，所以还得看看[半路返回时谁负责恢复](./19-session.md)。

等收到了字节，麻烦才刚开始。一个[「中」字](./20-decoder.md)可能分三回读，方向键和[鼠标报告](./21-mouse.md)的开头又长得一模一样。把它们认出来之后，咱们写个小面板，数一数您敲了几次回车。请您让它静一会儿，别敲键盘，光拖动窗口的边缘，看看[程序什么时候有空更新尺寸](./22-loop.md)。

等面板肯一直陪您待在终端里了，笔者又想请它[只画一帧就退出](./23-preview.md)。这样往后写 [TinyScope](../05-scope/index.md)，哪怕手头的终端放不下，也能把指定大小的画面存下来慢慢看。

[回到 CppTUI](../index.md)
