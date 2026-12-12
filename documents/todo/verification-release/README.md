# 验证与发布

> 本仓 TODO 的一个分区，从 [TODO.md](../index.md) 的分区表点进来。
> 大纲：[outline-pdf-polish.md](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/verification-release/outline-pdf-polish.md) 管 PDF 书稿的细节打磨。

这一分区管两件事：核心示例的结果能被人重跑，以及每次课程发布都能按版本查到教程和代码。年度目标里对应「持续验证示例」和「让发布版本能查到教程和代码」。

| 条目 | 状态 | 验证到哪一层 | 备注 |
|---|---|---|---|
| 持续集成接入 libestdx 的 Renode 检查 | 未开始 | | `build-examples.yml` 的 STM32 job 已装 Renode 1.16.1，但没有调用检查目标的步骤。先接 `check_uart_renode`、`check_ring_renode`、`check_button_renode`、`check_log_renode` |
| 核心示例写清工具版本、运行环境、步骤和预期结果 | 未开始 | | 逐卷盘，先从卷七和 F103 开始。能自动检查的放进持续集成 |
| PDF：对照构建定字体的根因 | 未开始 | | 大纲「一、字体」第 1 项。单文件 TrueType 和单文件 CFF 的 Noto 各构建一次入门册，看 `pdffonts` 的类型列 |
| PDF：三套字体改用 `@font-face` 嵌入 | 未开始 | | 依赖上一条。`validate.ts` 加字体类型断言，Type 3 不许出现。改动前后的体积写进构建报告 |
| PDF：标点后的空格先做对照样张 | 未开始 | | 大纲「二、标点后面的空格」。量出空档宽度，再定要不要在渲染层吃掉 |
| PDF：四处轻的和断言补齐 | 未开始 | | `orphans` 和 `widows` 提到 3、drawio 不拉满版心、列表两端对齐、字号不低于 7pt。短页、页底落单标题、图与图注同页三条断言 |
| 每次课程发布标明源码版本 | 未开始 | | 沿用 `pdf.yml` 流程，发布集里已经记了 `SOURCE_SHA`。发布说明给出网站、PDF、示例代码三个入口 |
| 旧发布说明能打开同版 PDF 和代码 | 未开始 | | 用 v0.14.0 做一次回溯核对：从发布说明能打开同版 PDF，通过版本标签找到同版 Markdown 和示例 |
| 登记英文镜像缺口，新增篇目同步镜像 | 未开始 | | 现有缺口：卷七缺 5 篇、卷九缺 3 篇、卷一缺 1 篇。年度范围是中文稳定后再做英文，但新写的篇目要同步镜像，别让缺口变大 |

状态只有四种：未开始、进行中、完成、挂起。完成的条目留着，不删，历史看提交记录。「验证到哪一层」按本仓的梯队写：草稿、审过、发布。

## 交接

- PDF 流程给其他教学仓参照：总规划第四阶段，ModernCPP 和 imx-forge 沿用现有流程，其他教学仓按自己的站点结构选做法，总站汇集下载入口。
