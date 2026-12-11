# greet 示例、验证与发布

本页跟踪方法各章的示例和 `greet` 从构建到交付的证据。YAML 与日志自己的示例由[实践话题](practices.md)验收。只读过源文件的步骤记为源码核对，不代替本地运行、远端 CI 或发布证据。

## 已有基线

- [x] 方法各章的首批配套示例已入库。提交 [`938babae`（#355）](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/commit/938babae)留下了[卷七示例目录](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/examples/vol7)。其中[第 1 章 `greet` 工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/examples/vol7/cmake-fundamentals/05-project-structure/CMakeLists.txt)有 [CTest `smoke` 用例](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/examples/vol7/cmake-fundamentals/05-project-structure/tests/CMakeLists.txt)。第 6 章的[`hello.yml`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/examples/vol7/ci/minimal/hello.yml)只演示工作流语法，未构建或发布 `greet`。

## 本地复现

- [ ] 按篇盘点第 0–6 章的命令、代码和输出，对照[现有示例目录](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/examples/vol7)标明源文件、CMake 工程、复用的仓库材料及缺项。缺例的篇目写明要补的最小示例，确实只需要引用的篇目留下可重跑入口。等用户决定 `14_compiler_options.cpp` 和 `wsl-clangd/` 的去留，不把它们自动配给待写正文。
- [ ] 从[导论示例](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/examples/vol7/engineering-intro/README.md)走到第 1 章 `greet` 的可构建版本，接上第 2 章依赖说明和第 3 章调试。标明每一步使用的是哪个源码版本、目录、输入和工具版本。读者跟做时，正文命令应能复现输出或写明哪些部分取决于环境。
- [ ] 选定随第 4、5 章演进的 `greet` 版本，在干净的 `/tmp/` 目录构建、运行问候程序、跑 CTest（CMake 的测试运行工具）和适用的质量检查。保存编译器、CMake、依赖版本、命令、测试数、退出状态和输出，核对至少一个成功与一个有意触发的失败。示例目录不留构建产物。
- [ ] 用同一版源码在本地生成交付物。在另一个干净目录按读者操作安装或解包并运行，记录版本、文件清单、命令和问候输出。正文写明哪一步只是编译或测试，哪一步真正产出了读者能取用的文件。

## 持续集成与发布

- [ ] 核对当前 [Build Examples](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/.github/workflows/build-examples.yml) 和[构建脚本](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/scripts/build_examples.py)是否实际发现并测试 `greet` 的交付版本，哪些示例只编译、只在本地跑或被跳过。留下一次触发条件匹配的 CI 运行为证，记录链接、提交、执行环境、任务名和测试数。仅改教程时，不能把受路径过滤而未运行的示例任务记作通过。
- [ ] 让第 6 章给出能执行的 `greet` 验证与发布示例。用一次真实的 GitHub Actions 运行核对触发事件、构建和测试输出，确认测试失败时不产出发布版本。把本地与 CI 的命令、工具版本和差异写清，最小 `hello.yml` 与本仓站点、PDF 工作流只能作为对照。
- [ ] 在授权的演示仓或发布环境做一次版本交付演练，记录对应的提交或标签、CI 运行、产物名和下载位置。下载对应版本，在干净目录按正文运行 `greet`，核对输出与本地记录。演练与公开发布分别记录，不把本地产物或 Actions 临时产物直接当作正式 Release。
