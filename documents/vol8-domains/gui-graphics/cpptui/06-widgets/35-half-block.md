---
title: "35 · 用一个字符画出上下两盏灯"
chapter: 6
order: 35
description: "给 8×6 的点阵图标留三行地方。用半块字符合并相邻两行，再换一个不对称的图案检查左右有没有画反。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["34 · 把文字画在自己的区域里"]
related: ["36 · 松手提交还是按 Esc 撤销？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 35 · 用一个字符画出上下两盏灯

[上回](./34-clipping.md)咱们还在计较按钮多拿到一列，够不够再写一个汉字。这回笔者手里有张八列、六行的小图，您能不能帮我把它画进只有三行的地方？一个亮点都别去掉。

```text
..#..#..
.######.
########
##.##.##
.######.
..#..#..
```

要是您以前给单片机上的小屏幕画过字模，这种图大概很眼熟。每个 `#` 点亮一个像素，`.` 留空。第一行写成二进制就是 `00100100`，用十六进制写是 `0x24`。要画到终端里，按一个字符格放一个点的办法，怎么省也得六行。

诶，您看看这三个字：`▀▄█`。

## 一列里面有上下两个点

在 [Unicode 的 Block Elements 字符表](https://www.unicode.org/charts/PDF/U2580.pdf)里，`U+2580` 是上半块 `▀`，`U+2584` 是下半块 `▄`，`U+2588` 是实心的整块 `█`。笔者还少写了一个，整格都不亮怎么办？打一个空格就行了。

把图的前两行放在一起，从最左边起，一次读一列。第一列上下都空，第二列只亮下面，第三列上下都亮。没等您读完，头三个格子要画的字就有了：空格、`▄`、`█`。

| 上面的点 `top` | 下面的点 `bottom` | `top + 2 * bottom` | 送到画布的字符 |
| --- | --- | --- | --- |
| 0 | 0 | 0 | 空格 |
| 1 | 0 | 1 | `▀` |
| 0 | 1 | 2 | `▄` |
| 1 | 1 | 3 | `█` |

这里有两种数法，容易把人绕进去。读原图的一行，从最高位往最低位走，高位在左边。到了一个格子里，笔者却拿最低位记上面的点，第二位记下面的点。这一回数的是查表用的下标，您把表里的上下半块一起对调，也可以让上面的点占第二位。

在 `~/my-tui` 里新建 `ui/icon.hpp`。把上面那张图的六行都写进 `rows`，再把那张表最右边的一列填进 `blocks`：

```cpp
#pragma once
#include "../base/canvas.hpp"
#include <array>

namespace tui {
inline void icon(Canvas& c, int x, int y, int ink) {
    constexpr std::array<unsigned, 6> rows{0x24, 0x7e, 0xff, 0xdb, 0x7e, 0x24};
    constexpr std::string_view blocks[] = {" ", "▀", "▄", "█"};
    for (int pair = 0; pair < 3; ++pair) {
        for (int col = 0; col < 8; ++col) {
            auto mask = 0x80U >> col;
            int top = (rows[2 * pair] & mask) != 0;
            int bottom = (rows[2 * pair + 1] & mask) != 0;
            c.put(x + col, y + pair, blocks[top + 2 * bottom], ink);
        }
    }
}
}  // namespace tui
```

您不妨挑原图中间有两个洞的那一对看看。`pair` 是 1，上面一行 `0xff`，下面一行 `0xdb`。从左数第三个点，`col` 是 2，对应的 `mask` 是 `0x20`。上面这位有，下面那位没有，所以画出来应该是 `▀`。待会儿看第二行的时候就去找它。

原来一幅图有 48 个能独立开关的点，现在画布上只占 24 个字符格。到这里没丢掉哪一颗灯的开关，可两颗灯的颜色就没这么自由了。看 `c.put` 的最后一个参数，整个格子只给了一份 `ink`。上下都亮的时候，`█` 只能把两边涂成同一种前景色。

## 上面要绿灯，下面要红灯呢

请暂时把工程根目录的 `main.cpp` 换成下面这个小程序。计数器的头文件都留着。今天不需要等按键，画好图直接退出就行。

```cpp
#include "ui/icon.hpp"
#include <iostream>

int main() {
    tui::Canvas c(19, 3);
    tui::icon(c, 0, 0, 36);
    tui::icon(c, 11, 0, 0);
    std::cout << c.plain();
    std::cout << "\x1b[32;41m▀\x1b[0m\n";
}
```

在工程目录里执行。这个入口没有调 `tui::run`，不用再加 `--plain`。

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui
```

前三行是 `c.plain()` 打出来的图标。您找到图标第二行从左数的第三格了吗？再往下看，左下角还有一小格带颜色的。

![两个图标都用相同的浅色块字符画出，第四行单独写出的半块字符上绿下红](../images/terminal/half-block.png)

明明左边传了 36，右边传了 0，为什么图标看起来一模一样？因为咱们走的是纯文本输出，连[渲染器](../03-canvas/14-full-frame.md)都没请来。`plain()` 没把格子里的 `ink` 带出去。倒是第四行，笔者绕开画布，自己往终端发了一条设置样式的命令，您在支持这些颜色的终端里应该能看见上绿下红的一格。

这次用的是 `▀`。按 [xterm 的 SGR 说明](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)，32 把前景设为绿色，41 把背景设为红色。字形占了上半格，下半格就露出了底色。等这一格写完，用 0 恢复样式，免得命令行也跟着换了颜色。

您可以运行 `./build/tui | od -An -tx1`，从末尾往前找。最后的 `0a` 是换行，前面的 `1b 5b 30 6d` 恢复样式，再往前 `e2 96 80` 就是 `▀` 的 UTF-8 字节。给它配色的那一串是 `1b 5b 33 32 3b 34 31 6d`。您看，为了给这一个字配两种颜色，光前面那段控制序列就占了 8 个字节。节省了画面的行数，输出的字节数可得另算。

::: warning 如果准备把双色图标接进差量渲染器
别只顾着把设置背景的字节塞进 `Cell::text`。画布还得知道这格占几列，前后两帧只换了底色也得能比出来。笔者会给样式添一项背景色，让渲染器负责发控制序列，还要保证后面的普通文字能换回自己的底色。字体若给块字符留了空隙，实际屏幕上也可能看见细缝，您可以和纯文本里的格子位置分开查。
:::

## 画反了也看不出来的图

把 `0x80U >> col` 换成 `0x01U << col`，重新构建，运行一下。这回明明从右边开始取点，怎么图还是原来的图？您把开头那六行从右往左读，每行都跟从左往右读一样。笔者挑来演示的图，拿来查左右方向还真不合适。

只把第一行的 `0x24` 改成 `0x80`，让它只亮最左边一个点。拿原来的掩码和刚改过的掩码各画一次，您就能看到这颗灯从一边跑到了另一边。想查上下的顺序，可以把前两行改成 `0xa0` 和 `0x60`，用原来的掩码读，头三格应该依次是 `▀▄█`。这时候再只把下标换成 `2 * top + bottom`，您会看到前两个字对调了，最下面一行可没跑到最上面去。

试完恢复原来的点阵、掩码和下标，再运行 `ctest --test-dir build --output-on-failure`。状态行和文本宽度的测试照常通过，不过要把这张图也交给电脑检查，笔者会把刚才那组不对称的点留下来。

刚才咱们用三行放下六行的点，靠的是一个字符里能表示几种不同的图案。接下来要在[只有 21 格的滑块上调出 101 个数](./36-slider.md)，您看还挤得下吗？

对照源码：[`ui/icon.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/ui/icon.hpp)、[`examples/lesson33.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson33.cpp)。
