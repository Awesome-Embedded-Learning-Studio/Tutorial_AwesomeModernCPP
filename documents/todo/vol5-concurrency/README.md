# 卷五：并发编程

> 本仓 TODO 的一个分区，从 [TODO.md](../index.md) 的分区表点进来。

这一分区管卷五（`documents/vol5-concurrency/`，65 篇，七个 chapter 加 cookbook）。本卷是全仓「打磨中」最集中的一个，ch02 到 ch07 和 cookbook 的 56 篇全部标着 polishing。新增篇目来自六月规划的 I1 到 I10。

| 条目 | 状态 | 验证到哪一层 | 备注 |
|---|---|---|---|
| 逐篇审过 56 篇「打磨中」的正文 | 进行中 | 草稿 | frontmatter 的 `current_status.variant` 是 `polishing`，自述是 LLM 初稿。只有 ch01 的 1 篇不在此列。审过的把标记摘掉 |
| 结构化并发设计原则一篇 | 未开始 | | 六月规划 I2，原文判断是最高价值增量，为 Sender/Receiver 铺垫 |
| Hazard Pointer 完整实现一篇 | 未开始 | | 六月规划 I1。`<hazard_pointer>` 已进 C++26，GCC 16 支持表是空的，写时核 |
| Epoch-Based Reclamation 一篇 | 未开始 | | 六月规划 I1b，与 HP 并列的两种无锁内存回收 |
| Sender/Receiver 实战入门 | 未开始 | | 六月规划 I5。`std::execution` 已进 C++26，编译器支持要核 |
| Sanitizer 组合策略、高级并发性能测试 | 未开始 | | 六月规划 I3、I4，扩展现有的调试和 benchmark 文章 |
| async_scope 与结构化并发实战 | 未开始 | | 六月规划 I6，依赖 Sender/Receiver 那篇 |
| Coroutine Task Type | 未开始 | | 六月规划 I7，远期候选，P3552 |
| RCU 导览、Atomic Reduction、并发模式参考卡 | 未开始 | | 六月规划 I8 到 I10，远期候选。`<rcu>` 已进 C++26 |
| 给 cppcoro 的两处引用补一句「长期没维护」 | 未开始 | | vcpkg 2026-05 移除了 cppcoro。`chapter07-coroutines/04-task-type.md` 第 347 行和 `cookbook/b-topics/09-channel-csp.md` 第 780 行，不用删，补一句 |

状态只有四种：未开始、进行中、完成、挂起。完成的条目留着，不删，历史看提交记录。「验证到哪一层」按本仓的梯队写：草稿、审过、发布。

## 交接

- 交出去：卷九的 TaskRunner 主线和工业级并发专题（Asio、Folly）都依赖本卷成熟，见 `../vol9-open-source-project-learn/`。
