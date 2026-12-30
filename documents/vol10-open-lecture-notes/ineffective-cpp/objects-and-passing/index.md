---
title: "对象与传参"
sidebar_order: 3
---

# 对象与传参

对象的复制、移动和传递是 C++ 最容易多干活的地方，咱们写的时候觉得理所当然，量一下才知道多做了什么。

- [返回值加了 std::move，反而多了一次移动：NRVO 被禁掉了](09-move-on-return-disables-nrvo.md)
- [对 const 对象调 std::move，走的是复制构造](10-move-on-const-copies.md)
- [只读一个字段，复制了整个对象：范围 for 的循环变量按值接](11-copy-per-iteration.md)
- [写了析构就得多写四个：三法则、五法则、零法则](12-rule-of-five-vs-zero.md)
