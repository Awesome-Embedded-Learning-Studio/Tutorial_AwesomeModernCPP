---
title: "在终端画出四路模拟波形"
chapter: 3
order: 16
description: "CppTUI 第 16 课：按高低电平与一列一格，把四路模拟 SPI 波形逐列推上画布，用 plain() 交出与纸稿逐格一致的纯文本一帧。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["改颜色、换宽字和缩放后的重画"]
related: ["不按回车，程序也能收到按键吗？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 在终端画出四路模拟波形

[改颜色、换宽字和缩放后的重画](15-repaint.md)那一课咱们验完了整屏与差量两档重画，`~/my-tui` 工程还是原样接着用的，`base/` 下的东西咱们也一个字不动。这一课笔者想陪您把第 1 课随手打印的那行 `通道  3/4` 变成真的界面，也就是把四路模拟的 SPI 波形按通道循序画上画布。而程序此刻还没接命令行参数，好在把画布打成纯文本一帧的本事 `plain()` 早就有了，是画布那一课就备下的，咱们这一课直接把它用起来，而验收标准也朴素，`plain()` 交出的那一帧，得跟咱们的纸稿逐格一致。

## 从高低电平到纸稿

SPI 是嵌入式里最常见的板级总线，咱们这一课就用它来练手。它的四根线各管一件事，SCK 是管时钟的，节拍是主机敲的。MOSI 是主出从入的信号线，主机顺着它把数据推给了从机。MISO 反了过来，从机把数据顺着它送了回来。CS 管的是片选，而平时它悬在高电平，要压到低电平才算选中了对方。

咱们这一帧模拟的时序自己定：咱们定的是一帧传 8 个位，而每个位占两个半拍，凑出来的一共是 16 个半拍。SCK 平时是待在低电平的，每逢第 2、4、6 这些偶数位置上的半拍就拉高，这样凑出的就是 8 个完整的脉冲。MOSI 这一课是关着不画的，咱们让它的位置上写一行“通道已关闭”。咱们给 MISO 的数据是一个字节 `0x69`，而写成二进制是 `01101001`，而高位在前，一个位挨着一个位地排。CS 是低有效的，起始咱们算它悬在高处，一开帧就压到了低处，之后的整帧都待在低处，所以它只有第一列那一次下跳沿。

咱们把纸稿按三行一组来画，每路占的是三行：放名字的一行，画高电平横线的一行，还有画低电平横线的一行，而路与路之间空一行，画布顶部留给 `status(3, 4)` 拼出的那行。波形咱们逐列画，电平不变的话就画一段 `─`，变了的话就用带拐角的符号接过去。

## 新建 wave.hpp

咱们在 `~/my-tui` 里与 `main.cpp` 同层的目录下新建一个 `wave.hpp`，内容是下面这样的：

```cpp
#pragma once
#include "base/canvas.hpp"
#include "base/status.hpp"
#include <array>

namespace tui {
inline constexpr std::array<std::string_view, 4> names{"SCK 时钟", "MOSI 发送", "MISO 接收",
                                                       "CS 片选"};

inline void wave(Canvas& c, int left, int row, int channel, int ink) {
    constexpr std::array<unsigned, 4> data{0, 0xb2, 0x69, 0};
    const int span = c.cols() - left;
    if (span < 16) return;
    bool last = channel == 3;
    for (int x = 0; x < span; ++x) {
        int half = x * 16 / span;
        bool high = channel == 0 ? half % 2 != 0 : (data.at(channel) >> (7 - half / 2)) & 1U;
        if (high == last) {
            c.put(left + x, row + (high ? 0 : 1), "─", ink);
        } else {
            c.put(left + x, row, high ? "┌" : "┐", ink);
            c.put(left + x, row + 1, high ? "┘" : "└", ink);
        }
        last = high;
    }
}
}  // namespace tui
```

咱们逐段来看。`names` 放的是四路的名字，`string_view` 是只读的字符串视图，字面量装进去是不复制字符的。`data` 里放的是各路的高低电平表，MISO 对应的就是 `0x69`，通道 1 这一帧是没画的，那个 `0` 只是占个位置的。`span` 算的是从名字右边到画布右缘的列数，不足 16 列的话连一个位都摊不开，咱们就直接不画。`last` 记着上一列的电平，片选那路是把起始当成高的，这样的话第一列才画得出下跳沿。循环里的 `half` 算出这一列落在第几个半拍，时钟那路看的是半拍的奇偶，数据那路是拿 `7 - half / 2` 从高位往低位取位的。电平没变的话就横向补一段 `─`，高处的线画在上行、低处的线画在下行。变了的话咱们就在同一列放两个拐角符号，变高的时候用 `┌` 接 `┘`，而变低反过来用 `┐` 接 `└`。

## 替换 main.cpp

咱们来替换 `main.cpp` 的全部内容，新的全文是下面这样的：

```cpp
#include "wave.hpp"
#include <iostream>

int main() {
    tui::Canvas c(48, 13);
    c.put(0, 0, status(3, 4));
    for (int i = 0; i < 4; ++i) {
        int y = 1 + 3 * i;
        c.put(0, y, tui::names[i]);
        if (i == 1) c.put(14, y, "通道已关闭");
        else tui::wave(c, 14, y, i, 36);
    }
    std::cout << c.plain();
}
```

咱们把画布定成 48 列 13 行，四路各占三行正好用掉了 12 行，加上顶部一行就不挤也不空了。每路开头的 14 列留给名字，波形的 `left` 就从 14 起算。`status` 是 `base/status.hpp` 给的全局函数，顶部那行就是它拼出来的。这一课的程序还没接 `--plain` 之类的参数，所以画面就靠 `plain()` 交出的纯文本这一帧。

## 实测

咱们回到 `~/my-tui` 目录里来构建：

```bash
cmake -S . -B build
```

```bash
cmake --build build --parallel 2
```

笔者摘录的是各目标依次编译链接里的两行，其余的省略了：

```text
[ 83%] Linking CXX executable tui
[100%] Linking CXX executable text_test
```

构建完了咱们接着跑一遍测试：

```bash
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

两个旧的测试照旧通过，也就是说咱们往 `main.cpp` 里加东西没有碰坏别人。接着咱们把程序跑起来：

```bash
./build/tui
```

![根据程序的 48 列输出逐格重绘，MOSI 保持关闭，时钟、接收和片选三路显示波形](../images/lesson16-wave.svg)

笔者把程序输出的 48 列、13 行按格子画在了图里。咱们拿这一帧对着纸稿逐格核：SCK 画出了八个脉冲，MISO 是按 `01101001` 高低起伏的，CS 的下跳只有一次，而 MOSI 停着的还是“通道已关闭”，波形逐格是一致的，验收算是过了。波形到了右缘就戛然而止，因为右边的末列还处在最后一个半拍里，咱们没有给下一次电平变化多画一列。

## 三十四列的余量

48 列减去左边的 14 列，波形摊到的是 34 列，可 16 个半拍是除不尽 34 的。咱们写代码时没给这个除法写特判，靠的是 `half = x * 16 / span` 这一句整数运算：多数的半拍摊到两列，多出来的两列落给了第 1 个和第 9 个半拍，各自摊到的是三列，而它们碰巧都在低电平上，实测输出里行头多出来的 `───` 和宽出来的 `└──┘` 对上的就是它们。要是咱们把画布改窄，`span` 是会跟着变的，余量就自动重新分了，一处特判都不用咱们加。

边沿符号的方向也有讲究，咱们对着输出看就明白了。电平变高的时候，低电平的横线是在下行收尾的，所以下行放的是 `┘`，而高电平从这一列的上行起头，上行的起头放的是 `┌`。变低的话就把这对符号倒过来用。上下两行各画各的，拐角符号把它们在同一列接了起来，波形看着才是连续的一条。

## 动手试一把

MOSI 这一课是关着的，咱们把它打开试试。您还得把顶行的 `status(3, 4)` 改成 `status(4, 4)`。办法是把 `main.cpp` 里 `if (i == 1)` 的两行换成一句：

```cpp
        tui::wave(c, 14, y, i, 36);
```

改完了咱们重新构建再跑，MOSI 那行该画出来的就是 `0xb2` 也就是 `10110010` 的八个位，第一列有一次从低到高的起跳，而各位的高低段数跟 MISO 对着数就能核。试完咱们把状态行和绘图分支都改回原样，而再构建一遍之后画面就复原了，顶行还是原来的 `通道  3/4`，试坏了也能改回去。

## 本课小结与下一步

这一课咱们从高低电平和一列一格推出了四路波形，把波形循序画上了画布，`plain()` 交出的纯文本一帧跟咱们的纸稿逐格一致，34 列的余量靠整数除法自动摊匀。画面是有了，而下一课要解决的是输入：咱们要在独立的终端里保存原设置、准备好定时恢复，分别改动按行读取、回显和信号处理的设置，看输入是在什么时候送达的，屏幕上显示的是字符还是什么都没有，而按了 `Ctrl+C` 会发生什么，再看原始模式一次改了哪些设置。

本课源码：[`main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/main.cpp)、[`wave.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/wave.hpp)。
