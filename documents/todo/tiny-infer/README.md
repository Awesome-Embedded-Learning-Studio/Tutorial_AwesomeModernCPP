# TinyInferCpp

从 [总 TODO](../index.md) 或[卷八](../vol8-domains/README.md)进入。本项目用 C++23 写一个小型推理器。年度验收在桌面电脑上：读者用固定输入跑完两层 Dense，中间接 ReLU，末尾用 Argmax 取类别下标。输出按正文给出的结果核对。

[项目大纲](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/tiny-infer/outline.md)保留提案和设计验收条件，不用来更新进度。数据集、Python 与 C++ 的浮点比较方法、后续篇数都未定。Stage 7 的嵌入式友好审查待定，不是桌面验收条件。Stage 8 的微控制器移植放在设备侧后续，指向 eai。

## 主题清单

| 主题 | 从哪里开始 |
|---|---|
| [桌面推理链](desktop-pipeline.md) | 复用 Stage 0–2 已发布的脚手架、Tensor 和 Dense，用手填权重验证 Stage 3–4。 |
| [训练与权重导出](training-export.md) | 定数据集和测试样本，写并复跑 Python 训练与导出，再写 Stage 5。 |
| [固定输入验收与后续入口](golden-and-handoff.md) | 选比较方法，交 Stage 6 桌面验收记录，再处理可选的设备侧交接。 |

只在主题清单勾选。完成项保留，把代码、命令、输出或发布入口附在原条目下。跨卷持续集成由[验证与发布](../verification-release/README.md)跟踪。
