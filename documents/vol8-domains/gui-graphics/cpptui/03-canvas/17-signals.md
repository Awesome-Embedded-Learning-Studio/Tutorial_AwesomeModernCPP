---
title: "17 · 在终端画出四路模拟波形"
chapter: 3
order: 17
description: "在 34 列里画 16 个半拍，看看 SPI 时钟多出来的两列去了哪儿，再从 MISO 波形里读出一个字节。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["16 · 改颜色、换宽字和缩放后的重画"]
related: ["18 · 不按回车，程序也能收到按键吗？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 17 · 在终端画出四路模拟波形

您还记得[刚建好工程时打印的那行](../01-terminal/02-first-line.md) `通道  3/4` 吗？当时要是有人问笔者，您关掉的是哪一路，我还真答不上来。整个程序就两个数，一个 3，一个 4，连通道名都没给人家起。

现在可以答了。您看看这张图，顺便数数第一排时钟信号。靠左边的第一段低电平好像比旁边的长，难道这路时钟走得不准？

![48 列终端里运行波形示例，MOSI 保持关闭，时钟、接收和片选三路显示波形](../images/terminal/signals.png)

## 借来四根线

咱们借单片机上常见的 [SPI 串行外设接口](https://www.analog.com/en/resources/analog-dialogue/articles/introduction-to-spi-interface.html) 画一台小逻辑分析仪。要是您手边有一块用 SPI 读传感器的板子，拿逻辑分析仪接上去，就能看见几根线上各自的电平随时间怎么变。这里不用接板子，信号由程序自己造。

从主机这头看，SCK 是主机送出去的时钟，MOSI 是主机往外发数据的线，MISO 则把外设的数据送回来。CS 叫片选，咱们挑一个低电平选中的例子。图里关掉了 MOSI 的**显示**，没说这根线上没有数据。等会儿把它打开，您就知道主机发的是什么了。

笔者把图的左右两端选在传送一个字节的这段时间里。八个时钟周期，每个周期先低后高，正好十六个半拍。MISO 从高位开始送 `0x69`，也就是 `01101001`。您顺着图从左往右读，每两个半拍读一个数，碰到连续两个 1 时，线一直高着，得对着上面那排时钟才知道这里走了两位。

## 画线的时候，先问这一列是哪一刻

图宽 48 列，名字和它右边的空隙用掉 14 列，还剩 34 列。您要是给每个半拍都分两列，十六个半拍画完，最右边还空着两列。把它们都给最后一个半拍？最后那截可就比前面长一倍了。

笔者喜欢把这道题倒过来算。手上有第 `x` 列，问它落在时间轴的哪一个半拍里。波形从左往右编号 0 到 33，拿 `x` 乘 16 再除以 34，只取整数部分。于是 0、1、2 都落在第 0 个半拍，走到第 3 列才换到第 1 个半拍。您再代一下 17、18、19，它们也挤到同一个半拍去了。

从连续的时间轴选出每列要画的值，这里做了一次很简单的采样。绘图库把一条线画到有限的像素上，也得选择哪些位置着色。我们的纵向只有两行可用，倒省事了，高电平画上面，低电平画下面。请在 `~/my-tui` 中和 `main.cpp` 同级的位置新建 `wave.hpp`：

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

这里的 `x` 是波形内部的列号，落到画布上还得加 `left`。这样将来您把通道名那栏拉宽，只用告诉 `wave` 从哪一列起笔，四路共用同一条时间轴。`span` 小于 16 就不画了，因为这时连每个半拍分一列都办不到，有些跳变会从图上消失。

您看 `data` 里第一个数是 0，怎么 SCK 还有高低变化呢？`channel == 0` 时根本没查表，直接取 `half` 的奇偶。其余几路每两个半拍共用一位，`half / 2` 从 0 走到 7，拿 7 减去它，就从最高位读到了最低位。片选那路整段都是 0，偏偏 `last` 初值是高，于是第一列就有了一次下降沿。

至于上升沿，您从左下方沿着低电平走过来，碰到 `┘` 往上拐，遇到同列上面的 `┌` 往右走，这就走到高电平去了。下降沿请沿着 `┐` 和 `└` 走一遍。剩下的列只放一截 `─`，另一行留空。

::: warning 图上多出的一列不能拿来量时间
横向多分到一列，原来的半拍并没有变长。图的最右边还停在最后一个高半拍，没画时钟回到低电平和片选释放的过程。这是一张等间隔模拟数据的示意图，不含真实设备的采样时间。
:::

## 通道名放在哪一行

把 `main.cpp` 换成下面这段，`base/` 下的画布和状态行函数都可以直接用。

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

第 0 行留给 `base/status.hpp` 里的全局函数 `status`。从第 1 行起，每隔三行放一个 `names` 里的通道名。名字和高电平共用同一行，下一行画低电平，再空一行，免得把上一路的低电平看成下一路的高电平。四路占 12 行，加上状态行一共 13 行。

您可能已经发现了，费了好大功夫写的[差量渲染器](./16-repaint.md)怎么没用上？现在只想认一认波形，`plain()` 就够了。还可以直接把标准输出存下来比较，省得把终端上的颜色和光标位置也算进去。这里还没给程序加命令行选项。

请把终端开到至少 48 列宽，在 `~/my-tui` 里编译运行：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

<details>
<summary>想对照前面的构建记录和文字测试？</summary>

```text
[ 83%] Linking CXX executable tui
[100%] Linking CXX executable text_test
```

```text
100% tests passed out of 2
```

</details>

拿这份输出和开头的图对一对。沿着 SCK 数八个上升沿，MISO 能读出 `01101001`，CS 只在开头往下拐了一次。要是您发现同一个上升沿的两个拐角都错开了，请回去看一眼[终端实际画出的列宽](../02-text/11-width-probe.md)，这里假定画线的符号各占一列。

现在您把画布宽度从 48 改成 46，重新构建运行。留给波形的正好是 32 列。再换回 48 列，看 SCK 的第一个和第九个半拍，那两段低电平各多分到一列。这样就能分辨开头那两截长线到底来自时钟，还是来自画图的办法了。

## 把 MOSI 打开，怎么还是 3/4？

现在把 `main.cpp` 中 `if (i == 1)` 和 `else` 那两行换成这一句，别的地方先别动：

```cpp
        tui::wave(c, 14, y, i, 36);
```

重新构建运行，MOSI 在第一列就往上拐了。按刚才读 MISO 的办法读一回，应该是 `10110010`，也就是 `data` 里的 `0xb2`。可您抬头看一眼，四路都画出来了，顶部还写着 `通道  3/4`。

得，再回去把 `status(3, 4)` 改成 `status(4, 4)`。您关一路得改两个地方，开一路也得改两个地方，要是将来让用户随便按空格开关通道，谁去替他改这两个数呢？等[给每路信号装上开关](../05-scope/24-channels.md)的时候，咱们就让程序自己数。

试完把分支和状态行改回去，重新编译，和参考工程的 [`main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/main.cpp)、[`wave.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/wave.hpp) 对一对。眼下还有件更急的事，程序刚画完就退出了，咱们得[给它个机会听见您按下空格](../04-events/18-input-mode.md)。
