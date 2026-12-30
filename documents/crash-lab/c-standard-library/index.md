---
title: "标准库"
sidebar_order: 3
---

# 标准库

标准库的组件各带着几条默认的约定，代码编译是通过的，约定没守住的时候就出事了。这里有四案，两案看循环里的迭代器和排序时的比较器，另外两案看线程忘了 `join` 和线程函数里抛出异常的情况。每案的配套代码都在仓库 `code/volumn_codes/crash-lab/` 下的独立目录里。

- [13 · 循环还没走完，脚下的数组换了地方:范围 for 里 push_back](13-push-back-in-range-for.md)
- [14 · 一个没人管的线程，把整个进程带走了:std::thread 忘了 join](14-thread-forgot-join.md)
- [15 · 排完序首元素变成 0:sort 的比较器写成了小于等于](15-sort-comparator-lte.md)
- [16 · try 包着 join，异常还是把进程带走了：线程函数里抛了异常](16-exception-in-thread.md)
