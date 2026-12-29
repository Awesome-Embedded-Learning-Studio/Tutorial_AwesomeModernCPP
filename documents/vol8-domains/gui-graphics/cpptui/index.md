---
title: "CppTUI：从零写一个 UI 框架"
description: "在终端里做 GUI 实验。从一行通道状态写到能操作的逻辑分析仪、计数器、开发板配置器和仪表盘，带上自己的 C++23 工程一起试。"
chapter: 0
order: 0
platform: host
tags: [host, cpp-modern, intermediate, 工程实践]
---

# CppTUI：从零写一个 UI 框架

您手边有逻辑分析仪吗？没有也行，因为自从大学毕业了之后，我也没有了（lmao）。

笔者给您做了个假的。先点一下下面的「↓」，再按「空格」，最后点「↑」回到原处。留意一下，哪一路波形不见了？

<CppTuiScope />

要是您跟笔者一样，绕了一圈又停在 SCK 上，刚才关掉的应该是 MOSI。现在请您把下面这行字复制到聊天窗口里，发给一位没看到刚才那一幕的朋友。

```text
通道  3/4
```

您猜他能知道咱们关了哪一路吗？

有意思的地方就在这儿。咱们写的第一个程序，能给出的信息只有这么多。等到它能画出上面那幅图，您再关掉一路，程序得知道空格是按给谁的，还得把原来画好的波形擦掉，别让您对着一条早就关了的通道读数据。那些咱们平时用鼠标随手就做了的事，轮到自己写，居然都得费一番心思。

[咱们明明在写终端程序，怎么还谈起 GUI 来了？](./01-terminal/01-why-ui.md) 这篇是笔者给连载写的开头。您要是已经打开了编辑器，也可以直接[从空文件夹写出那一行字](./01-terminal/02-first-line.md)。

## 您上次写到哪儿了？

<ChapterNav variant="main">
  <ChapterLink num="1" href="01-terminal/" desc="01–07 · 把 10/10 改成 9/9，怎么多了个 10？">终端、光标与第一行状态</ChapterLink>
  <ChapterLink num="2" href="02-text/" desc="08–12 · 一串字放不放得下，该量什么？">字节、字素与中文排版</ChapterLink>
  <ChapterLink num="3" href="03-canvas/" desc="13–17 · 只改了一个字，终端要收多少字节？">画布和差量渲染</ChapterLink>
  <ChapterLink num="4" href="04-events/" desc="18–23 · 谁也没按键，窗口却变小了。">终端会话与事件循环</ChapterLink>
  <ChapterLink num="5" href="05-scope/" desc="24–28 · 把刚才那台逻辑分析仪写出来。">TinyScope：通道和波形</ChapterLink>
  <ChapterLink num="6" href="06-widgets/" desc="29–36 · 鼠标按住了一个按钮，还能反悔吗？">TinyCounter：控件与布局</ChapterLink>
  <ChapterLink num="7" href="07-board/" desc="37–43 · 浮窗外头的按钮明明还看得见。">TinyBoard：表单与窗口</ChapterLink>
  <ChapterLink num="8" href="08-monitor/" desc="44–50 · 暂停以后，为什么统计数字还能变？">TinyMonitor：动态仪表盘</ChapterLink>
  <ChapterLink num="9" href="09-integration/" desc="51–56 · 换成构建任务查看器，哪些代码不必再写？">同一套框架，再写一个程序</ChapterLink>
</ChapterNav>

如果您是来找某个设计的，笔者建议从自己用过的东西往回看。比如您写桌面程序时接过按钮的点击信号，可以来看看[这个点击到底怎么算出来的](./06-widgets/31-capture.md)。用过 Dear ImGui 的朋友，咱们去聊聊[每回都画，按钮还要不要留着](./06-widgets/29-widget-state.md)。这几篇只读前半段也能动手试，不必先把前面的工程补齐。

## 实验环境

网页里的小实验用浏览器模拟，您不用装东西。要自己写程序，请找一个 Linux 终端，源码存成 UTF-8。会写简单的 C++ 函数、能在命令行里编译并运行一个程序，就可以开工了。咱们把一路写下来的工程放在 `~/my-tui`。

