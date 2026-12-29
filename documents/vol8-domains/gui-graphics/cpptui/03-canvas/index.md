---
title: "3. 画布和差量渲染"
description: "从占四列的“时钟”画到四路 SPI 波形，看看一张画布怎样记住文字的位置，又怎样让终端只改动其中一个字。"
sidebar_order: 3
platform: host
tags: [host, cpp-modern, intermediate, 实战]
---

# 3. 画布和差量渲染

上回[排好读数](../02-text/12-alignment.md)，笔者给「时钟」留了八列。现在我想在读数上面画一条竖线，恰好穿过「时」字的右半边。麻烦了，拼这一行文字的时候，可没人告诉过我哪一个字节叫作「右半边」呀。

<ChapterNav variant="sub">
  <ChapterLink num="13" href="13-cells">往“时”字的右半格写一个 A</ChapterLink>
  <ChapterLink num="14" href="14-full-frame">让终端画出整张画布</ChapterLink>
  <ChapterLink num="15" href="15-delta">画面没变，还要再发一遍吗？</ChapterLink>
  <ChapterLink num="16" href="16-repaint">改颜色、换宽字和缩放后的重画</ChapterLink>
  <ChapterLink num="17" href="17-signals">在终端画出四路模拟波形</ChapterLink>
</ChapterNav>

竖线暂且画短一点，拿一个 `A` 来替它。咱们就在 `~/my-tui` 里给「时钟」画四个格子，看看[覆盖其中一格](./13-cells.md)要动到旁边的几个字。等您能把这四格从内存里读出来，再让[终端照着画一遍](./14-full-frame.md)。

笔者故意让程序画了两遍。您要是只看屏幕，恐怕还真不好分辨它画了几回。可[把送出去的字节数一数](./15-delta.md)，就知道重复画一次要多写多少东西了。等把这笔开销省下来，您再试试[只改颜色、把汉字换成字母](./16-repaint.md)，看看有没有把该画的也省掉。

至于那条竖线，等[画 SPI 波形](./17-signals.md)的时候，时钟每翻转一次就得画一条。画完了，您大概想按个键把其中一路关掉。那得请[终端把按键交给程序](../04-events/index.md)了。

[回到 CppTUI](../index.md)
