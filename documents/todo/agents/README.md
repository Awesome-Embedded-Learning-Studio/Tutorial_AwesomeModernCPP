# Agent 协作入口

> 本仓 TODO 的一个分区，从 [TODO.md](../index.md) 的分区表点进来。
> 大纲：[outline-agents-md.md](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/agents/outline-agents-md.md) 管从厂商专属文件迁到 `AGENTS.md` 加 `.agents/` 的细节。

这一分区管仓库给 AI 编程代理看的入口文件：根目录的 `AGENTS.md`、子目录的嵌套 `AGENTS.md`，以及 `.agents/` 下的技能和参考文档。目标是公开仓库里只保留不绑定某一家工具的入口。来源是 issue #370，目录名在 2026-12 定为复数 `.agents/`。

| 条目 | 状态 | 验证到哪一层 | 备注 |
|---|---|---|---|
| 定目录名 `.agents/` | 完成 | 审过 | 2026-12 定下复数，与 Agent Skills 客户端接入指南一致 |
| 七个技能迁入 `.agents/skills/` | 完成 | 审过 | 2026-12-20 用 `git mv` 迁入，`name` 与目录同名，`$ARGUMENTS` 和工具名改为中性说法，`.agents/` 内相对链接逐条可达 |
| `add-contributor` 技能 | 完成 | 审过 | 2026-12-20 从 `CLAUDE.md` 的三步流程改写，点名的三份名单文件都在 |
| `rules/` 和 `style/` 迁入 `.agents/` | 完成 | 审过 | 2026-12-20 去 `globs`，指向未入库目录的句子去掉路径 |
| `AGENTS.md` 改写 | 完成 | 审过 | 2026-12-20 删指向 `CLAUDE.md` 的句子，路径换新，并入写作纪律六条和技能表 |
| 删 `CLAUDE.md` 与公开 `.claude/` 文件 | 完成 | 审过 | 2026-12-20 `git ls-files .claude CLAUDE.md` 为空，私有目录未动 |
| 全仓引用改写 | 完成 | 审过 | 2026-12-20 `git grep` 只剩 `.gitignore`、`changelogs/`、一份原样捕获的程序输出和卷八英文版引用修改前后对照的一篇 |
| 卷六参考条目里的本地路径 | 完成 | 审过 | 2026-12-20 中英各五份删路径留书名和章节 |

状态只有四种：未开始、进行中、完成、挂起。完成的条目留着，不删，历史看提交记录。“验证到哪一层”按本仓的梯队写：草稿、审过、发布。
