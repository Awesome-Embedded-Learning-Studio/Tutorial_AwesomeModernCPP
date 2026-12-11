# 站点外观

> 本仓 TODO 的一个分区，从 [TODO.md](../index.md) 的分区表点进来。
> 大纲：[outline-theme-packs.md](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/documents/todo/site/outline-theme-packs.md) 管站点主题包与可切换外观的设计。

这一分区管教程站点的外观：把 TAMCPP 默认主题整理成清单，让读者能在浏览器里导入别的主题包。年度规划没有列这一块，进不进今年范围等你定。底线是只用 Typora 一类 Markdown 阅读器的读者不受影响，这一分区不改任何正文。

| 条目 | 状态 | 验证到哪一层 | 备注 |
|---|---|---|---|
| 定这一分区进不进今年范围 | 未开始 | | 不进就写进 TODO.md 的「不做什么」，大纲留着 |
| 抽出四个主题组件 | 未开始 | | `cover-art`、`progress-segments`、`reading-progress`、`hero-visual`。验收是改造前后页面没有肉眼可见的变化 |
| 站点变量整理成 `tamcpp.theme.json` 并写生成脚本 | 未开始 | | 生成的 `:root` 和 `.dark` 与现在 `custom.css` 里的逐值一致。挂在 `pnpm build` 和 `pnpm dev` 的最前面 |
| 加主题运行时、存储键、首屏脚本和切换器 | 未开始 | | 此时列表里只有 TAMCPP |
| 写 `site/themes/starter/` 模板和发布包校验脚本 | 未开始 | | 校验脚本同时给构建期读 TAMCPP 清单和浏览器导入用 |
| 浏览器导入 | 未开始 | | IndexedDB 的存取、首屏变量快照、含脚本的授权提示 |
| MC 示例主题 | 未开始 | | 从模板起 `site/themes/examples/minecraft/`，构建成 zip 走导入，逐项验收 |
| 一份只改强调色的测试主题 | 未开始 | | 证明接口是通用的，做完不留在仓库里 |
| 修 `lastUpdated` 为 null 和周练侧栏没关 | 未开始 | | 大纲附二。`build.ts` 生成的配置盖掉了 `shared.ts` 的 `transformPageData`。不在大纲范围，顺带记 |

状态只有四种：未开始、进行中、完成、挂起。完成的条目留着，不删，历史看提交记录。「验证到哪一层」按本仓的梯队写：草稿、审过、发布。

## 交接

- 给 `../reading/` 用：新组件依站点主题的设计变量（颜色、间距、圆角）实现，设计变量先定。
