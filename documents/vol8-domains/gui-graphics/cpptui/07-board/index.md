---
title: "7. TinyBoard：表单与窗口"
description: "在终端里做一张开发板配置表，改工程名、翻芯片列表、拖动记录窗，看看同一个按键在不同地方交给谁。"
chapter: 7
order: 0
sidebar_order: 7
platform: host
tags: [host, cpp-modern, intermediate, 实战]
---

# 7. TinyBoard：表单与窗口

您给工程起名叫 `QEMU`，刚敲了个 `Q`，配置程序就退出了。这事要怪谁？[前面写滑块](../06-widgets/36-slider.md)的时候，笔者还特意在底下提醒您，按 `Q` 就能退出呢。

咱们来做张开发板配置表，名字就叫 TinyBoard。没有板子也能跟着写，芯片和外设都用模拟数据。您在 [CppTUI 首页](../index.md)见过的成品还有配色和更多操作，这里先用自己的 `~/my-tui` 工程把下面这张表写到能用。

<ChapterNav variant="sub">
  <ChapterLink num="37" href="37-form">给 TinyBoard 排出一张配置表单</ChapterLink>
  <ChapterLink num="38" href="38-editing">选中一个汉字，该替换哪几个字节？</ChapterLink>
  <ChapterLink num="39" href="39-scrolling">列表滚远了，选中的那一行还在吗？</ChapterLink>
  <ChapterLink num="40" href="40-modal">确认框外的按钮，为什么点不动？</ChapterLink>
  <ChapterLink num="41" href="41-drag-window">移动和缩放窗口时，谁处理 Esc？</ChapterLink>
  <ChapterLink num="42" href="42-snapshot">进度条还在走，工程名已经改了</ChapterLink>
  <ChapterLink num="43" href="43-whitespace">表单上哪些框线可以去掉？</ChapterLink>
</ChapterNav>

## 趁着进度条还没走完

把终端开到至少 68 列、24 行。您可以从[把滑块搬到表单里](./37-form.md)开始，等[工程名能编辑了](./38-editing.md)，再来打一次 `QEMU`。这时候您还能把鼠标挪到旁边[翻一翻芯片列表](./39-scrolling.md)，一个字都不耽误。

等[确认框弹出来](./40-modal.md)，同一块地方就不让您改了。换成记录窗又行，您甚至能[把窗拖到工程名上面](./41-drag-window.md)。这两篇的网页里各放了一扇小窗，手边没开终端也可以试。

笔者最想请您试的倒是[按下确认以后那几秒钟](./42-snapshot.md)。进度条还在走，您就把工程名改掉。等它走完，再补一个 `q`。如果您还能接着打字，记录里留下的又是刚才确认过的名字，这张表才算记住了您交代的事。最后[换几种版式](./43-whitespace.md)，看看哪些横线可以省掉，哪一条横线得留给鼠标拖。

配置里填了采样频率，样本可还没来。接下来写 [TinyMonitor](../08-monitor/index.md)，咱们让终端自己动起来，看看没按键的时候，仪表盘该在什么时候往前画一个点。
