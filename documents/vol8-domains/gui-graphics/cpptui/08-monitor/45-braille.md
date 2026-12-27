---
title: "在一个盲文字符里画八个点"
chapter: 8
order: 45
description: "CppTUI 第 45 课：新建独立的 plot 点阵库，用一个盲文字符里的两列四行画满八个点，讲清点位编号为什么不是行序、U+2800 区段与三字节 UTF-8 编码怎么落到字节，再用 OR 与 XOR 各做一轮叠点实验。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["同一批采样，为什么两幅图看起来不一样？"]
related: ["少了一段采样，折线该在哪里断开？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 在一个盲文字符里画八个点

上一课咱们在[同一批采样，为什么两幅图看起来不一样？](44-scale.md)里看清了刻度怎么放大和缩小波动，结尾留了话：一行八级的高度不够用，该把画图这件事从主程序里分出来了。这一课咱们就把家分了：新建一个独立的 `plot` 库，把盲文字符当成了点阵，一个字符里就塞下了两列四行共八个点。咱们丢几个坐标进去，看看格子的位置和点的数量都对不对，对得上才算过了验收。

## 盲文的八个点位

咱们见到的盲文每一格是两列四行，国际通行的点位编号是下面这样排的：

```text
(1) (4)
(2) (5)
(3) (6)
(7) (8)
```

咱们盯着上面手画的编号就能看出，点位编号其实并不按行走。左列从上到下排的是 1、2、3，右列排的是 4、5、6，底下另起的一层是 7 和 8。这套顺序是盲文标准定下的，编码的时候每一位正好对应点号减一，所以位序表写成下面这样，看着是乱的，其实一点不乱：

```cpp
constexpr int bits[4][2] = {{0, 3}, {1, 4}, {2, 5}, {6, 7}};
```

表是按行、列的顺序读的：第 0 行的左列是点 1，对应的位是 0，第 3 行的右列是点 8，对应的位是 7。要是您图省事按行序把点位挨个排下去，画出来的字形就整个错位了，这样的错法，后头的实验就专门让您亲手试一回。

## U+2800 与三字节编码

Unicode 把盲文图案收在 U+2800 到 U+28FF 的区段里，咱们查[官方码表](https://www.unicode.org/charts/PDF/U2800.pdf)就知道，一页就排完了。好记的规律是这样的：每个字符就是 0x2800 加上点位掩码得来的，掩码里的哪一位是 1，对应的点就是实的。所以咱们画点的核心一行就出来了：

```cpp
unsigned u = 0x2800 + mask;
```

码点算出来了，还得变成终端能收的字节。U+0800 到 U+FFFF 的码点在 UTF-8 里占三个字节，咱们的首字节以 `1110` 开头，装的是码点最高的四位，后面的两节各以 `10` 开头，各装剩下的六位，咱们把 4、6、6 加在一起正好凑满 16 位，拼代码的时候就照这样的格式（您拿 U+2800 验一下，编出来的是 `E2 A0 80`）：

```cpp
std::string text{char(0xe0 | (u >> 12)), char(0x80 | ((u >> 6) & 63)),
                 char(0x80 | (u & 63))};
```

字型这头也交代一句：Linux 发行版常装的 DejaVu Sans 带着这一区段的字形，咱们这轮实测的终端里能正常显出点阵。但笔者没法替您保证手头每款字体都收了它，缺了字形就只见空白或方框，读屏软件会不会把图案念成有意义的语义，那也不是这一课管的事，咱们只管字节发得对不对。

## plot/dots.hpp 全文

咱们上一课已经把 `plot` 目录建好了，它就挨在 `main.cpp` 的旁边。新的头文件咱们保存成 `plot/dots.hpp`，咱们把全文放在下面。

```cpp
#pragma once
#include "../base/canvas.hpp"

namespace tui {
class Dots {
    Canvas& canvas_;
    int x_, y_, w_, h_;
    std::vector<unsigned char> masks_;

public:
    Dots(Canvas& c, int x, int y, int w, int h) : canvas_(c), x_(x), y_(y), w_(w), h_(h) {
        if (w < 1 || h < 1 || x < 0 || y < 0 || x > c.cols() - w || y > c.rows() - h)
            throw std::invalid_argument("plot area");
        masks_.resize(w * h);
    }
    int width() const { return w_ * 2; }
    int height() const { return h_ * 4; }
    void point(int x, int y) {
        if (x < 0 || y < 0 || x >= width() || y >= height()) return;
        constexpr int bits[4][2] = {{0, 3}, {1, 4}, {2, 5}, {6, 7}};
        auto& mask = masks_[(y / 4) * w_ + x / 2];
        mask |= 1U << bits[y % 4][x % 2];
        unsigned u = 0x2800 + mask;
        std::string text{char(0xe0 | (u >> 12)), char(0x80 | ((u >> 6) & 63)),
                         char(0x80 | (u & 63))};
        canvas_.put(x_ + x / 2, y_ + y / 4, text, 36);
    }
};
}  // namespace tui
```

咱们挑几处取舍讲一讲。构造函数把画图区域的位置和尺寸一次验清，宽高小于一或者区域伸出了画布就当场抛异常，这脾气其实和第 12 课（[往“时”字的右半格写一个 A](../03-canvas/12-cells.md)）的画布是一个路数，错误要留在写错的现场。`width()` 和 `height()` 报的是点数，一个字符的宽度管两个点、高度管四个点，调用方就不必自己换算了。`point` 对越界的坐标选择安静放弃，咱们这样考虑：描线的时候边界上多出一两个点是正常的，扔异常的话反而碍事。每个字符的掩码存在 `masks_` 里，新的点用 `|=` 叠上去，叠完了就立刻重算字符写进画布，所以画布上的字永远是最新的。头文件里的 `#include "../base/canvas.hpp"` 沿用的是相对路径，`plot` 和 `base` 是隔壁的目录，CMakeLists 就不用动了。

## main.cpp 全文与实测

咱们把 `main.cpp` 整个换掉，全文给您放在下面。

```cpp
#include "plot/dots.hpp"
#include <iostream>

int main() {
    tui::Canvas c(1, 1);
    tui::Dots dots(c, 0, 0, 1, 1);
    for (int y = 0; y < 4; ++y) dots.point(0, y);
    std::cout << c.plain();
    for (int y = 0; y < 4; ++y) dots.point(1, y);
    dots.point(1, 3);
    std::cout << c.plain();
    return c.plain() == "⣿\n" ? 0 : 1;
}
```

画布咱们就给一格，`Dots` 也圈在同样的格子里，正好把一个盲文字符的八个点全摆开了。第一轮咱们把左列的四个点挨个叠上，打出来咱们看一眼，第二轮再把右列的四个点也叠满了，末尾还往已经有点的位置补了一个点。`main` 拿 `plain()` 的结果当验收，要看到了 `⣿` 才返回 0。

咱们在这轮实测里用的是 WSL2 内的 Arch Linux，交互走的是 Linux 伪终端，编译用的是 GCC 16.2.1。接着咱们跑配置命令，摘录的输出如下（删节）。

```console
$ cmake -S . -B build
-- The CXX compiler identification is GNU 16.2.1
-- Check for working CXX compiler: /usr/sbin/c++ - skipped
-- Configuring done (0.2s)
```

摘录保留了识别编译器、检查编译器和配置完成这三行，探测 ABI、探测编译特性之类的输出行笔者删去了，写有笔者实测目录的那行 Build files 也删了，您那边配置完会在您自己的工程目录里得到同样的行。

咱们接着把工程编一遍，摘录的输出如下（删节）。

```console
$ cmake --build build --parallel 2
[ 16%] Building CXX object CMakeFiles/status_test.dir/status_test.cpp.o
[ 33%] Building CXX object CMakeFiles/tui.dir/main.cpp.o
[ 50%] Linking CXX executable status_test
[ 50%] Built target status_test
[ 66%] Building CXX object CMakeFiles/text_test.dir/text_test.cpp.o
[ 83%] Linking CXX executable tui
[ 83%] Built target tui
```

上面的输出是笔者删节过的。列表里的 `status_test` 和 `text_test` 是工程里早就有的测试目标，`plot/dots.hpp` 是纯的头文件，它跟着 `main.cpp` 在 `tui` 目标里一起编过了，CMake 里并不存在单独的 `plot` 编译目标，所以列表里看不见它。这个头文件库的验收，靠的就是 `main.cpp` 能把它包含进来并且用得动。

```console
$ ./build/tui
⡇
⣿
```

咱们跑的是 build 目录里 cmake 编出来的 `tui`，手工 `g++` 命令生成的旧执行文件早就不用了。输出是逐字如上的，两行没有别的字。首行画的是左列的四点，掩码是位 0、1、2、6 合起来的 71，0x2800 加上 71 得出的字符正是 `⡇`。末行把右列也填满了，最后一轮还把 `point(1, 3)` 补到了已有点上，掩码叠到了 255，八个点其实一个都没有少，位置也和手画的编号图对得上。咱们核过退出码了，程序返回的是 0，验收就这样过了。

## 两个动手实验

头一个实验看叠点用的是什么运算。咱们把 `mask |= 1U << ...` 改成 `mask ^= 1U << ...`，重新构建好了再跑一遍。按异或的脾气，同一个点要是点了第二回，就是把它抹掉的，所以末尾那次 `point(1, 3)` 就从补点变成了翻掉右下角。笔者照这个改法实测了一轮：第二行的字符变成了 `⡿`，右下角那一点正好熄了，咱们挨个数了数，别的七个点全都亮着，退出码因为末行对不上 `⣿` 而变成了 1。您跑完记得把 `^=` 改回 `|=` 再构建，输出就复原成 `⣿` 了。

您可以再试一回：把 `bits` 临时改成按行编号的表，构建好了再跑一轮。

```cpp
constexpr int bits[4][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}};
```

咱们只看末行的 `⣿` 能发现错误吗？八个点全亮时，位序的错误正好藏住了。请您对照首行只画左列的结果：错误的表会画出 `⡕`。按上文的编号改回去，再看首行是不是恢复成了 `⡇`。

想再往前走的话，课外的可选关卡 CP21 可以当补练，主线是不依赖它的，咱们跳过去也不影响下一课。下一课咱们把散点连成折线，[少了一段采样，折线该在哪里断开？](46-gaps.md)要解决的就是缺值的那段怎么断得干净。

咱们把本课的源码放在这里：<https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/45>
