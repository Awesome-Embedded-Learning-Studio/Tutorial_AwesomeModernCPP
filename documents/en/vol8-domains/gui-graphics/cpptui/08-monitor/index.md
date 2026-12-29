---
title: "8. TinyMonitor: A Live Dashboard"
description: "We'll go from one spinning needle to a four-channel dashboard and see how sample timing, chart scales, and terminal dimensions each affect the curve in front of us."
sidebar_order: 8
platform: host
tags: [host, cpp-modern, intermediate, 实战]
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/08-monitor/index.md
  source_hash: 3214c7a28ab60929f039080c95a98c85f3f703d75aa548135aa13e810274489e
  translated_at: '2026-12-29T06:18:59+00:00'
  engine: anthropic
  token_count: 446
---

# 8. TinyMonitor: A Live Dashboard

If you've just come from the [CppTUI home page](../index.md), you can go straight to [playing with TinyMonitor](./49-monitor.md). I've paused it at sample 241. Change the time window and see which number changes with it, the current reading at the top or the mean current below the chart.

If you've just finished [TinyBoard](../07-board/43-whitespace.md), the `~/my-tui` you have handy is all you need. We'll keep working in this project. The program simulates all four channels, so there's no need to hook up a board.

<ChapterNav variant="sub">
  <ChapterLink num="44" href="44-tick">Two Redraws: How Far Should the Spinner Turn</ChapterLink>
  <ChapterLink num="45" href="45-samples">Ten Samples a Second: How Many Points on a One-Second Curve</ChapterLink>
  <ChapterLink num="46" href="46-scale">Why the Same Samples Look Different on Two Charts</ChapterLink>
  <ChapterLink num="47" href="47-braille">Drawing Eight Dots in One Braille Character</ChapterLink>
  <ChapterLink num="48" href="48-gaps">Where to Break the Line When Samples Go Missing</ChapterLink>
  <ChapterLink num="49" href="49-monitor">Why We Can Still Switch Time Windows While TinyMonitor Is Paused</ChapterLink>
  <ChapterLink num="50" href="50-narrow">What to Keep When the Dashboard Is Down to Thirty Columns</ChapterLink>
</ChapterNav>

While we wait for the first reading, we ought to let people know the program is still working. We'll start with [a spinning wait indicator](./44-tick.md) and see why dragging the window shouldn't make it spin faster. Once we have readings, I'd like to plot the past second, but it turns out [ten values in a row span just nine intervals](./45-samples.md).

With the horizontal axis settled, we need to pick a vertical scale too. Try [drawing the same peak on two scales](./46-scale.md) and you'll see why it's worth asking “Where does the scale start?” when you read a chart. One row of blocks will do for the little charts on the right, but the main chart needs a thin line. For that we'll borrow [the eight dots in a Braille pattern](./47-braille.md) and tell the line drawing code to [lift the pen where we don't have a reading](./48-gaps.md).

Finally we'll put all of this into a dashboard and try [shrinking the window to thirty columns](./50-narrow.md). After that, even pressing `Q` to quit will serve a purpose. We can hand the dashboard you've just written to [a pseudoterminal pair](../09-integration/51-restore.md) and see whether the program gives us our cursor back.
