# 章节正文

从导论三篇开始审。随后把必读路径走完，再审各章进阶。[卷七重排大纲](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol7-engineering/outline.md#阅读路径)保留阅读设计，[greet 示例、验证与发布](greet-verification-release.md)记录命令、输出和运行证据。本页只勾正文与篇目决策。

## 阅读路线与导论

- [ ] 请用户审定第 0–6 章、实践话题和附录的阅读路径，留下必读、进阶及可跳读篇目的明确决定，再更新大纲的草稿状态。现有必读路径 20 篇中有 18 篇正文已入库，缺的是[日志的两篇必读](practices.md#日志)，入库不代表审过。
- [ ] 找到四道走查的原问题单，按问题修订[工程导论三篇](../../vol7-engineering/chapter00-engineering-intro/index.md)，逐篇记录问题如何处理、示例如何对应。逐段核对第一篇从单文件到用库、第二篇从换电脑到交付、第三篇给出全卷路线。三篇都需要审阅，即使目前只有第一篇标了「打磨中」。

## 逐章审稿

下列第 1–6 章另有 22 篇标了「打磨中」，连同导论第一篇共 23 篇。每次保留篇名、审稿记录和技术核验依据。只有对应的中文正文审过，才移除该篇的 `current_status.variant: polishing`。本页按章勾收齐的审稿记录，不另开全卷总勾选。

- [ ] 审 [CMake](../../vol7-engineering/chapter01-cmake-fundamentals/index.md) 现有五篇，核对构建目标、依赖与预设用法，确认 Modern CMake 项目结构篇能承接导论的 `greet` 并交给后续章节。
- [ ] 审 [依赖与包管理](../../vol7-engineering/chapter02-dependencies/index.md) 两篇，核对 FetchContent 与 CPM.cmake 的引入步骤，说明示例依赖从哪里取、使用哪个版本。
- [ ] 审 [调试](../../vol7-engineering/chapter03-debugging/index.md) 三篇，核对命令和输出所属的平台、调试器与版本，并检查性能分析的深入内容指到卷六。
- [ ] 审 [测试](../../vol7-engineering/chapter04-testing/index.md) 五篇，核对 Catch2 的用法、隔离与覆盖率示例。讲主机测试时，明确它能验证什么，哪些还需要模拟器或开发板。
- [ ] 审 [代码质量](../../vol7-engineering/chapter05-code-quality/index.md) 三篇，核对静态分析、Sanitizer 和格式化各自在本地怎么跑、失败时读哪段输出，第 6 章怎么复用检查。
- [ ] 审 [持续集成与发布](../../vol7-engineering/chapter06-ci-release/index.md) 四篇。逐段对照仓库实际工作流的触发、检查、发布和产物，把教学用 `greet` 发布与本仓站点、PDF 的发布案例分清。只有源码可查的内容注明依据，真实执行证据引用[验证与发布清单](greet-verification-release.md#持续集成与发布)。

## 补写与旧稿取舍

- [ ] 写第 1 章进阶七篇。三篇新主题是生成器表达式与传递依赖、库的安装与分发、构建性能。另四篇是编译器选项与诊断、交叉编译与工具链文件、链接器实践、C++ Modules 的 CMake 配置。旧根目录文章已删，而大纲不同段落对复用旧稿的写法不一致。涉及旧稿的四篇请用户确认能否参考历史材料，再定写法。交叉编译与链接器两篇交给卷八作前置阅读。
- [ ] 写第 2 章进阶三篇：vcpkg、Conan 2 和包管理选型。排篇与示例前复查各工具的官方文档、实际版本和 CPS（通用软件包描述规范）的支持状态。旧[选型调研](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol7-engineering/lib-selection.md)仅提供核查出处，不据此宣称今天仍支持同一组能力。
- [ ] 确认附录两篇的素材去向与写法，再准备 WSL 开发和 MSVC 调试。两篇早期根目录原文均已删除，「改写」「保留现文」是旧草稿上的建议，待确认能用哪些材料。核对拟收的内容与调试章各自负责什么，导航验收归[导航清单](navigation-and-legacy.md)。
