---
title: "6. TinyCounter：控件与布局"
description: "从按下到松开，跟着计数器的一次点击认识控件树、焦点、捕获和布局。"
sidebar_order: 6
platform: host
tags: [host, cpp-modern, intermediate, 实战]
---

# 6. TinyCounter：控件与布局

您打算在终端里放个按钮。写个 `[ 加一 ]` 不就行了？给这几个字圈一块能点的地方，点中了就给计数加一。咱们给通道做开关的时候，差不多就是这么干的。那笔者这回怎么还打算给它专门写个 `Button`？咱们先聊聊[每次重画以后，还得留住哪些东西](./29-widget-state.md)。

<ChapterNav variant="sub">
  <ChapterLink num="29" href="29-widget-state">每次都重新画，为什么还得留着按钮？</ChapterLink>
  <ChapterLink num="30" href="30-ownership">按钮归谁管，计数又归谁管？</ChapterLink>
  <ChapterLink num="31" href="31-capture">在加一上按下，在清零上松手</ChapterLink>
  <ChapterLink num="32" href="32-counter">用 Tab 和回车操作 TinyCounter</ChapterLink>
  <ChapterLink num="33" href="33-flex">多加一个按钮，剩余的宽度怎么分？</ChapterLink>
  <ChapterLink num="34" href="34-clipping">把文字画在自己的区域里</ChapterLink>
  <ChapterLink num="35" href="35-half-block">用一个字符画出上下两盏灯</ChapterLink>
  <ChapterLink num="36" href="36-slider">松手提交还是按 Esc 撤销？</ChapterLink>
</ChapterNav>

## 两个按钮够不够用

咱们接着 [TinyScope](../05-scope/index.md) 的工程写。请把逻辑分析仪的头文件留好，按键测试还要用。新程序叫 TinyCounter，它的工作比逻辑分析仪简单得多，起初[只管一个数](./30-ownership.md)。

要看[按下和松手](./31-capture.md)分别交给了谁，摆两个按钮正合适。等到[用 Tab 移动焦点](./32-counter.md)，问题来了。您站在「加一」上，往前走是「清零」，往后走还是「清零」。笔者要是把两个方向写反了，您看得出来吗？

咱们干脆再[添一个「加十」](./33-flex.md)。这一添，得重新分配整行的宽度，还要管好[放不下的文字](./34-clipping.md)。写到这里，您想换换口味的话，可以借画布[画个小图标](./35-half-block.md)。等咱们回到鼠标上，还有个[拖出框再松手也能改数的滑块](./36-slider.md)，下一站的 [TinyBoard](../07-board/index.md) 正好用得上。

[回到 CppTUI 首页](../index.md)
