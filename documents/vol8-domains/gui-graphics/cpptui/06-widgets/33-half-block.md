---
title: "用一个字符画出上下两盏灯"
chapter: 6
order: 33
description: "CppTUI 第 33 课：新建 ui/icon.hpp，用上半块字符把一格拆成上下两个像素，三行八列画出图标，单色与彩色各验一遍"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["把文字画在自己的区域里"]
related: ["松手提交还是按 Esc 撤销？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 用一个字符画出上下两盏灯

[上一节·把文字画在自己的区域里](32-clipping.md)里，咱们把站牌装进了自己的小区域，那块区域矩形存进了控件里，绘图画的是它、点击查的也是它，两路查的都是同一份。可盯着终端画面看久了，有个别扭处笔者一直没动过：一个格子只能装一个字符，想画点阵小图标的话，一格一像素就得让六行八列的图案实打实占六行。省行数的办法藏在一个字符里，Unicode 的方框元素里有个上半块 ▀，咱们手里的这个 ▀ 天生就占满一整列，咱们给 ▀ 配色的话，上半块显示的是前景色，下半块显示的是背景色（字符表见 [U2580](https://www.unicode.org/charts/PDF/U2580.pdf)）。而一格配出上下两半，也就能装下两个像素了。所以本课做个独立小实验，`main.cpp` 咱们临时换成画图标，控件咱们一概不碰，`Canvas` 和终端输出的路子照旧。咱们手上的工程还是 `~/my-tui`，接着往下改就是了，终端还是 WSL2 里的 Arch Linux 加 GCC 16.2.1，环境从零搭起的步骤在[从空文件夹写出一行通道状态](../01-terminal/01-first-line.md)里，刚把环境跑起来的话正好接着练。

## 新建 ui/icon.hpp

咱们在 `ui/` 目录下新建 `icon.hpp`，全文给您贴在下面：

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

`rows` 是六行的点阵，一行放一个字节的像素，最高位是画在左边的，所以 `0x80U >> col` 就是从左往右逐个查对应的比特。咱们把相邻的两行并成一对，上行的像素记第 0 比特，下行的记第 1 比特，而 `top + 2 * bottom` 拼出来的索引正好拿去查 `blocks`，`blocks` 里装的是四样：0 是空格、1 是 ▀、2 是 ▄、3 是 █，这四样正好把一格拆出的四个状态盖满。六行八列的点阵并完就剩三行，屏幕上就省下了一半的行数。

您看上下两个点都亮的时候，咱们查表拿到的是 █，所以两个亮点共用一个前景色。要是您想让上面是绿色、下面是红色，咱们就给 ▀ 配上绿色的前景和红色的背景。下面的 `main` 里笔者就单独画了一格给您看。

表里定 `top` 做低位是咱们自己挑的约定，换成 `2 * top + bottom` 表也是成立的，不过 ▀ 和 ▄ 会对调，改的时候得连表一起对齐，不然每一对里的上下半块就换了座位，您看到的整张图并不会因此垂直翻转。`inline` 的用处在头文件这边：好几个 `.cpp` 都包含同一个 `icon.hpp` 的话，每个翻译单元里都会展开出一份 `icon` 的定义，没有 `inline` 的话链接器会把它们当重复定义拦下来，标了 `inline` 才算告诉链接器，这些同名定义指的是同一个函数。点阵是编译期就定好的常量，每次调用都是现算的，图标的像素一共就这几行，现算的开销咱们不心疼。

## 替换 main.cpp

咱们把工程根目录的 `main.cpp` 整份替换成下面这几行：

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

咱们开的画布是 19 列 3 行，两枚图标咱们左右各摆一枚，一枚带的是 `ink` 36、另一枚是 `ink` 0，正好备下单色和彩色两个版本的料。不过有一处得跟您交代清楚，本课的 `main` 只调了 `plain()`，而 `plain()` 交出来的只有字符、不带任何颜色，所以两枚图标在您自己的终端里同样是无色的，彩色渲染不是往后才有的事，[让终端画出整张画布](../03-canvas/13-full-frame.md)早就量过 `ink` 36 发出去的是 `\x1b[36m`，发的是青色，只是本例咱们没走发色的路，想看 `ink` 36 给图标上色是什么样的话，咱们就得让 `Canvas` 把颜色真正发出来。末尾咱们单独打印一个 ▀，前面垫的是 SGR 转义序列，SGR 是终端拿来控制字符样式的转义序列，32 设的是前景绿、41 设的是背景红，看看半块字符上了色到底长什么样。

## 编译跑一把

咱们回到 `~/my-tui` 里，跑法还是照旧的三步：

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui
```

咱们这边用的是 WSL2 里的 Arch Linux 和 GCC 16.2.1。本课的 `main` 不走 `tui::run`、也不认参数，您直接敲 `./build/tui` 就行了。咱们只贴出 `plain()` 打印的前三行纯文本，行尾的填充空格也略去了：

```text
 ▄█▄▄█▄     ▄█▄▄█▄
██▀██▀██   ██▀██▀██
 ▀█▀▀█▀     ▀█▀▀█▀
```

您看两枚图标印出来一模一样，因为 `plain()` 没把 `ink` 36 和 `ink` 0 的区别写出来。第四行是咱们单独输出的，支持 SGR 的终端会照着控制序列设置颜色，所以您只看到一个上绿下红的半块。

您把标准输出重定向到文件里，控制序列也就跟着存下来了。咱们直接用 `./build/tui | od -An -tx1` 看输出的十六进制字节。您找一下给半块上色的 `1b 5b 33 32 3b 34 31 6d`，开头的 `1b` 就是 ESC。您接着能找到 ▀ 的三个字节 `e2 96 80`，后面的 `1b 5b 30 6d` 把样式复位了，末尾的 `0a` 是换行。

咱们在工程根目录 `~/my-tui` 里照旧跑 `ctest --test-dir build --output-on-failure`，前几课加的 `status.line` 与 `text.width` 两条旧测试照常通过，本课没碰它们验的东西。

想多玩一会儿的话，点阵就是现成的画布：把 `rows` 里随便一个字节的某一位翻过来，跑一遍看是哪个像素变了。把 `0x80U >> col` 换成 `0x01U << col` 看着像是左右镜像的操作，不过画面不会变，原因是这套 `rows` 的六行（`0x24`、`0x7e`、`0xff`、`0xdb`、`0x7e`、`0x24`）每一行左右都是对称的，镜像回去还是它自己的模样。想亲眼看到镜像效果的话，得备一行不对称的点阵，比如把首行的 `0x24` 换成 `0x80`，掩码换好了再跑一遍，首行的那颗像素就会从左边跳到右边。把索引换成 `2 * top + bottom` 的话，每对里的上下半块就换了座位。而改一处看一眼，比咱们光盯着讲义琢磨来得快。真正的练习 CP05 在参考工程里另行导出：那边的芯片图标缺了一半细节，毛病出在上下两次取位读了同一行，您让画布坐标每前进一行时像素数组跟着前进两行，您改完跑测试，您看到的三格就该依次是 `▀▄█`，演示里的芯片由八行像素压成四行终端格。您还可以把任意一个输入位从 0 改成 1，猜猜终端里的哪半格会亮，您再跑一遍对答案。想给图标加影子的话，把图案下方再垫一行半亮的像素，那归您自选，不算在 CP05 的验收里。

本课的源码放在增量目录里，给您一个直达链接：[vol8-labs/cpptui/course/33](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/33)。里面装的是本课改动的两样东西，新建的 `ui/icon.hpp` 和换掉的 `main.cpp`，`status.line` 与 `text.width` 两条测试连同它们的 `CMakeLists` 都住在前面课程搭好的 `~/my-tui` 工程里，咱们本课沿用不动，您把它们按原来的路径放进去，整门课的工程就是这样一个增量一个增量拼起来的。
