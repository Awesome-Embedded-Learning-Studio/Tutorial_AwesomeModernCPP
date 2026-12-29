# Tutorial_AwesomeModernCPP

[English](documents/meta/README.en.md) | 中文

> 一个正在持续建设，尝试面向工程实践的现代 C++ 教程！我们希望 C/C++ 可以从语法律条中解放出来，从基础的语言特性逐步走向工程实践。尝试涵盖包括但是不限于C++基础的和现代的语法，标准库应用和分析、并发编程、性能分析到C++的工程化、领域应用与开源项目研读。
> 
> 第一行代码属于 Hello World，往后，每一行都属于你自己的世界。

> 好了别幻想了。试一试点一下下面的图片开始你的旅程！
<p align="center">
  <a href="https://awesome-embedded-learning-studio.github.io/Tutorial_AwesomeModernCPP/">
    <img src="documents/images/screenshots/01-home.png" alt="在线文档站首页预览 · 点击进入" width="860">
  </a>
</p>

![C++](https://img.shields.io/badge/C%2B%2B-11%20%7C%2014%20%7C%2017%20%7C%2020%20%7C%2023-blue?logo=c%2B%2B)
![Release](https://img.shields.io/github/v/release/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP)
![Tag](https://img.shields.io/github/v/tag/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP?sort=semver&label=tag)
![License](https://img.shields.io/github/license/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP)
![Build](https://img.shields.io/github/actions/workflow/status/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/deploy.yml?branch=main)
![AI agent ready](https://img.shields.io/badge/AI%20agent-ready-7C3AED)
<!-- COVERAGE_START -->
![English Coverage](https://img.shields.io/badge/en_coverage-100%25_%C2%B7_1048%2F1048_docs-green.svg)
<!-- COVERAGE_END -->

<p align="center">
  <a href="https://qm.qq.com/q/cD89HxtmUg">
    <img src="documents/public/qq-group.svg" alt="有疑问？QQ 交流群二维码 · 群号 1107100989" width="170">
  </a>
  <br>
  <a href="https://qm.qq.com/q/cD89HxtmUg">
    <img src="https://img.shields.io/badge/%E7%82%B9%E5%87%BB%E8%BF%99%E9%87%8C%E5%8A%A0%E5%85%A5%E6%88%91%E4%BB%AC-QQ%E4%BA%A4%E6%B5%81%E7%BE%A4_1107100989-12B7F5?logo=qq" alt="QQ 交流群（群号1107100989） · 点击加入" />
  </a>
</p>

---

## 嘿！这里有啥呢？

目前为止，我们一共有10个标准卷，所做的事情是尝试从 C/C++ 基础一路讲到现代语法，并发编程、性能分析、工程实践，和C++现在在一些领域的实战。

我们正在尝试让C++在您的指尖上即可触达，所以，我们正在争取每一篇文章都有可以直接运行的代码，并且将所有躺在屏幕上的概念联动起来，顺手，丢到CI机器验证

> 以此来尝试说明孩子们真没出错，写的代码没有手滑！

<p align="center">
  <img src="https://img.shields.io/badge/articles-430%2B-blue" alt="articles">
  <img src="https://img.shields.io/badge/C%2B%2B-11%20%7C%2014%20%7C%2017%20%7C%2020%20%7C%2023-009688" alt="C++ standard">
  <img src="https://img.shields.io/badge/embedded-STM32%20F1-FFC107" alt="embedded">
  <img src="https://img.shields.io/badge/examples-CMake%20%7C%20CI%20verified-3F51B5" alt="examples">
</p>

## 那谁可以来？

> 前情提要一下，这个仓库超级年轻，很多内容还在持续开发，甚至还有一些 LLM 的草稿等待打磨。可以的话点个小⭐观望一下~

正在打算系统的学 C/C++ 的 bro 们 · 有 C 或嵌入式经验的 bro 们 · 已会 C++ 想补齐工程能力的 bro 们 · 想看看对应领域下C++咋写的佬们

## 特色亮点

<table>
  <tr>
    <td width="50%" align="center"><h4>🔧 从语法到芯片</h4>我们正在把现代 C++ 写进 STM32F103 裸机。寄存器、中断、零开销抽象、交叉编译与链接脚本，一站一站打通，主角是 C++，芯片是道具。</td>
    <td width="50%" align="center"><h4>🎬 让概念动起来</h4>移动语义里指针怎么交接、find_if 停在哪一格，都做成了能播放、暂停、逐步点的动画。还有 800 多个终端动画卡片，命令一个字一个字敲进去，输出一行一行冒出来。</td>
  </tr>
  <tr>
    <td align="center"><h4>💻 不买板子，照样点灯</h4>拿 Renode 模拟器当验证环境，固件在虚拟 Blue Pill 上跑起来，寄存器和串口的输出就是证据。没板子也能跟着 26 个 commit，把 C++23 裸机 RTOS ZerOS 从空仓库写到 v0.1.0。</td>
    <td align="center"><h4>📇 C++ 特性参考卡</h4>42 张卡覆盖 C++98 到 C++23 的主要特性，每张带核心 API 签名、最小可编译示例、嵌入式适用性和编译器支持。忘了语法随手查，不用翻回整章教程。</td>
  </tr>
  <tr>
    <td align="center"><h4>🔍 读真源码 · 读真会议</h4>卷九把 Chromium 的 OnceCallback、WeakPtr、flat_map、NoDestructor 四个组件逐个读过，前后 55 篇。卷十收 CppCon 的 7 场演讲笔记，加上《CPU 眼里的 C/C++》11 站。</td>
    <td align="center"><h4>🌐 工程化 + 双语</h4>VitePress 站点带搜索、暗色主题，推一下就自动部署到 GitHub Pages。中文主线加英文翻译，800 多篇文档两种语言对照着读。</td>
  </tr>
</table>

## 马上开始

坐好了！点击下面的链接，这就是你最快的方式梭哈C++。

- [在线文档站](https://awesome-embedded-learning-studio.github.io/Tutorial_AwesomeModernCPP/)

本地派？不要怕孩子们，单走一个克隆：

```bash
git clone https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP.git
cd Tutorial_AwesomeModernCPP

pnpm install
pnpm dev
# 访问 http://localhost:5173/Tutorial_AwesomeModernCPP/
# 如果你是在WSL中，可能需要pnpm dev --host！
```

生产构建与预览：

> HINT: **网站目前不计划检查 Windows 下的构建，意味着你极大可能无法在 Windows 下完成我们项目的构建。如果需要支持，请 Issue 摇我们，或者自行fork修复。**

```bash
# 如果您的CPU核心大于4，我们推介加速构建，默认的构建脚本是为CI服务的，Github分配的机器有点小qaq
BUILD_CONCURRENCY=8 pnpm build
pnpm preview
# 访问 http://localhost:4173/Tutorial_AwesomeModernCPP/
```

想要跑起来代码？我们把每个示例做成了独立 CMake 工程、CI 编译验证过！任选一个目录即可构建：

```bash
cmake -S code/examples/chapter05/06_array_vs_stdarray -B build && cmake --build build -j${nproc}
```

## 内容导览

想知道如何开始？

→ [我想知道我从哪里开始呢](https://awesome-embedded-learning-studio.github.io/Tutorial_AwesomeModernCPP/roadmap/)

## 本地开发与质量检查

<details>
<summary>常用命令</summary>

| 命令 / 脚本                                            | 功能                                                                             |
| ------------------------------------------------------ | -------------------------------------------------------------------------------- |
| `pnpm dev`                                             | 启动 VitePress 开发服务器，支持热更新（PS：WSL看不到的朋友记得加一个--host穿透） |
| `pnpm build`                                           | 生产构建，按分卷并行构建并合并搜索索引                                           |
| `pnpm build:single`                                    | 使用 VitePress 单体构建                                                          |
| `pnpm check:links`                                     | 检查 Markdown 与组件内部链接有效性                                               |
| `pnpm preview`                                         | 预览生产构建结果                                                                 |
| `pnpm hooks:install` / `scripts/setup_precommit.sh`    | 安装 pre-commit 提交前检查                                                       |
| `pnpm coverage`                                        | 查看英文翻译覆盖率                                                               |
| `pnpm coverage:update`                                 | 更新 `README.md` 中的英文翻译覆盖率徽章                                          |
| `.venv/bin/python scripts/validate_frontmatter.py`     | 验证文章 frontmatter                                                             |
| `.venv/bin/python scripts/check_quality.py documents/` | 内容质量检查                                                                     |
| `.venv/bin/python scripts/build_examples.py --host`    | 编译主机侧 CMake 示例                                                            |
| `.venv/bin/python scripts/build_examples.py --stm32`   | 编译 STM32 示例工程                                                              |

</details>

## 如果你是维新派。。。可以使用 AI Agent 辅助！

本项目对 AI coding agent 开箱即用，也欢迎用 Agent 辅助学习与贡献！

- 🤖 [AGENTS.md](./AGENTS.md) —— 跨 agent 通用入口（Claude Code / Cursor / Copilot / Codex 等都读它）
- 📚 [用 agent 辅助 C++ 学习](./.github/learning-with-agents.md) + [C++ 常见误解 FAQ](./.github/faq.md)
- ✍️ 写作风格卡 [.agents/style/writing-style.md](./.agents/style/writing-style.md)，可复用技能在 [`.agents/skills/`](./.agents/skills/)

## 贡献

我们！热烈！欢迎！所有的朋友！修正文档！改进示例！补充章节！校对翻译！提交问题！

甚至哪怕是提出内容建议随手吐个槽！都是对我们的工作极大的帮助！

> 如果您有想法！欢迎向 [社区文章](https://awesome-embedded-learning-studio.github.io/Tutorial_AwesomeModernCPP/community/) 投稿。当然，请先阅读 [CONTRIBUTING.md](.github/CONTRIBUTING.md)~

如有问题，欢迎在 [GitHub Issues](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/issues) 中提交。

## 贡献者

我们认为，不管您是提出问题，还是帮忙贡献的朋友，都值得我们深鞠躬！这里感谢所有为本项目做出贡献的人！

感谢这些朋友！👉 [CONTRIBUTORS.md](documents/meta/CONTRIBUTORS.md)。

> 贡献方式详见 [CONTRIBUTING.md](.github/CONTRIBUTING.md)，不限于代码，包括界面设计、插画、问题反馈、内容建议~，都可以的！

## 致谢

我们相信软件工程是站在前人的肩膀上不断前进。这个项目也是。我们自己也是极大的受到下面这些项目和网站的启发。

致敬前辈！

- [modern-cpp-tutorial](https://github.com/changkun/modern-cpp-tutorial)
- [CPlusPlusThings](https://github.com/Light-City/CPlusPlusThings)
- [CppCon](https://www.youtube.com/user/CppCon)
- [C++ Reference](https://en.cppreference.com/)

## 许可证与联系方式

- **许可证**：[MIT License](./LICENSE)，你懂的，随便改，随意fork，随便部署和分发。让知识传播的更远~
- **Issues**：[提交问题](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/issues)，遇到任何疑问，或者发现代码存在显著问题，随意提，我们第一时间响应。
- **Email**：有啥问题欢迎向这个邮箱轰炸，看到了第一时间反馈：<725610365@qq.com>
- **QQ 群**：TAMCPP 交流群（群号 `1107100989`），[点这里一键加群](https://qm.qq.com/q/cD89HxtmUg)
- **组织**：这个项目隶属于[Awesome-Embedded-Learning-Studio](https://github.com/Awesome-Embedded-Learning-Studio)！
