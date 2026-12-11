# TinyInferCpp：训练与权重导出

[Stage 2 Dense](../../vol8-domains/ai/tiny_ml/stage2/03-dense.md)记录了 `[Out, In]` 权重布局，[Dense 接口测试](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/ai/tiny_ml/stage2/tests/dense_api.cpp)可作导出验收的输入来源。XOR 是大纲建议，MNIST 子集是另一种选择，当前没有选定数据集。推理链可用手填权重验证，无需等这里定案。

## 训练样本和验收样本

- [ ] 决定训练任务和数据集，写明来源、规模、取得方式、训练与评估样本如何划分或定义，以及用什么正确率标准验收。把与训练目标相关的准确率记录和固定输入的跨语言复现分开，尤其说明只有四条输入的 XOR 能证明什么、不能证明什么。附选定依据及批准出处。
- [ ] 确认 NumPy 版本、运行环境和权重导出格式。沿用 Stage 2 的 `[Out, In]` 布局，明确形状、偏置、精度、随机种子和依赖获取方式。用不用独立环境由落地时确认。交格式说明及一组可手验形状和值的小数据。

## Stage 5：从 Python 训练到 C++ 读入

- [ ] 写可重跑的 NumPy 训练及导出脚本，将脚本和生成的 C++ 权重头文件入库。用确定好的数据与设置重跑，记录命令、版本、训练结果和导出文件，核对两层的数组次序、形状与偏置。
- [ ] 用导出权重替换 Stage 4 的一个演示入口。保留手算夹具作独立测试，另给训练后模型的桌面复跑记录和评估结果。用于正式对拍的固定输入及参考输出留给[固定输入验收](golden-and-handoff.md)维护。
- [ ] 写 Stage 5 教程。读者按命令重跑训练和导出，再把产物交给桌面示例。正文附脚本和产物位置、版本、代表性输出及限制。篇数以[篇目决定](desktop-pipeline.md#篇目决定)为准。
