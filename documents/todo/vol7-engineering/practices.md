# 实践话题

方法各章之后，用 `greet` 练习引入真实依赖。现在的配置路线是 YAML，日志路线用 spdlog。实践篇的正文、依赖、示例与验收记在这里，卷级导航改动归[导航清单](navigation-and-legacy.md)。

## 配置文件处理

- [x] 已有 [YAML 四篇与话题首页](../../vol7-engineering/practical01-bootstrap-with-config-file/index.md)，从辨认配置、读入配置，到结构体映射与写回。[提交 `ed363043`（#361）](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/commit/ed363043)同时录入了[四组配套示例](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/examples/vol7/practice-config/README.md)。这是入库证据，未用来证明当前版本重新跑过。
- [x] 保留 2026-11-27 的调研成果。[配置库早期大纲的验收记录](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol7-engineering/config-libraries.md#acceptance)记载了三路调研、编译实测和 `.cache/research/` 本地笔记位置。它是当时的材料记录，不代表旧篇目获准，也不保证本地笔记随仓库分发。
- [ ] 按四篇逐一核对内容与仓内 `greet.yaml` 示例。第 1 篇核对静态配置样本，第 2–4 篇按实际依赖版本在 `/tmp/` 编译，复跑正常与异常输入，核对默认值、必填项、错误位置及回写后原输入是否保留。正文若讲布尔值、前导零、合并键等行为，按实际版本重测并注明版本。示例当前取 `yaml-cpp-0.9.0`，版本来源见[官方发布记录](https://github.com/jbeder/yaml-cpp/releases/tag/yaml-cpp-0.9.0)。
- [ ] 请用户决定是否还需要单独的格式对比篇。若保留，说明它比现有首篇的简要介绍多解决什么问题，并按届时的格式规范与解析器版本核查示例。早期大纲中的统一配置层和 TOML 或 rapidyaml 的扩写没有获准，不据此排稿。

2026-12-06 已取消卷七单独的 JSON 用法篇，不沿用早期大纲的篇目、版本升级或写作顺序。卷九 nlohmann/json 源码研读由 S.Tian 负责，本卷有需要时只引用对方已公开的内容。

## 日志

- [ ] 写《日志解决什么问题》和《spdlog 入门》两篇必读。沿用 `greet`，展示日志级别、日志格式、输出位置及如何引入 spdlog。对照选定版本的官方文档，本地构建示例，核对有输出和因级别被过滤两种情况，再把正文入口交给导航验收。
- [ ] 补《写到哪里去》和《快起来》两篇进阶。以前两篇为基础，示例分别展示控制台、文件与滚动文件，以及异步日志。记录运行条件与结果，未测到的性能差异不写成保证。
- [ ] 记录实践示例的自动化覆盖。按[现有示例工作流](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/.github/workflows/build-examples.yml)核对 YAML 与日志工程是否被发现、是否真的执行了正文中的输入和断言。将需要人工观察的错误信息、输出文件及日志内容记为本地验收，只有远端任务实际执行的项目才记为 CI 验收。
