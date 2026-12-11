# 卷十：课程与演讲笔记

> 本仓 TODO 的一个分区，从 [TODO.md](../index.md) 的分区表点进来。

这一分区管卷十（`documents/vol10-open-lecture-notes/`，67 篇）。两个子目录：cppcon 是 CppCon 2025 的 32 篇笔记，cpu-book 35 篇全部标着 polishing。

| 条目 | 状态 | 验证到哪一层 | 备注 |
|---|---|---|---|
| 逐篇审过 cpu-book 35 篇「打磨中」的正文 | 进行中 | 草稿 | cpu-book 35 篇全部标 polishing，自述是 LLM 初稿 |
| 写 CppCon 2026 笔记：为什么本地能过，持续集成却过不了？ | 未开始 | | 首篇。读 Luis Caro Campos 的 [Works on My Machine, Works in CI](https://github.com/CppCon/CppCon2026/blob/main/Presentations/Works_on_My_Machine_Works_in_CI.pdf)。用卷七的 `greet` 示例复现一处工具版本差异，记录怎么定位、修正和复跑 |
| 写 CppCon 2026 笔记：一次优化，从猜测到复测 | 未开始 | | 读 Matt Godbolt 的 [What 25 Days of Optimisations Taught Me About Compilers](https://mattgodbolt.github.io/aoco-cppcon2026-talk/)。选一个改动，用固定输入重测，记录编译器版本、测试环境和改动前后的结果，再换一个编译器核对 |
| 写 CppCon 2026 笔记：第一次读 Chromium，从哪儿下手？ | 未开始 | | 读 Mike Shah 与 Chris Croft-White 的 [Code You Didn’t Write](https://github.com/CppCon/CppCon2026/blob/main/Presentations/Code_You_Didn%27t_Write.pdf)。对照 [Chromium 的线程与任务文档](https://chromium.googlesource.com/chromium/src.git/+/6f690bb325622a76b3d8d726483a195075a911c9/docs/threading_and_tasks.md)，从 `PostTask` 的调用点找到接口和一份相关测试。调度器实现留给卷九 |
| 选读 TinyML 公开课：桌面推理跑通以后，部署前还要查什么？ | 挂起 | | 下一批候选。读 Harvard 的 [Deploying TinyML](https://pll.harvard.edu/course/deploying-tinyml/2026-02)，整理 RAM、Flash 和推理时间的检查清单。原课用 Arduino 套件，不写成 STM32 移植教程，也不新增 TinyInferCpp 的板端验收 |
| 续写《CPU 眼里的 C/C++》：同一个函数在 x86-64 和 Cortex-M 上怎么传参和返回？ | 挂起 | | 下一批候选。沿用[现有的传参实验](../../vol10-open-lecture-notes/cpu-book/03-arguments-in-registers/index.md)，复跑 x86-64 版本，再用交叉编译检查 Cortex-M 的反汇编。分别记录目标架构、工具版本和观察结果 |

CppCon 2026 首批只做表中的前三篇，不排月份。每篇附原始材料和一项可独立复做的练习。涉及 C++ 标准版本或实现行为时，写作时查标准版本并实测核对。

状态只有四种：未开始、进行中、完成、挂起。完成的条目留着，不删，历史看提交记录。「验证到哪一层」按本仓的梯队写：草稿、审过、发布。

## 交接

- 给各卷当延伸阅读：卷七附录、卷八 F103 clangd 篇都链接到本卷的讲座笔记。
