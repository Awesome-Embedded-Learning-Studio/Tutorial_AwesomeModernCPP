---
title: "没有达到预期的优化"
sidebar_order: 6
---

# 没有达到预期的优化

有些写法看着像优化，实测下来省下的是小头，多付的是大头。

- [一千个连接，每个缓冲区都开到 1 MB：省下的几次扩容换不回 1 GB 的常驻内存](23-max-buffers-everywhere.md)
- [到处加 inline，编译时间翻了一倍：头文件里的函数体每个 TU 都要编一遍](24-inline-everywhere.md)
- [一千万次操作，虚函数和模板加 switch 各花了多少时间](25-virtual-vs-template-dispatch.md)
- [主线程更新了配置，为什么四个工作线程还读到旧值](26-cache-invalidation-per-layer.md)
- [局部耗时减半，整个请求能快多少：用 Amdahl 定律估算](27-local-speedup-not-global.md)
