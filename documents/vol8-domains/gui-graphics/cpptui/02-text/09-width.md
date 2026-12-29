---
title: "09 · 为什么 A中B 有五个字节却只占四列？"
chapter: 2
order: 9
description: "在中英文标签右边画一根竖线，试试按字节、码点和终端列宽补空格，再看看组合重音为什么会让竖线偏一格。"
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["08 · 把一个“雪”字读成一个码点"]
related: ["10 · 给字母加上重音，光标要多走一格吗？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 09 · 为什么 A中B 有五个字节却只占四列？

咱们有了[把“雪”读成一个码点的函数](./08-utf8.md)，现在再来给 `SCK` 和 `时钟` 后面的勾选框排个版。这回不数字节了，改成每读到一个码点，就在方格纸上划掉一格。八格的地方用掉了几格，剩下的全填上空格。

`SCK` 有三个码点，补五个空格。`时钟` 有两个码点，那就补六个。您在终端里试一下，笔者把勾选框换成一根竖线，方便您上下比：

```bash
printf '12345678|\nSCK     |\n时钟      |\n'
```

要是您的终端把汉字画成两格宽，第三行的竖线会跑到标尺右边去。[上回按字节补空格](../01-terminal/07-test-status.md)，明明是往左偏了两格。费了半天劲写了个解码器，现在倒好，换个方向又偏了两格。

## 到底拿什么量文字

请把 `A中B` 放到标尺底下看一看：

```bash
printf '12345678|\nA中B    |\n'
printf 'A中B' | od -An -tx1
```

您要从字符串里找 `B`，就得越过 `A` 的一个字节和“中”的三个字节。要问 `B` 是第几个码点呢？前面只有两个。可落到终端上，从第一列开始，`A` 占了第一列，“中”横跨第二、三列，`B` 就写在第四列。要让竖线落到第九列，`B` 后面还要留四个空格。

写 GUI 的朋友大概也见过这类问题。比如在 Qt 里，您画完一段字，想紧跟着再画一段，能拿前一段字符串的长度去加横坐标吗？[Qt 6 的 QFontMetrics](https://doc.qt.io/qt-6.8/qfontmetrics.html) 专门给了一个 `horizontalAdvance`，问的是画完这段字，下一个绘制位置往右走多远。它还提供 `boundingRect`，量的是能把画出来的字包进去的矩形。您拿一个空格想想，明明没涂上什么，后面的字照样得往右挪，这两个问题就很容易分清了。

咱们要的也正是下一个字该写在哪儿，只不过这里用终端的列当单位，`A中B` 用了四列。接下来就剩一个麻烦，程序怎么知道“中”该占两列？

## 从一张很小的表开始

Unicode 有一项叫 East Asian Width 的属性，您可以在[东亚宽度附录 UAX #11](https://www.unicode.org/reports/tr11/) 里看到它的来历。处理东亚文字时，常会碰上全角、半角的区别。您把 `A` 和 `Ａ` 放到一起看，字母读起来一样，后一个却是另一个码点 U+FF21，排版时也常常给它留两格。

您要是打算照着附录把所有终端的列宽都写出来，先看看它对现代终端模拟器的那段提醒。这份属性不能直接拿来当所有终端的排版规则。有些字符的宽度要看使用环境，还有些字符要看它和谁挨在一块儿。

笔者决定把眼前这张表缩到自己能一眼看完的程度。通道名里的常用汉字落在 U+4E00 到 U+9FFF 之间，全角字母、数字和一批标点落在 U+FF01 到 U+FF60 之间。这两段都给两列。再给 U+1F300 到 U+1FAFF 这一大片符号也暂且留两列，稍后用其中一个笑脸来试。其余的一律先记一列。

请在 `~/my-tui` 里新建 `base/width.hpp`，让它和 `utf8.hpp` 放在一起：

```cpp
#pragma once
#include "utf8.hpp"

namespace tui {
inline int columns(char32_t c) {
    if (c >= 0x4e00 && c <= 0x9fff) return 2;
    if (c >= 0xff01 && c <= 0xff60) return 2;
    if (c >= 0x1f300 && c <= 0x1faff) return 2;
    return 1;
}

inline std::size_t simple_width(std::string_view s) {
    std::size_t width = 0;
    while (!s.empty()) {
        auto [value, bytes] = decode(s);
        width += columns(value);
        s.remove_prefix(bytes);
    }
    return width;
}
}  // namespace tui
```

您看循环里的 `width` 和 `bytes`，读到“中”的那一轮，`width` 加了 2，`s` 的起点却要往前挪 3 个字节。要是给 `remove_prefix` 传了 2，下一回读到的可就是“中”字最后一个续字节了。

::: warning 这张表故意留了不少空白
上面三段是这个小程序对宽度的估计，连常见的日文假名都没收进去。第三段也没有逐个判定一个符号是否该按表情来显示。您可以拿自己的名字来试，但别拿计算结果去断定终端画错了。
:::

## 给勾选框留的地方终于一样宽了？

把 `main.cpp` 换成下面这版，原来的工程配置和单独检查状态行的 `status_test.cpp` 都不用动。

```cpp
#include <iostream>
#include <string>

#include "base/width.hpp"

int main() {
    for (std::string_view s : {"A中B", "SCK", "时钟", "e\u0301"}) {
        auto w = tui::simple_width(s);
        std::cout << s << std::string(w < 8 ? 8 - w : 0, ' ') << "| bytes=" << s.size()
                  << " columns=" << w << '\n';
    }
}
```

`w` 要是不到八列，就拿空格补足差额。已经占满了八列，甚至超出了，先不补空格，文字照常输出。这样就能同时看见程序算出的宽度，以及这个数拿去排版以后竖线落到哪儿。回到工程根目录运行：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

![A中B、SCK 和时钟后面的竖线已经对齐，组合重音那行却提前了一格，程序算出的列宽仍是 2](../images/terminal/column-width.png)

请在您自己的终端里比较竖线的位置。`时钟` 和 `A中B` 的字节数差了一个，补的空格却一样多。`SCK` 比它们少占一列，程序就多补了一个空格。这回 `时钟` 和 `SCK` 终于有机会排齐了。

您也可以往字符串列表里加个 `"ＡＢ"`，留意这两个是全角字母。按现在的表，您会得到四列。把 `columns` 中判断全角区间的那一行注释掉，再构建一次，程序就只算出两列了。终端可不知道您改了头文件，要是它还给这两个字母各留两列，多补的两个空格就会把竖线挤到右边去。看完请恢复那行判断。

至于 CTest 报的 `100% tests passed out of 1`，您还记得它检查了什么吗？它连这个循环都没跑过。证据就在最后一行，`e\u0301` 报出来占两列，可在把重音画到 `e` 上方的终端里，那根竖线会比前三行早到一格。

笔者给这个函数取名 `simple_width` 就是为此。您愿意的话可以再给 `columns` 加个条件，让重音总占零列。可要是把它放到整段文字的最前面，连个 `e` 都没有，打算把它画到谁的头上呢？咱们[给字母加上重音](./10-clusters.md)再试。

仓库里留着[这张列宽表](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/base/width.hpp)和[画竖线的程序](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/examples/lesson08.cpp)。
