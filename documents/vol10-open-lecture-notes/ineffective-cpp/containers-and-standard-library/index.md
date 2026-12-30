---
title: "容器与标准库"
sidebar_order: 1
---

# 容器与标准库

标准库的容器和算法各带着自己的默认约定，顺着约定写的代码是很顺手的，咱们误会了约定就会白白多做工作。这一组案子围着 `unordered_map`、`vector` 这样的常用组件转。每案的配套代码都在仓库 `code/volumn_codes/ineffective-cpp/` 下的独立目录里。

- [缓存命中了，为什么还在加载数据:try_emplace 的第二个参数](01-try-emplace-loads-on-hit.md)
- [每次插入前都 reserve，为什么反而更慢](02-reserve-before-every-insert.md)
- [只想查一个键，查询完容器变大了：operator[] 的隐式插入](03-operator-bracket-inserts.md)
- [在 map 上用 std::find_if，一万条线性扫了六百倍](04-generic-find-vs-member-find.md)
