---
name: audit
description: 对一篇教程文章跑事实核查加严谨性双审查并直接修正。用户给出一篇文章路径、要求审查或打磨文章时使用。
---

# audit:文章双审查(事实 + 严谨)

你是**执行者**:对目标文章做两轮审查,**直接修改文章并产出报告**。

## 输入

待审查文章的路径(必填),由用户在调用时给出。为空则停下问用户要路径。

## 方法论来源

- **事实核查**:[`article-factcheck-audit`](../article-factcheck-audit/SKILL.md)(人名 / 日期 / 规格 / 引用 / 代码声称行为)
- **严谨性核查**:[`article-rigor-audit`](../article-rigor-audit/SKILL.md)(无证据的“编译器会优化 / 更快”类断言)

严格按这两个技能的流程和约束执行,本技能只是把它们串成一次调用。

## 流程

1. **读全文**,通读目标文章。
2. **事实轮**:标记需验证声明 → web search 查权威源 → 按 P0–P3 分级。
3. **严谨轮**:标记无证据的技术 / 性能断言 → 编译验证(见硬约束)。
4. **修正**:按 factcheck 的三要素(原文摘录 / RefLink / 验证路径)插入 `:::warning` / `:::details`;rigor 轮用真实汇编 / 输出替换空口描述。验证代码写入 `code/volumn_codes/vol{N}/`。
5. **报告**:输出修正汇总表 + 新增引用 + 新增验证代码 + 验证清单。

## 硬约束(行为纪律)

- **编译只到 `/tmp/`**:`g++ -std=c++XX -O{0,2} -o /tmp/xxx /tmp/xxx.cpp`,运行 `/tmp/xxx`,**分两次独立的命令调用,禁止 `&&` 串联**。
- **禁止**在项目目录跑 cmake / make / ninja 或建 build 目录。
- **禁止**把报告 / 日志写到 `/tmp/` 或任何位置 —— 报告直接作为返回文本输出。
- 只修改目标文章 + 对应 `code/volumn_codes/` 目录。
- 写作风格:按 [`writing-style.md`](../../style/writing-style.md) 执行。
