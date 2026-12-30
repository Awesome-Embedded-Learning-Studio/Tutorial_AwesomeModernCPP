---
title: "算法里多做的工作"
sidebar_order: 5
---

# 算法里多做的工作

标准库的算法各有各的复杂度，挑错了算法，多做的功编译器不会替咱们省。

- [从一千万个数里挑最大的 10 个，全排序多比了多少次？](17-full-sort-for-top-k.md)
- [查了二十万次，每次都从头遍历：查询多少次才值得建索引](18-linear-scan-vs-index.md)
- [批量删除元素，循环里调 erase 搬了五亿回：erase-remove 惯用法省下的功](19-erase-in-loop.md)
- [辅助函数里藏着一个遍历，外层又循环了一遍：O(n) 里面套着 O(n)](20-hidden-loop-in-helper.md)
- [给一百万个键建索引：map 和排序 vector 各申请了多少内存](21-index-build-cost.md)
- [同进程传结构体：一百万次 JSON 往返共约 163 毫秒](22-format-round-trip.md)