| 要准备的工具                                  | 什么时候用到                                                                                               |
| --------------------------------------------- | ---------------------------------------------------------------------------------------------------------- |
| 支持 C++23 的编译器和标准库                   | 单文件示例用 `c++`，工程里还会用到 `std::format` 和 `std::expected`。                                      |
| Bash、`od`                                    | 比较程序和 shell 写出的字节。平时用别的 shell 也没关系。                                                   |
| CMake 3.20 或更新版本、CTest 和 Make 或 Ninja | 从[给状态行写测试](./01-terminal/07-test-status.md)开始，语言版本也交给工程指定。                          |
| 支持 UTF-8 和鼠标报告的终端                   | 做鼠标实验时要能上报按下、移动和松开。末尾的[恢复测试](./09-integration/51-restore.md)还需要能打开伪终端。 |

跟写到一半要对照代码，可以去看[示例工程说明](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/README.md)。前九个目录各保留一章末尾的工程，中途换下来的主程序在 `examples` 里。连载中间穿插了几篇只聊设计的文章，示例保留了原来的名字。您可以直接点正文里的源码链接，不用拿篇号去猜文件名。

::: details 文章里的终端截图是怎么来的？
笔者用 GCC 16.2.1 把对应的 C++23 示例编出来，在 Linux 的独立伪终端里用 zsh 启动。按键和鼠标报告回放到文中那一步，再截下 xterm.js 显示的画面。网页上能点、能拖的小实验则是另外写的模拟程序。

您看见的两行提示符是 Powerlevel10k 画的，配色和字号参照笔者平时的终端，右侧的时钟省略了。跟写时目录叫 `~/my-tui`，在仓库里跑实验时还能看到 Git 分支。等程序占满了整个终端，提示符暂时就看不见了。您不用装同一套主题。要是某个字占的位置不一样，咱们在[核对列宽](./02-text/11-width-probe.md)时正好要找这样的例子。
:::

## 想试试这四个程序？

参考工程的第十个目录里，笔者把四个程序放在了一起。它们用模拟数据，不用接开发板。您可以在仓库根目录执行下面的命令。终端开到 88 列、26 行左右，等宽字体，按 `Ctrl+C` 退出。

```bash
build=$(mktemp -d /tmp/cpptui-build-XXXXXX)
cmake -S code/volumn_codes/vol8-labs/cpptui/ch10-showcase -B "$build"
cmake --build "$build" --parallel 2
"$build/tinyscope"
```

![88 列 26 行的终端里运行 TinyScope，四路全开，焦点停在 SCK](./images/terminal/tinyscope.png)

上面这张才是本地运行的 TinyScope。您可以把页首的操作再做一遍。文章里最初的版本只认方向键和空格，等写到[分隔线](./05-scope/26-splitter.md)才能用鼠标拖动它。网页演示把几个阶段放到了一起，还带了一份操作记录，方便回头查自己按过什么。

在同一个终端里，把最后一行的 `tinyscope` 换成下面任意一个程序名就行。成品的按键比跟写时多，试到不一样的地方请以各自画面里的提示为准。

::: details tinycounter：按下和松手在不同的按钮上
先给计数加几次，按住「加一」，拖到「清零」上松手。再试一次，这回在松手前把鼠标挪回来。

![TinyCounter 在 46 列 13 行的窗口中显示计数 0，下面的加一按钮拿到了焦点](./images/terminal/tinycounter.png)
:::

::: details tinyboard：两扇一样的窗，窗外的按钮却只有一次能点
您看窗口底下这一排按钮。用「预览配置」打开确认框，点一下底下的「退出」。再试试「查看记录」打开的窗口。

![TinyBoard 的初始窗口，左侧选工程和芯片，右侧是采集设置，底部有预览配置、查看记录、切换配色和退出](./images/terminal/tinyboard.png)

下面这段操作回放里还拖动了窗口的右下角。

![TinyBoard 选芯片、预览配置、移动和缩放记录窗口的操作回放](./images/tinyboard.gif)
:::

::: details tinymonitor：暂停采样以后换个时间窗
按空格暂停，用左右键切换时间窗。留意采样编号和最低值、均值、峰值。您还可以试试 `"$build/tinymonitor" --plain 30 8`，看看只剩 30 列时哪些信息还在。

![TinyMonitor 采样中的终端窗口，左侧显示最近 12 秒的负载电流，右侧并排比较四路读数](./images/terminal/tinymonitor.png)
:::
