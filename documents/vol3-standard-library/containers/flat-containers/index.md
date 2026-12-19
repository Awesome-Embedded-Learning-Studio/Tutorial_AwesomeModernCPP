---
title: "flat 容器：标准库的 flat_map 与 flat_set"
sidebar_order: 11
---

# flat 容器：标准库的 flat_map 与 flat_set

C++23 给标准库添了四个有序关联容器，它们把数据排在连续数组上，分别是 `flat_map`、`flat_set`、`flat_multimap` 和 `flat_multiset`。数据挨着排，查找就能走二分。代价是插入删除要挪动元素，迭代器也像 `vector` 那样说失效就失效。[新标准容器](../10-new-containers-cpp23-26)那一篇只给了它们一节概览，这里咱们把标准库这一版专门讲一遍。

这个专题一半讲怎么用，一半讲它为什么长成这样。来历、查找为什么快、增删为什么慢、键和值为什么分开放、为什么做成适配器，这几个问题的答案大多写在提案 P0429 和 P1222 的修订记录里，咱们对着提案原文和实测读。

卷九另有一套从 Chromium 源码读 flat_map 的系列，讲的是别人怎么实现。咱们这里讲的是标准库自带的 flat_map，您两边对照着看就行。

## 实验环境

各篇里的程序和输出都是同一套环境跑出来的：g++ 16.2.1，标准库是 libstdc++，编译加 `-std=c++23`，计时的程序再加 `-O2`。正文里只保留实现名，而且只在结果依赖它的时候，比如“在 libstdc++ 上编不过”。编译器版本和选项不再每篇重复，您要复现的时候对着这里配就行。

<ChapterNav variant="sub">
  <ChapterLink href="01-history-of-flat-containers">flat 容器的来历</ChapterLink>
  <ChapterLink href="02-why-flat-containers">为什么要有 flat 容器</ChapterLink>
  <ChapterLink href="03-why-lookup-is-fast">查找为什么快</ChapterLink>
  <ChapterLink href="04-why-insert-is-slow">增删为什么慢</ChapterLink>
  <ChapterLink href="05-four-flat-containers-usage">flat 容器怎么用：flat_map、flat_set 与 multi 版本</ChapterLink>
  <ChapterLink href="06-why-keys-values-split">键和值为什么分两条数组</ChapterLink>
  <ChapterLink href="07-flat-map-vs-map-differences">flat_map 跟 map 不一样的地方</ChapterLink>
  <ChapterLink href="08-why-container-adaptor">为什么做成适配器</ChapterLink>
  <ChapterLink href="09-custom-underlying-container">换掉 flat 容器的底层容器</ChapterLink>
</ChapterNav>
