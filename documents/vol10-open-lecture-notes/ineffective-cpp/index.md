---
title: "Ineffective C++"
description: 看着合理、能编译也能跑的实现，逐案量出它多做了什么
sidebar_order: 3
---

# Ineffective C++

咱们在这里收的是看着合理、能编译、也能跑，却在多做工作或者给后续修改埋麻烦的实现。每篇拿的是一段代码，说清写它的人当时为什么这么写，量出它多做了什么，再给出改法和改法的边界。性能类的案子写明编译选项、数据规模和实测指标，调用次数和耗时要分开记录的。进程直接倒下的案子归[崩溃实验室](/crash-lab/)。

## 门类

- [容器与标准库](containers-and-standard-library/)
- [字符串与缓冲区](strings-and-buffers/)
- [对象与传参](objects-and-passing/)
- [所有权与内存](ownership-and-memory/)
- [算法里多做的工作](algorithms-extra-work/)
- [没有达到预期的优化](optimizations-missing-goal/)
- [并发与等待](concurrency-and-waiting/)
- [过度设计](over-engineering/)
- [难以维护的接口](hard-to-maintain-interfaces/)
- [综合案例](case-studies/)
