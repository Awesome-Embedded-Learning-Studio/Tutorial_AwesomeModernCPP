---
title: "Agent 协作入口迁移大纲"
status: draft
created: 2026-12-20
assignee: charliechen
---

# Agent 协作入口迁移大纲

本大纲规划一件事：把仓库给 AI 编程代理看的入口，从 2026-06 建起的 `CLAUDE.md` 加公开 `.claude/` 资产，迁到 `AGENTS.md` 加 `.agents/` 的通用格式。迁完以后公开仓库里只保留不绑定某一家工具的入口，任何代理都从根目录的 `AGENTS.md` 进来，按需读 `.agents/` 下的技能和参考文档。来源是 issue #370。

## 一、现状

- 根目录有 `AGENTS.md` 和 `CLAUDE.md` 两份入口。`CLAUDE.md` 大半与 `AGENTS.md` 重复，多出写作纪律五条、添加贡献者的三步流程和一段记忆系统说明。
- `code/volumn_codes/weekly-problems/AGENTS.md` 是子目录的嵌套入口，保持不动。
- `git` 跟踪的 `.claude/` 文件共十八个：`commands/` 五个斜杠命令、`prompts/` 两个审查清单、`rules/` 一个 frontmatter 字段参考、`style/` 两个风格卡、`settings.json` 加 `hooks/` 一个 PreToolUse 钩子、`workflows/` 三个旧格式批处理脚本、`visuals/` 三个 2026-09 视觉试做的工作记录。
- `.claude/` 下另有若干被 `.gitignore` 忽略的私有目录，公开仓库看不到，不在本大纲范围。
- 引用这些路径的位置：`AGENTS.md`、`CLAUDE.md`、`.github/learning-with-agents.md`、`CONTRIBUTING.md`、`README.md`、`README.en.md`、`documents/community/dev/03-contribution-cookbook.md`（中英两份）、`code/volumn_codes/weekly-problems/AGENTS.md`、`.gitignore` 首行注释。
- 卷六有五篇文章（中英各一份）的参考条目指向未入库的 `.claude/drafts/` 路径，读者点不开。

## 二、依据

