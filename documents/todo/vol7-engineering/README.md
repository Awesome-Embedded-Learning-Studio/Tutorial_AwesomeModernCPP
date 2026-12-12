# 卷七工程实践

本卷让读者沿着同一个 `greet` 小项目，从一个源文件走到能构建、能测试、能交给别人运行的版本。当前优先审第 0 章三篇，贯通第 1–6 章的 `greet` 验证与发布路径，并补齐必读的日志两篇。其余进阶内容按各清单的决策和验收条件推进。

## 工作清单

| 去哪里更新 | 这一页管什么 |
| --- | --- |
| [章节正文](chapters.md) | 审定阅读顺序、修订导论、逐章审稿，补写 CMake 与包管理进阶、附录。 |
| [greet 示例、验证与发布](greet-verification-release.md) | 盘点方法各章的示例，让读者从干净目录复现构建、测试和发布，分开记录本地与持续集成（CI）的结果。 |
| [实践话题](practices.md) | 验收现有 YAML 四篇，补日志必读和进阶，处理旧配置库草稿的范围冲突。 |
| [导航、旧地址与交接](navigation-and-legacy.md) | 核对卷首页、侧栏、英文镜像和重定向，确认文件拷贝器的外部去向。 |
| [第三方库选型审阅](library-review.md) | 保留调研证据，请用户审定仍有分歧的候选项，向相关卷转交已确认的决定。 |

每项只在负责它的清单打勾。完成项留在原清单，附文件、提交、审稿记录、运行日志或产物链接。区分「文件已入库」「正文已审过」「本地已复跑」「CI 已通过」「已发布」，证据只能支持到哪一步就写到哪一步。

## 设计参考

- [卷七重排大纲](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol7-engineering/outline.md) 保留章节安排、阅读路径和写作顺序的设计。
- [第三方库选型大纲](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol7-engineering/lib-selection.md) 保留调研数据及跨卷安排的建议，候选没有因整理清单而获得批准。
- [配置库系列早期大纲](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/vol7-engineering/config-libraries.md) 保留调研素材和原设想。现行工作以[实践话题清单](practices.md)为准，卷七不另写已取消的 JSON 用法篇。

旧大纲的验收列表仅供设计参考，不在那几份文件更新任务状态。年度目标见[全仓 TODO](../index.md)。
