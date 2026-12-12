# TinyInferCpp：固定输入验收与后续入口

年度验收是桌面电脑上的固定输入推理。用参考实现生成 golden 数据，也就是可供测试比对的固定输入及预期输出。文章公布的演示结果要能复现。Python 与 C++ 的浮点数组是按位比较还是用容差，要看实测结果再定，不能从年度目标推出所有平台或数值都要按位相同。

## Stage 6：判定方法与可复跑参考结果

- [ ] 实测后定 Python/C++ 判定。用 [Stage 2 Dense](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/ai/tiny_ml/stage2/tests/dense_api.cpp)的小输入和[桌面推理链](desktop-pipeline.md)的完整示例做对照，记录 Python/NumPy、编译器、架构、数据类型、运算顺序、编译选项和实际差值。若选按位一致，附所验证环境、位模式和限制。若选容差，明确绝对与相对容差、接近零的处理、理由与失败样例，参考 [NumPy `allclose` 文档](https://numpy.org/doc/stable/reference/generated/numpy.allclose.html)解释判定。类别下标和浮点分数分别定义验收。
- [ ] 用[训练与权重导出](training-export.md)的已定权重生成固定输入及参考输出。数据随代码保存，带权重版本、生成命令、输入顺序、预期分数和类下标。核对脚本、导出头文件和参考数据的路径，附一次从生成到读取的记录。
- [ ] 将参考数据读入 C++ 测试，沿用 [Catch2 脚手架](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/ai/tiny_ml/stage0/CMakeLists.txt)。保存测试通过及失败输出，指出哪一项输入或输出不符合判定。把测试命令、依赖和运行记录交给[验证与发布](../verification-release/README.md)接续维护持续集成，本页只验收可重跑的测试和交接。
- [ ] 写 Stage 6 教程并在桌面验收。读者从一组固定输入走完推理链，按正文公开的命令得到可核对的浮点分数和类下标。正文附真实输出、操作系统、架构、编译器、依赖及测试判定，不写成跨平台保证。篇数以[篇目决定](desktop-pipeline.md#篇目决定)为准。

## 首页与设备侧后续

- [ ] 更新[实验首页](../../vol8-domains/ai/tiny_ml/index.md)，写出经实测的桌面环境、Stage 3–6 入口、卷四模板与卷三 `std::array`、`std::span` 的前置链接，附固定输入复跑记录。Stage 8 的 MCU 移植只作为设备侧后续，指向 [eai 规划](https://awesome-embedded-learning-studio.github.io/Awesome-Embedded/plans/eai)。交接注明前置、对方版本或规划入口以及目前未在开发板验证的范围。
- [ ] 决定 Stage 7 的嵌入式友好审查是否纳入本轮。记录批准或延后依据。获批才在本页补审查事项：检查推理路径有无堆分配，以及是否依赖异常或运行期类型信息（RTTI），写明检查命令、覆盖路径及限制。Stage 7 不是年度桌面验收前置，也不代表设备移植获批。
