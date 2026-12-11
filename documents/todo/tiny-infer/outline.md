---
title: "TinyInferCpp 大纲"
status: draft
created: 2026-12-11
assignee: charliechen
---

# TinyInferCpp 大纲

本大纲规划 TinyInferCpp-Lab 的 Stage 3 到 Stage 6：从 Dense 层之后一路做到桌面电脑上的端到端推理，用固定输入核对输出。Stage 7 的嵌入式友好审查和 Stage 8 的微控制器移植不在今年的验收里，Stage 8 指向 eai。用户 2026-12-11 把「STM32 加机器学习」定为下一代的新项目之一。

## 定位

用 C++23 从零手搓一个玩具级神经网络推理器，Input → Dense → ReLU → Dense → Argmax，float32、固定结构、核心路径无堆分配无异常无 RTTI。教学目的是看懂推理器怎么从张量长出来，不替代 TFLite Micro、CMSIS-NN 这类产品。

## Current Assets

- 教程在 `documents/vol8-domains/ai/tiny_ml/`：stage0 一篇（工程脚手架），stage1 六篇（Tensor），stage2 三篇（Dense 与权重布局）。首页写了后续路线：Stage 3 ReLU 与 Argmax，Stage 4 DemoModel 串联，Stage 5 NumPy 训练导出，Stage 6 Python 与 C++ 的 golden test 对拍，Stage 7 嵌入式友好审查，Stage 8 MCU 移植规划。
- 配套工程在 `code/volumn_codes/vol8-labs/ai/tiny_ml/`，stage0、stage1、stage2 各有 include 和 tests，stage0 另有 logs。
- 2026-11-27 的迭代记录：stage3 做激活函数、多层组装、端到端小任务加测试集正确率验收，MNIST 还是 XOR 写到时再定。

## Gaps

- Stage 3 以后一篇没有，端到端跑不通。
- 没有 golden 数据：固定输入、期望输出都没定从哪来、怎么存。
- 没有训练脚本。Stage 5 要用 NumPy 训练一个小模型并导出权重，lab 目录和 `scripts/` 下都没有 Python 脚本。
- 对拍的判定方式没定：逐位一致还是容差。
- 首页没有标明桌面验证范围，和 eai 的交接没写。

## Scope

- 在范围内：Stage 3 到 6 的篇目、配套代码、测试，golden 数据的来源与存放，对拍的判定方式，和 eai 的交接写法。
- 不在范围内：Stage 8 的 MCU 移植（指向 eai），Stage 7 做不做在待定事项，训练器的 C++ 实现（训练在 Python 侧）。

## 方案

### 每个 Stage 的交付

| Stage | 篇目提议 | 代码与测试 |
|---|---|---|
| 3 ReLU 与 Argmax | 一篇：激活层和取最大值下标，讲为什么放在 Dense 之后、Argmax 为什么不做 softmax | `ReLU<In>`、`ArgMax<In>`，单元测试覆盖负数和平局 |
| 4 DemoModel 串联 | 一篇：Input → Dense → ReLU → Dense → Argmax 跑通一条链，讲层与层之间维度怎么在类型里对上 | `DemoModel` 模板，维度不匹配要编译失败 |
| 5 NumPy 训练导出 | 一篇：用 NumPy 写一个几十行的训练脚本，导出权重数组为 C++ 头文件，布局沿用 Stage 2 定的 `[Out, In]` | Python 脚本和导出的头文件进仓库 |
| 6 golden test 对拍 | 一篇：Python 侧算一遍期望输出存成 golden，C++ 侧测试逐位比对，讲浮点为什么能逐位一致、什么时候不能 | Catch2 测试读 golden 文件，CI 跑 |

### 固定输入与 golden 数据

- 数据集是待定事项 1。建议先用 XOR：四个输入、期望输出一目了然，手算能核。MNIST 子集放第二版。
- golden 的来源只有一个：Python 侧用和 C++ 完全相同的运算顺序算一遍，存成文本文件，C++ 测试逐位比对。逐位一致的前提是两边运算顺序相同、都是 float32、不开快速数学。
- 训练脚本、权重导出、golden 文件三样都进仓库，文章贴出脚本和产物的片段。

### 验证范围

本 Lab 全部在桌面电脑验证。首页加一行「以下结果来自 x86-64 Linux，g++ 16」，不写开发板。

## 工作顺序

1. Stage 3，和它的测试。
2. Stage 4，串起来，先用手工填的权重跑通。
3. Stage 5 的训练脚本先于文章，权重导出来以后回填 Stage 4 的示例。
4. Stage 6，对拍。
5. 首页补验证范围和指向 eai 的交接。

## Dependencies

- Python 3 加 NumPy，版本在文章里写明。仓库的 `.venv` 是 Python 3.14，NumPy 装进 `.venv` 还是单开环境，动手时定。
- Catch2 沿用 stage0 的接法。
- 卷四的模板和卷三的 `std::array`、`std::span` 是前置，Stage 1 和 2 的引入篇已经铺过。
- Stage 8 指向 eai，交接按总站的约定写，eai 的规划页在 Awesome-Embedded。

## Acceptance

- [ ] Stage 3 到 6 的四篇上线，每篇有配套代码和测试。
- [ ] 在桌面电脑上用固定输入跑完一次端到端推理，C++ 输出与 golden 逐位一致，命令和输出贴在正文。
- [ ] 训练脚本、权重导出、golden 文件进仓库，测试在 CI 里跑。
- [ ] 首页标明桌面验证范围，设备侧指向 eai。
- [ ] 待定事项逐条有定论，从 draft 转 active。

## 待定事项

1. **数据集。** 建议 XOR 先，MNIST 子集第二版。
2. **Stage 7 嵌入式友好审查进不进今年。** 建议进，只做审查文章不做移植。
3. **对拍判定。** 建议逐位一致，理由是运算顺序可以做到完全相同。做不到再退到相对误差 1e-6 并写明原因。
4. **篇数。** 上表每个 Stage 一篇是提议，Stage 5 和 6 也可能各拆成两篇。
