# 卷四：高级主题

> 本仓 TODO 的一个分区，从 [TODO.md](../index.md) 的分区表点进来。

这一分区管卷四（`documents/vol4-advanced/`，54 篇，四个子目录）。年度范围里不重写本卷，条目是六月规划还没落地的新增篇目，外加 lib-selection.md 提议的 Eigen 案例。

| 条目 | 状态 | 验证到哪一层 | 备注 |
|---|---|---|---|
| 盘点六月规划的 I1 模板系列重写到哪了 | 未开始 | | 11-26 的核对说四个子目录已有 48 篇文章，而六月规划写的是「0 篇正文」。先对出哪些阶段已写、哪些没有，再定今年做不做 |
| Modules 深入四篇 | 未开始 | | 六月规划 I3：原理与动机、模块接口与实现单元、import std 与标准库模块、迁移策略与常见陷阱。编译与链接卷已有 Module 导入的新段落（#362），别重复 |
| Ranges 进阶五篇 | 未开始 | | 六月规划 I4：Range 概念与类别体系、Sentinel 与 borrowed range、Projections、性能与陷阱、C++23 新特性 |
| C++23/26 前沿特性按就绪度分级 | 未开始 | | 六月规划 I5。GCC 16.1 已实现 Pack Indexing、Reflection、Contracts、Expansion statements。已有 `06-static-reflection-basics.md`，和规划里的 T24 重叠，先核 |
| Eigen 案例放第三阶段末 | 挂起 | | lib-selection.md 的提议（T19、T21 之后），前置是四个子目录 48 篇先定去留。等你审 `../vol7-engineering/lib-selection.md` 时定 |

状态只有四种：未开始、进行中、完成、挂起。完成的条目留着，不删，历史看提交记录。「验证到哪一层」按本仓的梯队写：草稿、审过、发布。

## 交接

- 交出去：模板读到一定程度想去真实库里看的，去卷九。矩阵运算去卷八的科学计算子域（待建，见 `../vol8-domains/`）。
