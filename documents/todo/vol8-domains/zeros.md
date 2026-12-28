# ZerOS 连载：审稿和源码互链

[连载首页](../../vol8-domains/embedded/zeros/index.md)按 ZerOS 提交顺序组织十站，原清单中有 19 篇草稿正在审读。以正文给出的提交为起点，并用 [ZerOS 仓库](https://github.com/Awesome-Embedded-Learning-Studio/ZerOS)核对，不能把教程首页的验证概述当成逐篇记录。

## 审读批次

新补的[内存池裸机实验](../../vol8-domains/embedded/zeros/01-heapless-memory/05-pool-on-blue-pill.md)以 [ZerOS 的内存修订](https://github.com/Awesome-Embedded-Learning-Studio/ZerOS/commit/b4a5daffe8d8e963c8e44ebbcd85da67a59c1175)为起点。示例在原有心跳程序中加入内存池测试，验证范围是交叉编译和 Renode 串口，实体开发板尚未验证。

每批交逐篇审读记录。记录关联的提交或标签、源码路径、可复跑命令和原始输出。把桌面单测、Renode、QEMU、开发板分别标明。对中间版本编不过或当前手边没有开发板的地方，写明限制、已有证据和真正能复跑的版本。只给审过的正文摘掉 `current_status.variant: polishing`。

- [ ] 审[调度器站](../../vol8-domains/embedded/zeros/03-first-scheduler/index.md)后 3 篇，从 PendSV 切换到丢失唤醒与中断唤醒。对照各节对应提交和唤醒实验输出。
- [ ] 审[信号量与互斥](../../vol8-domains/embedded/zeros/04-sync-and-inheritance/index.md) 2 篇和[上下文与内核服务](../../vol8-domains/embedded/zeros/05-context-economics/index.md) 3 篇。核对同步、队列和定时器示例给出的触发顺序。
- [ ] 审[公平与事件](../../vol8-domains/embedded/zeros/06-fairness-and-closure/index.md) 2 篇和[示例注册与自动检查](../../vol8-domains/embedded/zeros/07-api-and-ci/index.md) 2 篇。留下示例入口、可重跑的测试命令和结果。
- [ ] 审[性能测量](../../vol8-domains/embedded/zeros/08-performance-on-silicon/index.md) 3 篇。量值旁写清硬件、时钟、工具和观测方法，区分模拟器能复核的功能与只能从开发板日志核对的数字。
- [ ] 审[第二平台与发布](../../vol8-domains/embedded/zeros/09-second-board-and-release/index.md) 4 篇。核对 QEMU `mps2-an385`、栈水位、无周期节拍和 `v0.1.0` 对应的源码，不能把 QEMU 平台当作已测试的实体开发板。

## 两边找到同一个版本

- [ ] 为 29 篇建立教程路径到 ZerOS 标签或固定提交的映射，含早期已发篇目。逐条确认目标版本能打开，仓库内能找到对应文件。若原文涉及多个提交，写清每个提交对应哪段实验。
- [ ] 与 ZerOS 维护者核对反向入口。新增或改过的篇章从 ZerOS 同一能力处能回到教程，旧篇章也能找到同版代码。完成时附两端链接和核对记录，未获得对方入口的条目注明缺哪一侧。
