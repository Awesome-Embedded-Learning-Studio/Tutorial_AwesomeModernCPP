---
title: "字符串与缓冲区"
sidebar_order: 2
---

# 字符串与缓冲区

字符串的拼接、格式化和参数传递都藏着看不见的分配，咱们看着一行日志、一个拼接，背后可能藏着几十次内存操作了。

- [日志关着，参数还是算了三千次：函数参数在调用之前求值](05-log-args-evaluated-when-disabled.md)
- [拼一条日志，申请了三回内存：用 + 连接 string 的隐形代价](06-log-concat-allocations.md)
- [解析日志只取两个字段，为什么把每个字段都拷了一份？](07-parse-copies-every-field.md)
- [每行日志都匹配同一个模式，正则对象也得每回都构造吗？](08-regex-constructed-every-match.md)
