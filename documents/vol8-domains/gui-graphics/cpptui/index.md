---
title: "CppTUI：从空文件夹写一个终端界面框架"
description: "入口页：在 ~/my-tui 从一个空文件夹用 C++23 一步步写自己的终端界面框架，九个单元从一行状态走到毕业设计，每个设计都交代缘由与历史"
platform: host
tags:
  - cpp-modern
  - host
  - intermediate
---

# CppTUI：从空文件夹写一个终端界面框架

## 从空文件夹开始

请从[空文件夹里的一行通道状态](./01-terminal/01-first-line.md)开始，在 `~/my-tui` 写出自己的程序。咱们会让 `通道  3/4` 随您的按键更新，再把显示文字和处理按键的代码用到别的程序里。

如果您已经写到一半，可以从下面的单元找到上次读到的课：

- [终端、光标与第一行状态](./01-terminal/index.md)
- [字节、字素与中文排版](./02-text/index.md)
- [画布和差量渲染](./03-canvas/index.md)
- [终端会话与事件循环](./04-events/index.md)
- [TinyScope：通道和波形](./05-scope/index.md)
- [TinyCounter：控件与布局](./06-widgets/index.md)
- [TinyBoard：表单与窗口](./07-board/index.md)
- [TinyMonitor：动态仪表盘](./08-monitor/index.md)
- [框架复用与毕业设计](./09-integration/index.md)

您可以一直用自己的工程跟着写。想对照代码，请打开[十站示例工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/README.md)。前九站各对应一个单元，直接构建就能看到单元末的程序。单元中途换过的主程序放在各站的 `examples` 目录，按课号命名。第十站放着下面展示的四个成品。

## 实验环境

咱们在 Linux 终端里做实验。您可以用自己喜欢的编辑器，源码请保存为 UTF-8。

| 工具 | 用途 |
| --- | --- |
| 支持 C++23 的编译器和标准库 | 用到 `std::format` 和 `std::expected`。单文件命令用 `c++` 举例，您可以换成自己的编译器命令。从第 6 课起，语言标准由工程配置指定。 |
| CMake 3.20 或更新版本、配套的 CTest | 从第 6 课开始配置工程、运行测试。请准备一种 CMake 支持的构建工具，例如 Make 或 Ninja。 |
| Bash、`od` | 第 2 课用脚本比较输出字节。您不用更换日常使用的 shell。 |
| 支持 UTF-8 的终端 | 交互示例需要终端能报告鼠标事件。第 49 课的自动测试还要能打开伪终端。 |

## 成品体验（可以跳过）

这张图是 TinyScope，一个模拟出来的逻辑分析仪。左边写着「通道 4/4」，四条通道前面都有 `[x]`。高亮停在 SCK 那一行，上下键挪动它，空格开关高亮所在行的通道：关掉一条，4/4 就变成 3/4，这条通道的波形也不再出现。

下面的操作描述的是参考工程里的成品程序。课程里咱们自己写的那一版按键和画面是按教学需要精简过的，和成品不完全一样，别拿成品的按键去按自己写的程序。

把程序跑起来后，按一遍 ↓、空格、↑：焦点走到 MOSI，空格把它关掉，再按 ↑，高亮回到 SCK，MOSI 仍显示关闭。高亮挪去了别的行，被关掉的通道还关着，「焦点在哪一行」和「这条通道开没开」是分开记的两份状态。

![TinyScope 的示例画面，左侧通道列表写着 4/4，SCK、MOSI、MISO、CS 四条通道都带 [x]，右侧是四条波形](./images/tinyscope.png)

## 想试试这四个程序？

这些程序用模拟数据，不用接开发板，也不用装图形环境。

把终端开到 88 列、26 行左右，选等宽字体。在咱们这个仓库的根目录执行下面的命令，最后一行会打开图里的 TinyScope。

```bash
build=$(mktemp -d /tmp/cpptui-build-XXXXXX)
cmake -S code/volumn_codes/vol8-labs/cpptui/ch10-showcase -B "$build"
cmake --build "$build" --parallel 2
"$build/tinyscope"
```

按 `Ctrl+C` 退出。在同一个终端里，您可以把最后一行的 `tinyscope` 换成 `tinycounter`、`tinyboard` 或 `tinymonitor`，试试下面几个画面。

### TinyCounter：松手时，鼠标已经不在按钮上了

在「加一」上按住鼠标，拖到「清零」上再松手，两个按钮都不该触发。问题是：按下时鼠标在「加一」上，松手时已经站在「清零」头顶，程序靠哪份记录判断这次点击算谁的？

<details>
<summary>TinyCounter 的画面</summary>

![TinyCounter 的示例画面，上方面板里是计数值 0，下方是加一和清零两个按钮](./images/tinycounter.png)

</details>

### TinyBoard：按钮看得见，点了没反应

点「预览配置」会弹出确认框，底下的窗口被它拦住：去点仍然画着的「退出」按钮，程序没反应。在确认框里点「应用到模拟器」，进度走完，打开「查看记录」，再点窗外的按钮，这回却有反应。两扇窗用的画法是同一套，差别在哪，让一次点击落了空？

<details>
<summary>TinyBoard 的操作回放</summary>

![TinyBoard 的操作回放，选芯片、启用 SPI、调采样频率、打开确认框、移动和缩放记录窗口、切换配色](./images/tinyboard.gif)

</details>

### TinyMonitor：暂停了，统计还在变

按空格暂停，曲线不动了。再按左右方向键在几个时间窗之间切换，右上角的采样编号没有动，图下方的最低值、均值、峰值却可能跟着变。暂停到底停住了什么，又没停住什么？

<details>
<summary>TinyMonitor 的画面</summary>

![TinyMonitor 的示例画面，主图是负载电流曲线，右侧是电压、功率、温度几个缩略通道，图下方标着最低值、均值与峰值](./images/tinymonitor.png)

</details>

## 连载会怎么写

连载正文会从一个空文件夹起手，用 C++23 一步一步搭出自己的终端界面框架，不从现成的界面库开始。课程的第一行就是 `通道  3/4` 这样的状态行，等到需要原地刷新，再回头追问回车和换行为什么是两回事，引出控制序列，顺带讲它们的历史和设计取舍。每个设计都交代为什么这样定、从哪个问题里长出来。

界面上的选择也都具体。去掉颜色，靠焦点条、勾选和留白照样分得清信息，TinyScope 的高亮行和行间空隙就是例子。仪表盘在 88 列、26 行下的主图本来就是盲文字符拼的点阵，右侧一列方块条是各通道的缩略图。缩到 30 列、8 行，主图和底部的按键帮助还在，右侧的缩略图消失。装好之后您可以自己试 `"$build/tinymonitor" --plain 30 8`，哪些必须留、哪些可以舍，缩一把就知道。

## 课程版和参考工程差在哪

两边是同一套设计，代码量不一样：

- 您在各课里可以直接修改自己的程序做选做练习。对照示例时，请注意文章末尾链接里的课号，同一单元的几课可能共用同一份头文件。
- 本页演示的是四个参考程序。您在课上写的是教学精简版，按键和画面请以当课代码为准。
