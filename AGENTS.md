# AGENTS.md

给**任何 AI coding agent**(Claude Code / Cursor / Copilot / Codex / Windsurf …)的项目入口,人也适用。一个 vendor-neutral 文件,所有 agent 都读。可复用的技能在 [`.agents/skills/`](.agents/skills/),参考文档在 [`.agents/style/`](.agents/style/) 和 [`.agents/rules/`](.agents/rules/)。

## 这是什么

**Tutorial_AwesomeModernCPP** —— 从 C++ 基础到嵌入式实战的系统化 Modern C++ 教程(C++11–C++23,9 卷约 155 篇),VitePress 构建 + CMake 代码示例(支持 host / STM32F1 / STM32F4),部署 GitHub Pages。主语言中文。

```
documents/                vol1..vol9 + compilation + projects + images + community  ← 文档源
site/.vitepress/          VitePress 配置(nav / sidebar / theme / plugins)
scripts/                  build.ts(分卷并行构建)、validate_frontmatter.py …
code/volumn_codes/        各卷可编译示例(无根 CMakeLists,逐目录构建)
.agents/skills/           可复用技能,每个一个文件夹,内含 SKILL.md
.agents/style/            写作风格卡与翻译规范
.agents/rules/            frontmatter 字段与标签体系
```

## 通用 essentials(所有 agent 必读)

- **Python 一律用 `.venv/bin/python`**(根目录 `.venv`,Python 3.14 + PyYAML)。**严禁裸 `python` / `python3`** —— 系统 python 缺 PyYAML,会让 `validate_frontmatter.py` 把全仓文件误报成 error。
- **金科玉律 · 信息校验**:凡断言 C++ 行为,**先编译实测或查 cppreference 并标标准版本**。C++ 语义随版本 / 实现变化,**禁止凭记忆断言**。验证代码只写 `/tmp/`,**不要在项目目录跑 cmake / make / build**(会污染仓库)。
- **构建 / 校验**:`pnpm install` → `pnpm dev`(热更新预览)/ `pnpm build`(分卷并行);`markdownlint --config documents/.markdownlint.json documents/**/*.md`;`.venv/bin/python scripts/validate_frontmatter.py`。
- **谨慎区**:`compilation/` 卷已完成,改动需特别谨慎;`vol1-fundamentals/` 正在重写,注意与已有内容衔接。

## 写作纪律

1. 动笔前查风格规范,按 [.agents/style/writing-style.md](.agents/style/writing-style.md) 执行。
2. 写作前 web search 核准确性,准确性优先于 token 成本。
3. 完成后自查,别把检查留给作者,自查后告知如何验证。
4. 完成一个目录下的文章,顺手建该目录的 `index.md`,确保每篇都能被 VitePress 访问。
5. 审查文章准确性用 `article-factcheck-audit`(事实 + 引用验证)和 `article-rigor-audit`(编译器行为 + 性能断言,强制编译或汇编佐证),一次跑完两轮用 `audit`。
6. 计划文件用中文写。

## 你来做什么?(按场景路由)

| 场景 | 去哪 |
|---|---|
| 贡献文章 / 代码示例 | [CONTRIBUTING.md](.github/CONTRIBUTING.md) —— 流程一条龙 |
| 出题 / 投题解(每周一些题) | [code/volumn_codes/weekly-problems/AGENTS.md](code/volumn_codes/weekly-problems/AGENTS.md) —— 落题规程 + 模板包;人读详解见 [站点手册](documents/community/weekly-guide/) |
| 写作人格 / 语气 / 文章骨架 / 代码风格 | [.agents/style/writing-style.md](.agents/style/writing-style.md)(公开卡,维护者本地另有一套更完整的写作与审稿体系,不入库) |
| 英文翻译 | [.agents/style/translation-style.md](.agents/style/translation-style.md) |
| Frontmatter 字段与标签体系 | [.agents/rules/documents-frontmatter.md](.agents/rules/documents-frontmatter.md) |
| 辅助 C++ 学习者(学习辅助 track) | [.github/learning-with-agents.md](.github/learning-with-agents.md) + [FAQ](.github/faq.md) |
| 审查、验证、讲解、起稿、自检、登记贡献者 | 下方技能表 |

## 可复用技能(`.agents/skills/`)

每个技能是一个带 `SKILL.md` 的文件夹,开头写明做什么、何时用。支持 Agent Skills 的工具会自动发现,不支持的直接读对应的 `SKILL.md` 照做。

| 技能 | 做什么 |
|---|---|
| [`audit`](.agents/skills/audit/SKILL.md) | 对一篇文章跑事实加严谨双审查并直接修正 |
| [`article-factcheck-audit`](.agents/skills/article-factcheck-audit/SKILL.md) | 事实与引用核查清单 |
| [`article-rigor-audit`](.agents/skills/article-rigor-audit/SKILL.md) | 编译器行为与性能断言核查清单 |
| [`verify-claim`](.agents/skills/verify-claim/SKILL.md) | 编译最小例子加查 cppreference,验证一条 C++ 断言 |
| [`explain`](.agents/skills/explain/SKILL.md) | 给学习者讲一个 C++ 概念 |
| [`new-article`](.agents/skills/new-article/SKILL.md) | 按骨架起一篇新文章 |
| [`preflight`](.agents/skills/preflight/SKILL.md) | 提交前自检 |
| [`add-contributor`](.agents/skills/add-contributor/SKILL.md) | 登记贡献者到三份名单 |
