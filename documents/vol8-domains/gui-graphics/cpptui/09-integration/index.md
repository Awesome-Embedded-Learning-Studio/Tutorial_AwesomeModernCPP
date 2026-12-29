---
title: "9. 同一套框架，再写一个程序"
description: "拿一次按键试试终端和控件各管哪一段，再给配置器画历史图，给自己的构建任务写一个独立的查看器。"
chapter: 9
order: 0
sidebar_order: 9
platform: host
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
cpp_standard: [23]
---

# 9. 同一套框架，再写一个程序

您把[仪表盘](../08-monitor/50-narrow.md)关掉，回到命令行，敲一个 `Q`。刚才它能让整个程序退出，现在却只在光标前面添了一个字母。笔者想借您这个终端，看看咱们写的程序临走前做了什么。

<ChapterNav variant="sub">
  <ChapterLink num="51" href="51-restore">用伪终端检查退出后的屏幕和输入</ChapterLink>
  <ChapterLink num="52" href="52-portable">让不同系统把按键交给同一份界面代码</ChapterLink>
  <ChapterLink num="53" href="53-replay">把一次操作变成能反复运行的测试</ChapterLink>
  <ChapterLink num="54" href="54-reuse">让配置器借用仪表盘的画法</ChapterLink>
  <ChapterLink num="55" href="55-task-viewer">用自己的框架做一个构建任务查看器</ChapterLink>
  <ChapterLink num="56" href="56-beyond-terminal">咱们写的框架，离日常使用还有多远？</ChapterLink>
</ChapterNav>

咱们还在 `~/my-tui` 里接着写。头一回[请程序替您按键](./51-restore.md)，得给它单独开个终端。可等咱们想查一下关掉 MOSI 以后，焦点有没有挪回 SCK，连终端也用不上了。中间省掉的那一段，正好是[换个系统读键盘](./52-portable.md)时要操心的地方。您也可以直接去 [TinyScope 里录一段操作](./53-replay.md)，试试看少按最后一个键，程序能不能发现。

写了好几回界面，笔者还挺想知道，把这几个程序里的东西换着用会怎么样。仪表盘右边的小图，拿来给[配置器画最近用过的采样频率](./54-reuse.md)，连绘图函数都不用改。可要是咱们另起一个[构建任务查看器](./55-task-viewer.md)，给它加个「隐藏已完成的任务」，选中项怎么莫名其妙换了一个？咱们拿着这张任务表，[看看 Qt、Dear ImGui 和 LVGL 各自能替咱们做些什么](./56-beyond-terminal.md)。

您要找前面几个程序的画面和参考工程，可以回到 [CppTUI 项目导读](../index.md)。
