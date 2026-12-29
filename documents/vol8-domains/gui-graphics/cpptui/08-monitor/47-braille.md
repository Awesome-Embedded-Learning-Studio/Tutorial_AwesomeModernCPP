---
title: "47 · 在一个盲文字符里画八个点"
chapter: 8
order: 47
description: "从一条竖线算出盲文点号、掩码和 UTF-8 字节，给字符画布加上能逐点绘制的 Dots，再用半格图案查出点位表里的错误。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["46 · 同一批采样，为什么两幅图看起来不一样？"]
related: ["48 · 少了一段采样，折线该在哪里断开？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 47 · 在一个盲文字符里画八个点

`⡇` 和 `⢸`，您把这两个字复制到终端里看看。如果字体合适，应该能看见两条小竖线，一条靠左，一条靠右。笔者想把它们画在同一个格子里，得到 `⣿`。

您要是还记得之前[往画布里写字](../03-canvas/13-cells.md)的代码，大概已经知道麻烦在哪儿了。往同一个坐标写两次，第二个字一来，头一个就给擦了。画一条折线时，这个格子的左上角和右下角可能先后都要落点，最后要把两边留下来，该让谁记住前面画过什么呢？

## 左边这一竖是怎么拼出来的

以前拿[方块字符画小柱子](46-scale.md)，一个字符只能在八种高度里选一种。这回咱们借用 Unicode 的盲文图案。您翻到 [Unicode 标准第 21 章](https://www.unicode.org/versions/Unicode17.0.0/core-spec/chapter-21/)，开头就是盲文。这里编码的是点的排列图案，至于同一组点在不同语言里怎么念，那是另外一件事。

六点盲文左右各有三个位置。八点盲文在底下多加了一排，原来的六个点还用原来的编号。所以点号从 1 数到 3 以后，得回到右上角去找 4。

```text
(1) (4)
(2) (5)
(3) (6)
(7) (8)
```

您在[官方码表](https://www.unicode.org/charts/PDF/U2800.pdf)里找一下 `⡇`，它的名字里有 `DOTS-1237`，正好是左边那一竖。要拼出这个图案，可以给八个点各留一个二进制位，最低位对应点 1，最高位对应点 8。哪一位是 1，哪个点就亮着。这个用来记录亮点的数叫作**掩码**。

现在把点 1、2、3、7 对应的数加在一起，`1 + 2 + 4 + 64 = 71`，也就是十六进制的 `0x47`。盲文图案从 U+2800 一直排到 U+28FF，给起点加上 `0x47`，得到 U+2847，再跟码表对一下，还真是 `⡇`。

## 从图里的一个点找到画布里的一个字

笔者想让画线的人只管报坐标。比如从左上角的 `(0, 0)` 开始，往右走到 `(3, 6)`，这是图里的点。它落在画布的哪个字符里？

每个字符横着能放两个点，竖着能放四个点。列号 `3 / 2` 和行号 `6 / 4` 都是 1，说明您已经走到了图里第二行第二个字。那在这个字里面呢？横着还剩 `3 % 2 = 1`，竖着还剩 `6 % 4 = 2`，也就是右列第三排，点 6。点号减一，正好是掩码的第 5 位。

把上面的点号表都减一，就得到了下面这张按行、列查位号的表。咱们把图的位置、尺寸和这些掩码放在一起，写进 `~/my-tui/plot/dots.hpp`。之前的 `base/canvas.hpp` 原样留着，用相对路径就能找到它，工程配置不用改。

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

您看，`point` 每回照样会把旧字盖掉。不过在此之前它找到了那个字自己的 `mask`，把新点用按位或 `|=` 加进去，再拿**叠好以后的整幅图案**去换旧字。画布根本不必知道这回送来的是四个点还是五个点。画线的人也不必知道右边还有四条缩略图，因为 `width()` 和 `height()` 给他的已经是这块绘图区能用的点数了。

这里有两种越界，笔者特意让它们有不同的结果。要是给 `Dots` 划的矩形连画布都装不下，那要回去找排版的人，构造时就报 `plot area`。已经分好了地方，画线时有个点跑到矩形外面，`point` 把它略过，旁边的字照常保留。这是最简单的逐点裁剪。

## 终端收到的是哪三个字节

`0x2800 + mask` 算出的是 Unicode 码点。把它转成 UTF-8，您可以对照 [RFC 3629 的第三节](https://www.rfc-editor.org/rfc/rfc3629.html#section-3)。盲文这个范围用的是三字节那一行，形状是 `1110xxxx 10xxxxxx 10xxxxxx`。因此代码从右向左每次取六位，拿 `63` 也就是二进制的 `111111` 把其余位去掉，最左边还剩四位。

拿刚才的 U+2847 来算，三组数分别是 `0x2`、`0x21`、`0x07`。加上各字节的前缀，发出去的就是 `E2 A1 87`。咱们只写了编码盲文图案所需的这一种形式。您可别拿这三行去替换通用的 UTF-8 编码器。

## 八个点全亮了，测试却还差一点

把 `main.cpp` 换成下面的程序。画布只有一个字符那么大，头一遍只画左边，接着把右边也画满。您留意一下，笔者还特意把右下角画了第二遍。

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

在 `~/my-tui` 里重新构建：

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui
```

![命令下方第一个字符只点亮左边四个点，第二个字符的八个点都亮了](../images/terminal/braille.png)

别把两行连起来数了。第一行只有左边四个点，是 `⡇`。再往下才是八个点都亮了的 `⣿`。

::: warning 字体画不出来，先查哪儿？
如果出现方框，您可以运行 `./build/tui | od -An -tx1`，看看第一行的字节是不是上面算出的 `e2 a1 87`，后面再跟一个换行 `0a`。字节对得上，再检查终端所用的字体有没有这些字形，显示时是不是占一列。这里的八个点是字形的一部分，笔者没法要求每种字体都把它们排得一样密。
:::

把 `mask |=` 临时改成 `mask ^=`，重新构建运行，第二行就会变成 `⡿`，紧接着敲 `echo $?` 得到 1。您对照 C++23 的[按位逻辑运算](https://en.cppreference.com/w/cpp/language/operator_arithmetic.html)，对同一位做两次异或，第二次把头一次点亮的右下角又关上了。两段线有个公共端点再正常不过了，总不能让它们一相接就缺一个点吧？把它改回 `|=`。

现在咱们故意犯一个更好玩的错误。您把 `bits` 改成从左往右逐行编号，再构建运行：

```cpp
constexpr int bits[4][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}};
```

退出码居然还能是 0。末尾八个位都置上了，您按什么顺序置的，光看 `⣿` 哪里看得出来！倒是第一行，左列四个点用到的位号变成了 0、2、4、6，合起来是 `0x55`，画出来的是 `⡕`。要把这个错误也查出来，您可以在第一处输出后加一句 `if (c.plain() != "⡇\n") return 2;`，然后再把位号表恢复成原样，重新构建。

有了 `Dots`，下一回咱们就用一张 17 列、4 行的画布来画一段电流曲线。中间故意漏掉一个读数，看看[相邻两段线会不会擅自连起来](48-gaps.md)。

对照源码：[`examples/lesson45.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/examples/lesson45.cpp)、[`plot/dots.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/plot/dots.hpp)。
