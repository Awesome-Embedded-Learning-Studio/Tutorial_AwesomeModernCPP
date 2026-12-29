---
title: "5. TinyScope：通道和波形"
description: "高亮从 MOSI 挪回 SCK，为什么波形没回来？给逻辑分析仪接上键盘、通道开关和分隔线。"
sidebar_order: 5
platform: host
tags: [host, cpp-modern, intermediate, 实战]
---

# 5. TinyScope：通道和波形

您还记得咱们一开始打印的那行 `通道  3/4` 吗？笔者把它贴给您，请您帮忙把关掉的那一路打开。您打算开哪一路？

光看这行字，谁也答不上来。现在手里有了[四路模拟波形](../03-canvas/17-signals.md)，旁边正好能放四个开关。咱们用它们写个小小的逻辑分析仪 TinyScope，在终端里挑自己想看的信号。模拟数据已经写在程序里了，不用接开发板。

<ChapterNav variant="sub">
  <ChapterLink num="24" href="24-channels">高亮移走了，为什么通道还关着？</ChapterLink>
  <ChapterLink num="25" href="25-hit-test">点击通道名还是分隔线？</ChapterLink>
  <ChapterLink num="26" href="26-splitter">拖到一半按 Esc，分隔线回到哪儿？</ChapterLink>
  <ChapterLink num="27" href="27-themes">给 TinyScope 换一套配色</ChapterLink>
  <ChapterLink num="28" href="28-keyboard">关掉颜色、放下鼠标，再操作一次逻辑分析仪</ChapterLink>
</ChapterNav>

## 那条竖线也能用鼠标拖吗？

在 [CppTUI 首页](../index.md)看到的成品里可以。咱们自己写的这一版，起初连通道名都还点不动。您可以接着[能预览画面的工程](../04-events/23-preview.md)往下写，先让方向键和空格[管好这四个开关](./24-channels.md)。等到[用鼠标点通道](./25-hit-test.md)的时候，笔者特意把画竖线的那一列留了出来。

等您[拖着分隔线](./26-splitter.md)把左栏缩窄，原来能写下「MOSI 发送」的地方，可能就剩下 MOSI 了。幸亏名字和波形的颜色还能对上。可要是有人[换了套配色](./27-themes.md)，把四条线都画成同一种颜色呢？咱们最后[只用键盘操作一次](./28-keyboard.md)，把这几下按键写进测试，看看它能不能发现画面上少了一枚小箭头。

TinyScope 里的四个开关都在干同一件事。到了 [TinyCounter](../06-widgets/index.md)，咱们只放两个长得差不多的按钮，一个让数字加一，另一个可得把它清零。
