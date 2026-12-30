---
title: "难以维护的接口"
sidebar_order: 9
---

# 难以维护的接口

接口的形状决定了改一处要动多少地方，每篇都拿两版接口追加同一项需求来比。

- [给 open 的六个布尔参数再加一个必填开关，为什么得改十二处调用？](38-boolean-parameter-explosion.md)
- [让 connect 返回 Connected，为什么不能直接在 Connection 上调 send？](39-call-order-contract.md)
- [一个函数，三种报告错误的方式同时用：调用方该信哪个](40-three-ways-to-report-error.md)
- [新增一个枚举值，为什么要改十几个地方：switch 扩散和属性表](41-enum-value-spreads.md)
- [改一个公共头里的函数，为什么要重编 21 个源文件？](42-header-change-rebuilds-world.md)
