---
title: 项目待办
description: TAMCPP 年度目标、分卷规划与专题待办清单
---

# 项目待办

这里可以查年度目标和各分区的进展。分区入口负责导航，任务只在所属清单里勾选。站点仅展示状态，要更新请编辑仓库里的 Markdown 文件。待审大纲保留在仓库中，不作为站点页面发布。

索引结构沿用 [aels-standard 的 TODO 模板](https://github.com/Awesome-Embedded-Learning-Studio/aels-standard/tree/main/todo)。

## 终点

到 2027 年 12 月 8 日，TAMCPP 的核心教程在普通 Markdown 和网站上都能顺畅阅读。读者从卷一出发，能按目标选路，做完一个可验证的现代 C++ 项目，并按发布版本找到对应教程和代码。

## 验收证据

做到时能看到什么。一条一行，每条能被人独立核对。

- 卷七：侧栏顺序是导论、CMake、依赖、调试、测试、质量、持续集成、实践话题、附录，根目录没有散着的正文。读者跟着 greet 示例走完构建、测试、发布，每一步的命令和输出在正文里逐字可见，示例工程能编译。
- 初稿：现在标着「打磨中」的一百七十四篇正文，核心路线上的全部审过，正文里不再有 LLM 初稿的状态标记。分布是卷五 56、卷八 60（系统编程 41、嵌入式 19）、卷十 35、卷七 23。
- STM32：读者在 Renode 里跑通 F103 的 LED 和 UART 示例，并能按教程复做 I2C 传感器练习。F407 只做一个迁移示例，写明要换的配置和能保留的应用代码，与 ST-Forge 补好共用示例的链接。
- TinyInferCpp：读者在桌面电脑上用固定输入跑完端到端推理，再按教程说明核对输出。设备侧实践指向 eai，不把微控制器移植列入验收。
- 选路：从卷一首页出发，每条路线都写明必读章节、能做完的项目、下一步接到哪座仓的哪一章。
- 发布：每次课程发布都能从发布说明打开同版 PDF，并通过版本标签找到同版的 Markdown 和示例代码。
- 验证：教程里的结果标明来自桌面电脑、模拟器还是开发板。能自动检查的示例在持续集成里重跑。

## 现在的位置

年度定位与验收目标已定，仓内执行计划按十卷加编译与链接卷铺开。Ineffective C++ 和重读经典 C 两个系列按选题逐篇推进。下一代的五条线已定：卷六、卷七、卷八重写，STM32 加机器学习、Chrome 深入研读两个新项目。五条线的大纲都有了草稿，全部 draft 待审，卷六那份是盘点稿、等重写动机。卷七是当前重心，必读二十篇里十八篇已上线。全仓一百七十四篇正文标「打磨中」，一篇都还没审过。路线表还没写（2026-12）。

## 分区

十卷和编译与链接卷各有一个入口，卷八的两个重点项目单列，跨卷工作另列。卷六至卷九及卷八的两个项目按可独立验收的专题分清单。分区入口只概括进展，同一项任务只在所属清单里勾选。

| 分区 | 文件 | 状态 |
|---|---|---|
| 卷一 基础入门 | [todo/vol1-fundamentals/README.md](vol1-fundamentals/README.md) | 81 篇。「正在重写」到哪一步待核，六月留下的前向链接、练习引导、常见错误附录未动 |
| 卷二 现代特性 | [todo/vol2-modern-features/README.md](vol2-modern-features/README.md) | 48 篇。六月留下的六项小修未动，练习只有 3 篇 |
| 卷三 标准库 | [todo/vol3-standard-library/README.md](vol3-standard-library/README.md) | 42 篇。源码阅读系列四篇未写 |
| 卷四 高级主题 | [todo/vol4-advanced/README.md](vol4-advanced/README.md) | 54 篇。模板系列重写的进度待核，Modules、Ranges 进阶、Eigen 案例挂着 |
| 卷五 并发编程 | [todo/vol5-concurrency/README.md](vol5-concurrency/README.md) | 65 篇，56 篇标「打磨中」。六月规划的 I1 到 I10 一篇没动 |
| 卷六 性能优化 | [todo/vol6-performance/README.md](vol6-performance/README.md) | 重写范围待定，示例盘点、复跑和编译器版本核对可独立推进 |
| 卷七 工程实践 | [todo/vol7-engineering/README.md](vol7-engineering/README.md) | 当前重心。章节审读、`greet` 验证与发布、日志两篇各有清单 |
| 卷八 领域应用 | [todo/vol8-domains/README.md](vol8-domains/README.md) | 系统编程按主题列出审读批次，Windows 运行记录待盘点。重写方式和顺序待审 |
| STM32 实践（卷八项目） | [todo/embedded-f103/README.md](embedded-f103/README.md) | 保留 F103 模拟记录。I2C 练习、F407 迁移与共用示例单独追踪，具体选型待审 |
| TinyInferCpp（卷八项目） | [todo/tiny-infer/README.md](tiny-infer/README.md) | Stage 0 到 2 已有教程和测试。后续以桌面端到端推理为验收，训练数据和浮点比对方式待审 |
| 卷九 开源项目学习 | [todo/vol9-open-source-project-learn/README.md](vol9-open-source-project-learn/README.md) | 现有 Chromium 系列可核对源码版本，新主线待审。JSON 系列由他人推进 |
| 卷十 课程与演讲笔记 | [todo/vol10-open-lecture-notes/README.md](vol10-open-lecture-notes/README.md) | CppCon 2026 首批三篇已选题，尚未动笔。《CPU 眼里的 C/C++》35 篇仍标「打磨中」 |
| 编译与链接卷、参考卡 | [todo/compilation/README.md](compilation/README.md) | 16 篇已完成，只接受勘误。参考卡的 C++26 段落过时 |
| Ineffective C++ | [低效实现与工程反例](ineffective-cpp/README.md) | 从具体实现出发，比较改动前后的行为与代价。崩溃排查留给崩溃实验室 |
| 重读经典 C：从 C 到现代 C++ | [四本经典书的对照实验](traditional-to-modern-cpp/README.md) | 沿用原书提出的问题，用 C 和现代 C++ 分别实现，按主题选写 |
| 阅读与选路 | [todo/reading/README.md](reading/README.md) | 富组件大纲 draft，路线表未写 |
| 验证与发布 | [todo/verification-release/README.md](verification-release/README.md) | PDF 打磨大纲 draft，持续集成未接 Renode 检查 |
| 站点外观 | [todo/site/README.md](site/README.md) | 2026-12 默认主题架构等效、四项顺手修复与 `TerminalDemo` 体验修复已验收，剩余外部主题模板、浏览器导入与 MC 示例待后续推进 |
| Agent 协作入口 | [todo/agents/README.md](agents/README.md) | 2026-12 从 `CLAUDE.md` 加 `.claude/` 迁到 `AGENTS.md` 加 `.agents/`，八个技能、规则与风格卡到位，公开仓库不再有厂商专属入口 |

## 不做什么

- 不重写十卷。今年重写的是卷六、卷七、卷八三卷，其余各卷以维护为主。编译与链接卷已完成，不再安排整卷重写。
- 不扩展到 ESP32 或完整的 STM32F4 教程。F407 只做一个从 F103 迁移的示例。
- TinyInferCpp 不把微控制器移植列为验收条件，设备侧的后续指向 eai 仓库。
- 中文内容稳定前不安排英文更新。
- Qt 不进教程范围，归 Tutorial_AwesomeQt 仓库（见 [lib-selection.md](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol7-engineering/lib-selection.md) 的排除说明）。
- 除年度截止日外不设阶段日期。

## 维护约定

- 改了「终点」要同步总站的 `site/.vitepress/todo-data.ts` 和 Awesome-Embedded 的各仓规划页。
- 单项进度只更新所属清单，完成时附验证或发布记录。分区的整体阶段变了，再更新分区入口和本页状态。总站只随年度方向的阶段变动更新当前位置和月份。
- 完成的条目留着不删，历史看提交记录。
- 日期只精确到月，不承诺更新节奏。
