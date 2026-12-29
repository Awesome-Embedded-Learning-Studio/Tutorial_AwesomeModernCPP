---
title: "卷八领域应用重写大纲"
status: draft
created: 2026-12-11
assignee: charliechen
---

# 卷八领域应用重写大纲

本大纲规划一件事：卷八重写到哪一层、先动哪个子域、其余子域怎么处置。用户 2026-12-11 定下卷八是明年三卷重写之一。重写的层级（篇目重排还是逐篇推倒）还没定，是本大纲的第一条待定事项，下面的方案先按「系统编程逐篇重写、其余子域打磨保留」提议。

## 定位

卷八回答一个问题：语言和工程方法学到手之后，到具体领域里怎么用。子域各管一个领域。F103 教程站和 TinyInferCpp 两个重点项目另有分区（`../embedded-f103/`、`../tiny-infer/`），本大纲不管它们的篇目，只定它们和其余子域的边界。

## Current Assets

2026-12-11 逐目录数的，篇数不含 index.md。

| 子域 | 篇数 | 标 polishing | 现状 |
|---|---|---|---|
| systems-programming | 41 | 41 | 总纲 1、思维基石 2、跨平台 3，Linux 侧 23（file-io 6、io-multiplexing 3、memory 4、process 5、terminal 2、time 3），Windows 侧 12（async-io 2、console 1、file-io 5、memory 2、process 2）。全部自述 LLM 初稿 |
| embedded | 61 | 19 | F103 八站 33 篇（env-setup 8、led 9、button 2、uart 2、time 5、patterns 7，i2c 与 f103-to-f407 是占位页），ZerOS 连载 28 篇，19 篇 polishing 全在 ZerOS |
| ai | 10 | 0 | TinyInferCpp stage0 到 stage2 |
| cpp-deep-dives | 6 | 0 | 指针语义系列，已完成 |
| data-structure | 5 | 0 | 手搓 mini STL |
| networking | 5 | 0 | socket 基础到 Reactor，含 lab0 |
| operating-system | 0 | 0 | 导读页，正文在 Cinux-Book |
| gui-graphics | 0 | 0 | 导读页，正文在 visor |
| algorithms、data-storage | 0 | 0 | 占位页 |

- 配套代码：`code/volumn_codes/vol8/`（systems-programming、networking、cpp-deep-dives），`code/volumn_codes/vol8-labs/`（ai、lab0-mini-reactor、ministl）。
- 英文镜像 128 / 128，逐篇对应。
- 系统编程首页写明「两大阵营并行」的主线：同一主题 Linux 用 POSIX 讲一遍，Windows 用 Win32 讲一遍，每篇文末有「另一侧怎么看」。`04-signal-basic` 的配套 README 存了七组实验的原始输出，是少数有实测记录的篇目。

## Gaps

- 系统编程 41 篇没有一篇审过，示例输出是否与正文一致没核过。
- F103 的 I2C 和 F407 迁移是占位页，模式站缺对象池、侵入式容器、中断安全三个专题。归 `../embedded-f103/`。
- 两个占位子域（algorithms、data-storage）和两个导读页没有写过去留。
- lib-selection.md 提议的三个新子域（科学计算、计算机视觉、语言互操作）和 LVGL、Dear ImGui 两条 GUI 线没有定。
- 各子域首页的「下一步」没有按总站的交接约定写（对方仓库的 Tag 或 SHA、前置、文件映射、构建测试命令、预期结果）。

## Scope

- 在范围内：逐个子域的处置决定，系统编程 41 篇的重写顺序和验收，ZerOS 连载的打磨，占位子域和导读页的去留，与 ST-Forge、ZerOS、Cinux-Book、visor 的交接写法。
- 不在范围内：F103 教程站的 I2C 和 F407 篇目（`../embedded-f103/outline.md`），TinyInferCpp 的 Stage 3 以后（`../tiny-infer/outline.md`），ESP32 第二平台（已放弃），Qt（归 Tutorial_AwesomeQt）。

## 方案

### 逐个子域的处置（提议）