- AGENTS.md 是开放格式，只有文件本身，纯 Markdown，没有必填字段。大仓库可以在子目录再放一份，离被改文件最近的生效。由 Linux Foundation 下的 Agentic AI Foundation 托管，六万多个仓库在用（[agents.md](https://agents.md/)）。
- 技能是一个带 `SKILL.md` 的文件夹，frontmatter 必填 `name` 和 `description`，`name` 只含小写字母、数字和连字符，最长 64 字符。规范本身不规定目录，客户端接入指南把 `.agents/skills/` 列为跨客户端的共享路径，复数（[规范](https://agentskills.io/specification)、[接入指南](https://agentskills.io/client-implementation/adding-skills-support)）。
- Claude Code 自 2.1.277（2026-09-18）起，仓库里没有 `CLAUDE.md` 就直接读 `AGENTS.md`（[更新日志](https://claude.com/changelog/claude-code-reads-agents-md)）。它扫的技能目录只有 `.claude/skills/`，对应的[功能请求](https://github.com/anthropics/claude-code/issues/16345)仍开放。本仓不为它保留副本，需要的人自己建符号链接。
- `.agents/` 下只有 `skills/` 会被客户端自动发现。`style/` 和 `rules/` 是参考文档，靠 `AGENTS.md` 的链接按需读取。

## 三、目标结构

```text
.agents/
├── skills/
│   ├── audit/SKILL.md
│   ├── verify-claim/SKILL.md
│   ├── explain/SKILL.md
│   ├── new-article/SKILL.md
│   ├── preflight/SKILL.md
│   ├── article-factcheck-audit/SKILL.md
│   ├── article-rigor-audit/SKILL.md
│   └── add-contributor/SKILL.md
├── rules/
│   └── documents-frontmatter.md
└── style/
    ├── writing-style.md
    └── translation-style.md
```

根目录只留 `AGENTS.md`。`CLAUDE.md` 和 `git` 跟踪的 `.claude/` 文件全部删除。

## 四、对照表

| 现在 | 去处 | 处理 |
|---|---|---|
| `CLAUDE.md` | 删 | 写作纪律里 `AGENTS.md` 没有的两条并进去（写完一个目录的文章要建 `index.md`，计划文件用中文）。添加贡献者的三步流程改写成 `add-contributor` 技能。记忆系统一段删 |
| `.claude/commands/` 五个 | `.agents/skills/<名字>/SKILL.md` | frontmatter 换成 `name` 加 `description`，`argument-hint` 删，`$ARGUMENTS` 改成用户在调用时给出的参数。正文里的工具名（Write、Bash）改成动作本身，指向 `.claude/` 的相对链接改新路径 |
| `.claude/prompts/` 两个 | `.agents/skills/<名字>/SKILL.md` | 补 `name` 和 `description`，其余照旧。`audit` 用相对路径引用这两个技能 |
| `.claude/rules/documents-frontmatter.md` | `.agents/rules/` | 头部的 `globs` 字段删，其余照旧 |
| `.claude/style/` 两个 | `.agents/style/` | 内部链接改新路径 |
| `.claude/settings.json`、`.claude/hooks/` | 删 | 钩子拦的是系统 python 缺 PyYAML 导致校验脚本全量误报。脚本在 3ed3f7e0（2026-03-04）已加兜底，缺库时打警告跳过校验，钩子没有存在的必要。`AGENTS.md` 里用 `.venv/bin/python` 的句子保留 |
| `.claude/workflows/` 三个 | 删 | 旧格式脚本，现在的工具已不读取。翻译规范 `translation-style.md` 随 `style/` 迁走 |
| `.claude/visuals/vol1-ch00/` 三个 | 删 | 2026-09 视觉试做的工作记录，结论已写进对应文章和动画目录的 README |

## 五、引用改写清单

| 文件 | 改什么 |
|---|---|
| `AGENTS.md` | 删指向 `CLAUDE.md` 的句子。路由表里 `style/`、`rules/` 换新路径，“复用本项目 Claude 资产”一行改成指向 `.agents/skills/`。指向未入库目录的句子去掉路径，只说维护者本地另有一套体系、公开环境按风格卡 |
| `.github/learning-with-agents.md` | 四处链接换新路径 |
| `CONTRIBUTING.md` | 三处链接换新路径 |
| `README.md`、`README.en.md` | “Claude 专属资产见 CLAUDE.md”改成代理入口见 `AGENTS.md`、可复用技能在 `.agents/skills/` |
| `documents/community/dev/03-contribution-cookbook.md`（中英） | 一处链接换新路径 |
| `code/volumn_codes/weekly-problems/AGENTS.md` | 风格卡路径换新，指向未入库目录的句子去掉路径 |
| `.gitignore` | 首行注释去掉 `CLAUDE.md` 字样，私有目录的忽略规则保留 |
| 卷六五篇文章（中英各五份） | 参考条目里的 `.claude/drafts/` 路径删掉，保留书名和章节。这一项改正文，单独一个提交 |
| `changelogs/` | 历史记录，不动 |

## 六、验收

- `git grep -n -E '\.claude/|CLAUDE\.md'` 只剩 `.gitignore` 的私有目录规则、`changelogs/`，以及卷八英文版那篇引用修改前后对照的文章。
- `git grep -n -E '\$ARGUMENTS|argument-hint' .agents/` 为空。每个 `SKILL.md` 的 `name` 与目录同名，只含小写字母、数字和连字符。
- `.venv/bin/python scripts/validate_frontmatter.py`、`.venv/bin/python scripts/check_links.py` 和 `markdownlint` 对改动文件通过。
- 新会话里 `.agents/skills/` 下的技能出现在可用技能列表，`AGENTS.md` 里写明每个技能做什么、何时用。
- issue #370 关闭时附上上面的检查输出。

## 七、不在范围

- `.claude/` 下被忽略的私有目录。
- 为 Claude Code 保留任何副本或符号链接。
- 技能正文的内容重写。这次只改格式、路径和工具名，方法论不动。
