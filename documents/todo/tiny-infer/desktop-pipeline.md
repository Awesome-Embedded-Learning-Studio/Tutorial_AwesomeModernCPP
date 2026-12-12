# TinyInferCpp：桌面推理链

[实验首页](../../vol8-domains/ai/tiny_ml/index.md)列出从固定形状张量到端到端推理的路线。Stage 3–4 可以用手填权重和小输入开工，不依赖数据集、训练脚本或浮点跨语言判定。

## 已完成，保留证据

- [x] Stage 0–2 的脚手架、Tensor 和 Dense 已有教程与测试源码（已发布）。见 [Stage 0 脚手架](../../vol8-domains/ai/tiny_ml/stage0/scaffold.md)及其 [Catch2 冒烟测试](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/ai/tiny_ml/stage0/tests/smoke.cpp)，[Stage 1 Tensor](../../vol8-domains/ai/tiny_ml/stage1/06-tensor.md)及其 [Tensor 接口测试](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/ai/tiny_ml/stage1/tests/tensor_api.cpp)，[Stage 2 Dense](../../vol8-domains/ai/tiny_ml/stage2/03-dense.md)及其 [Dense 接口测试](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/ai/tiny_ml/stage2/tests/dense_api.cpp)。这些是已有交付物，不代表 Stage 3 之后已跑通，也不代表本次改清单时重跑了测试。

## Stage 3：激活和分类下标

- [ ] 在 [Stage 2 工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/ai/tiny_ml/stage2/CMakeLists.txt)基础上交 ReLU 和 Argmax 的实现及测试。用小数组核对 ReLU 的负数、零和正数，给 Argmax 定平局规则并测试相等最大值及全负输入。保存 CMake 与 CTest 命令、工具版本和测试摘要。
- [ ] 写 Stage 3 教程，解释激活层放在何处、从分数取下标时示例为什么不加 softmax。交正文、练习入口与对应测试，篇数只按[下方的篇目决定](#篇目决定)执行。

## Stage 4：串起一条推理链

- [ ] 用可手算的权重和输入把 Dense、ReLU、Dense、Argmax 串成 DemoModel。给出每层输入输出形状与预期值，交一次桌面运行记录和每层断言。另用编译测试记录维度不匹配的诊断，附所用 C++ 标准、编译器及选项。
- [ ] 写 Stage 4 教程，让读者能够从同一组手填权重复现每层输出和最终类别。附构建及运行命令、原始结果和代码路径。后续如换成导出权重，更新位置由[训练与权重导出](training-export.md)记录。

## 篇目决定

- [ ] 审 [Stage 3–6 篇目表](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/tiny-infer/outline.md)。记录每个 Stage 交几篇、各篇担当的接口或实验，并附批准出处。Stage 5、6 是否各分成两篇待定，不影响以小夹具着手实现和测试。