| 子域 | 处置 | 理由 |
|---|---|---|
| systems-programming | 重写主线，逐篇 | 41 篇全是初稿，是全卷最大的质量欠账。两大阵营并行的结构保留，重写的是正文、示例和核对 |
| embedded/zeros | 打磨 | 28 篇里 19 篇 polishing，按「审过」梯队走，和 zeros 仓库互链 |
| embedded/f103 | 走 STM32 项目 | 见 `../embedded-f103/outline.md` |
| ai | 走 TinyInferCpp 项目 | 见 `../tiny-infer/outline.md` |
| cpp-deep-dives | 保留，补系列 2 | 指针语义已完成，六月规划的值类别与对象生命周期系列是下一个 |
| data-structure | 保留 | mini STL 五篇，algorithms 占位页的去留和它一起定 |
| networking | 保留，阶段 B 待定 | 五篇已成型 |
| operating-system | 导读页保留 | 正文在姊妹仓库，导读页按交接约定补 Tag 或 SHA |
| gui-graphics | 本站写 CppTUI，保留 visor 导读 | 2026-12-27 按[课程目录](outline-cpptui.md)启动九个单元，从空目录搭终端界面框架。visor 的正文仍在姊妹仓库 |
| algorithms、data-storage | 待定 | 做不做、何时做 |

### 系统编程怎么重写

重写的单位是篇。每篇过四道：结构按卷八已有规范重排（frontmatter 的 `cpp_standard`、`prerequisites`、`related` 写全），示例逐个编译并贴真实输出，文末「另一侧怎么看」核对两边概念确实接上，英文镜像同步。41 篇按主题成对推进，Linux 侧一篇配 Windows 侧一篇，保持两大阵营并行。

### 工作顺序（提议）

1. 总纲和思维基石两篇（raii、error），它们是全卷的入口。
2. 文件 I/O：Linux 6 篇配 Windows 5 篇。
3. 内存：Linux 4 篇配 Windows 2 篇。
4. 进程与信号：Linux 5 篇配 Windows 2 篇。
5. I/O 多路复用 3 篇配 Windows async-io 2 篇，交汇处接 networking 的 epoll 篇。
6. 终端 2 篇、时间 3 篇、console 1 篇、跨平台 3 篇。

## Dependencies

- 系统编程是 host 内容，不依赖开发板。示例在 Linux 和 Windows 各跑一遍，Windows 侧现在有没有实测记录要先盘。
- ZerOS 连载的改动要和 zeros 仓库对版本，zeros 仓库的规划写了「为新增或修改的篇章保留双向链接」。
- 导读页的交接按 Awesome-Embedded 学习地图的「版本怎样协作」写：对方给 Tag 或 SHA，随能力切片说明前置知识、文件映射、构建测试命令、预期结果、已知限制和迁移方式。
- 新子域和 GUI 两条线依赖 `../vol7-engineering/lib-selection.md` 审完。

## Acceptance

- [ ] 逐个子域的处置有定论，本大纲从 draft 转 active。
- [ ] 系统编程 41 篇逐篇过四道，frontmatter 的 polishing 标记全部摘掉，示例输出与正文一致。
- [ ] ZerOS 连载 19 篇 polishing 审过，和 zeros 仓库的互链双向可达。
- [ ] 两个占位子域、两个导读页、三个提议的新子域各有去处。
- [ ] `validate_frontmatter.py`、`check_links.py`、`check_quality.py` 保持全绿，英文镜像逐篇对应。

## 待定事项

1. **重写的层级。** 篇目重排为主，还是逐篇推倒重写。建议系统编程逐篇（都是初稿），其余子域只重排。
2. **占位子域的去留。** data-storage 六月规划是序列化与持久化 15 篇，algorithms 是工程数据结构六篇。建议今年不开，写进索引页的「不做什么」。
3. **LVGL、Dear ImGui、三个新子域。** 见 `../vol7-engineering/lib-selection.md` 待定事项第 2、3、4、5 条。
4. **Windows 侧实测记录。** 12 篇 Windows 文章的示例有没有在 Windows 上跑过并留记录，要先盘。
5. **networking 阶段 B 做不做。**
6. **工作顺序是按主题成对，还是先把 Linux 侧全部过完。** 建议成对，保持两大阵营并行的卖点。

## 附：复查命令

```bash
.venv/bin/python scripts/validate_frontmatter.py
.venv/bin/python scripts/check_links.py
.venv/bin/python scripts/check_quality.py documents/vol8-domains/systems-programming/
```
