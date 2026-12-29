---
title: "8. TinyMonitor：动态仪表盘"
description: "从一根转动的小表针写到四路仪表盘，看看采样时刻、图表刻度和终端尺寸分别怎样影响眼前的曲线。"
sidebar_order: 8
platform: host
tags: [host, cpp-modern, intermediate, 实战]
---

# 8. TinyMonitor：动态仪表盘

如果您刚从 [CppTUI 首页](../index.md)过来，可以直接去[玩一玩 TinyMonitor](./49-monitor.md)。笔者把它停在第 241 笔了。您换一下时间窗，看看上面那行电流读数和图底下的平均电流，哪个跟着变了？

要是您刚写完 [TinyBoard](../07-board/43-whitespace.md)，手边那个 `~/my-tui` 就够用。咱们还在这个工程里写，四路读数都由程序模拟，不用接板子。

<ChapterNav variant="sub">
  <ChapterLink num="44" href="44-tick">画了两次，等待动画该转几格？</ChapterLink>
  <ChapterLink num="45" href="45-samples">每秒采十次，一秒的曲线上有几个点？</ChapterLink>
  <ChapterLink num="46" href="46-scale">同一批采样，为什么两幅图看起来不一样？</ChapterLink>
  <ChapterLink num="47" href="47-braille">在一个盲文字符里画八个点</ChapterLink>
  <ChapterLink num="48" href="48-gaps">少了一段采样，折线该在哪里断开？</ChapterLink>
  <ChapterLink num="49" href="49-monitor">暂停 TinyMonitor，为什么还能切换时间窗？</ChapterLink>
  <ChapterLink num="50" href="50-narrow">仪表盘只剩三十列，保留什么？</ChapterLink>
</ChapterNav>

等第一笔读数的时候，总得让人知道程序还在工作。咱们从[一个会转的等待符号](./44-tick.md)写起，看看为什么拖动窗口不该让它转得更快。等有了读数，笔者想画出过去一秒的曲线，却发现[十个数排在一起只跨了九个间隔](./45-samples.md)。

横轴有了着落，纵轴也得挑。您拿[同一个峰换两把刻度画一画](./46-scale.md)，就知道看图的时候为什么要问一句「从多少开始算的」。右边的小图用一行方块就能画，主图却要画一条细线。为此咱们要借用[盲文图案里的八个点](./47-braille.md)，还得告诉画线的程序，[在没有读数的地方把笔抬起来](./48-gaps.md)。

最后把这几样东西装进仪表盘，试试[把窗口缩到三十列](./50-narrow.md)。再往下，连按 `Q` 退出这件事也有了用处。您写好的仪表盘正好可以交给[一对伪终端](../09-integration/51-restore.md)，看看程序有没有把光标还回来。
