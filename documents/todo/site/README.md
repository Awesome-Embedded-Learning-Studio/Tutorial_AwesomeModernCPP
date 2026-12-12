# 站点外观

> 本仓 TODO 的一个分区，从 [TODO.md](../index.md) 的分区表点进来。
> 大纲：[outline-theme-packs.md](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/site/outline-theme-packs.md) 管站点主题包与可切换外观的设计。

这一分区管教程站点的外观：把 TAMCPP 默认主题整理成清单，让读者能在浏览器里导入别的主题包。2026-12 已定下第一阶段推进至默认主题架构等效与顺手修复，外部导入与示例主题留到后续。底线是只用 Typora 一类 Markdown 阅读器的读者不受影响，这一分区不改任何正文。

| 条目 | 状态 | 验证到哪一层 | 备注 |
|---|---|---|---|
| 定这一分区进不进今年范围 | 完成 | 审过 | 2026-12 定下本轮推进至默认主题架构等效与顺手修复，外部导入与示例主题留到后续 |
| 抽出四个主题组件 | 完成 | 审过 | `cover-art`、`progress-segments`、`reading-progress`、`hero-visual` 已抽出并带 `tp-*` 根类与 `override`/变体接口，桌面 1440px 与手机 390px 实测通过（2026-12 验收） |
| 站点变量整理成 `tamcpp.theme.json` 并写生成脚本 | 完成 | 审过 | 已整理 `site/.vitepress/theme/tamcpp.theme.json` 并写 `scripts/build_theme_tokens.ts`（挂在 `dev`/`build`/`build:single` 最前），收拢 7 处硬编码色及新增模块变量，同时补上 `--vp-c-bg-alt` 暖色、Mermaid 跟随暗色与 Shiki 正文同色（2026-12 验收） |
| 加主题运行时、存储键、首屏脚本和切换器 | 完成 | 审过 | 已落地 `theme-runtime.ts`、`config/head.ts` 共享首屏脚本与 `ThemeSwitcher.vue`（单主题时自动隐藏，多主题时现身），`pnpm test:theme` 7 条全绿（2026-12 验收） |
| 写 `site/themes/starter/` 模板和发布包校验脚本 | 进行中 | 草稿 | 清单与 `style.css` 校验脚本已落地在 `theme-schema.ts` 并经构建期与单测验证，剩余 `site/themes/starter/` 模板留到下一阶段 |
| 浏览器导入 | 未开始 | | IndexedDB 的存取、首屏变量快照（首屏脚本读取逻辑已就位）、含脚本的授权提示 |
| MC 示例主题 | 未开始 | | 从模板起 `site/themes/examples/minecraft/`，构建成 zip 走导入，逐项验收 |
| 一份只改强调色的测试主题 | 未开始 | | 声明层 `extends` 单改 `link` 已在 `theme-runtime.test.ts` 通过单测，完整 zip 导入验收留到下一阶段 |
| 修 `lastUpdated` 为 null 和周练侧栏没关 | 完成 | 审过 | `scripts/build.ts` 两处 `transformPageData` 已调用 `await sharedBase.transformPageData(pageData)`，41 卷全量构建后正文 `lastUpdated` 正常显示、周练页侧栏已关闭（2026-12 验收） |
| 修 `TerminalDemo` 长命令重播失效与高度抖动 | 完成 | 审过 | 改按真实行数统计、区分手动重播与自动跳过，并用 CSS Grid 隐藏占位层锁定最终高度，无头浏览器实测 0px 位移、并发重播生效（2026-12 验收） |

状态只有四种：未开始、进行中、完成、挂起。完成的条目留着，不删，历史看提交记录。「验证到哪一层」按本仓的梯队写：草稿、审过、发布。

## 交接

- 给 `../reading/` 用：站点设计变量已落进 `site/.vitepress/theme/tamcpp.theme.json` 并生成 `generated/tamcpp-tokens.css`，新组件与 `<details>` 样式可直接引用。
