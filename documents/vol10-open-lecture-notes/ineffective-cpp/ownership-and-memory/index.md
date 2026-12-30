---
title: "所有权与内存"
sidebar_order: 4
---

# 所有权与内存

谁管着对象、管到什么时候，C++ 把这件事交给了咱们，智能指针是咱们的工具，可用错了地方也是白费。

- [到处用 shared_ptr，可没人真的共享所有权:按值传参的引用计数](13-shared-ptr-everywhere.md)
- [把成员都改成指针，对象小了复制却贵了八倍](14-members-as-pointers.md)
- [业务用完了，缓存还攥着：只加不减的 map 涨到十倍](15-cache-never-evicts.md)
- [为小对象加了对象池，反而慢了四十八倍](16-object-pool-overhead.md)
