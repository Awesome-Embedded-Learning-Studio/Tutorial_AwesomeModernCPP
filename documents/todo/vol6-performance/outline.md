---
title: "卷六性能优化重写盘点"
status: draft
created: 2026-12-11
assignee: charliechen
---

# 卷六性能优化重写盘点

本文件是重写大纲的盘点稿。用户 2026-12-11 定下卷六是明年三卷重写之一，重写的动机、范围和新脊柱还没定。这里先把现有资产和能看见的缺口盘清，待定事项第一条就是动机，等用户答了再写方案和工作顺序。

## 定位（现状）

卷首写的脊柱是：先正确、先测量、按瓶颈部位归因与优化（TMA 四桶）、落到 C++ 抽象的性能成本。总命题是 efficiency 不等于 performance。2026-07-03 按八章结构稳定，最近一次实质改动 2026-09-27（#269）。

## Current Assets

38 篇（不含 index），八章：

| 章 | 篇数 | 篇目 |
|---|---|---|
| ch00 performance-mindset | 5 | efficiency-vs-performance、from-correctness-to-performance、asan-family-and-memory-safety、memory-safety-asan-valgrind、sanitizer-toolchain-and-memory-safety |
| ch01 benchmark-methodology | 6 | why-microbenchmarks-lie、credible-microbenchmark、pitfalls-and-env、statistics-and-reporting、production-and-ci、methodology-reference |
| ch02 cpu-microarchitecture | 4 | memory-hierarchy、cacheline-and-locality、pipeline-ilp-branch、tlb-hugepage-and-cpu-families |
| ch03 attribution-methodology | 4 | use-and-roofline、tmam-and-hw-sampling、flamegraph-perf、walkthrough |
| ch04 tuning-by-bottleneck | 7 | backend-memory、loop-and-compute、types-and-arithmetic、inline-devirt-compiler、simd、branch-branchless、frontend-pgo |
| ch05 multicore-performance | 3 | false-sharing、numa-scaling、locks-vs-lockfree |
| ch06 cpp-abstraction-cost | 5 | virtual-devirtualization、exceptions-zero-cost、std-function-sbo、abstraction-cost-cheatsheet、rvo-move |
| ch07 compiler-and-size | 4 | opt-levels-and-blockers、lto-pgo、linking-and-compilers、size-optimization |

- 没有一篇标 polishing。英文镜像 38 / 38。
- 六月规划的十三篇大纲里，perf 与火焰图（03-03）、Valgrind（ch00 的 04）、SIMD（04-05）、编译器优化（04-04、07-01、07-02）已有落点。汇编阅读与 Compiler Explorer、AVX 与 AVX2 intrinsics、代码示例索引与使用指南三块在目录里找不到对应篇目。
- 六月规划要求十四个 Compiler Explorer 的 host 与 ARM 双平台示例全部被文章索引，索引篇没写。

## Gaps（能看见的）

- 汇编阅读入门、AVX intrinsics 两块六月规划有、目录里没有。嵌入式 DSP 归卷八，不补。
- `04-05-simd.md` 第 111 到 113 行的展望写的是 `<experimental/simd>`，GCC 16 的 libstdc++ 已有 `std::simd`。
- 代码示例索引篇没写，十四个双平台示例有多少被文章引用要数。
- 重写的动机不在任何文件里。过时、太深、结构不对、还是想换脊柱，只有用户知道。

## Scope（待动机定）

三种动机对应三种范围：

- 过时：只更新版本相关的内容（std::simd、PGO 流程、工具版本），不重排。
- 结构不对：篇目重排，正文打磨，示例核对。
- 换脊柱：逐篇推倒，篇幅和顺序都重定。

## Dependencies

- 待动机定。
- 卷七的构建、调试、 profiling 三章是本卷的工具前置，交叉链接要盘。
- 卷五的 locks-vs-lockfree 和本卷 ch05 重叠，分工要写清。

## Acceptance

- [ ] 待定事项第 1 条有答案，本文件补上方案和工作顺序，从盘点稿转成大纲。
- [ ] 以下各项待方案定了再补。

## 待定事项

1. **为什么重写。** 本文件的第一条。答了再写方案和工作顺序。
2. **重写到哪一层。** 篇目重排还是逐篇推倒。
3. **新脊柱是什么。** 保留「先正确、先测量、按瓶颈归因」，还是换。
4. **汇编阅读与 AVX 两块补不补。**
5. **代码示例索引篇写不写。**
