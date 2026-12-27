---
title: "为什么 A中B 有五个字节却只占四列？"
chapter: 2
order: 8
description: "用 A中B 的五字节四列讲清终端列宽：东亚宽度表只当参考，列宽函数从零写，课堂版按码点累加，关卡改按字素。"
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["把一个“雪”字读成一个码点"]
related: ["给字母加上重音，光标要多走一格吗？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 为什么 A中B 有五个字节却只占四列？

上一课咱们在 [把一个“雪”字读成一个码点](07-utf8.md) 里数清了字节和码点是两件事，这一课轮到的第三件事是格子。笔者在终端里敲了 `A中B`，`xxd` 读出来的字节是五，屏幕上画的格子却只有四。咱们一格一格数过去就知道 A 占一格、中占两格、B 再占一格，加起来就是四格了。字节是文件里的存储量，格子是终端画出来的宽度，两把尺子量出来的结果对不上，所以做状态栏对齐的时候，咱们非得换成格子这把尺子不可。

## 终端列宽看什么

一个字符到底占几格？终端画多宽，参照的就是 Unicode 官方的 [东亚宽度建议（UAX #11）](https://www.unicode.org/reports/tr11/)，它把字符分成了窄、宽、模糊等几类。您常见的汉字确实标成宽，咱们碰到的多数终端也跟着画两格，可是表里标宽的字符，您的终端未必画两格，尤其配上不同字体和不同终端模拟器的时候。所以本课程只做有限的支持，咱们自己定一张小得能讲清楚的表，范围定成下面的三段：

- 基本区的汉字 `U+4E00` 到 `U+9FFF`，常用的“中”“时”“钟”都在这里了。
- 全角标点、全角数字和全角字母在 `U+FF01` 到 `U+FF60` 的范围里。
- 常见表情放在 `U+1F300` 到 `U+1FAFF` 的区间里。

表外的字符一律按一格算。这个取舍是明着告诉您的：范围外的字符可能估错，咱们把规则写在代码里，错了也知道错在哪一段。

## 从零写列宽函数

接着上一课的 `~/my-tui` 工程做，`base/utf8.hpp` 里的 `decode` 咱们接着用。这一课咱们在 `base` 目录里新增一个 `width.hpp`：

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

`columns` 就是咱们前面定的小表，它管的就是一个码点该占几格。`simple_width` 是咱们课堂的完整版，关卡的落点下面单独说。

## 关卡 CP02：把按字节累加改成按字素

关卡 CP02 是[实验工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/README.md)里 24 关的选做一关，咱们不假设您在第 1 课导出过它。您把实验工程取到本地，在它的根目录用现成的导出命令 `cmake -DSTEP=02 -DOUT="$HOME/cpptui-cp02" -P checkpoints/export.cmake`，就能把 `cp02-width` 一关的练习版和参考答案单独导出来，练习入口是导出目录里的 `cp02-width/practice/base/src/text.cpp`，练的就是其中的 `TextWidth`，它不在您自己的 `~/my-tui` 里。不导出的话，实验工程的根目录下并没有 practice 这样的目录，也就没有可练的文件。那边的起点版本拿 `size()` 数字节，把整个字符串的字节数当成列宽，`A中B` 就被它数成了五列，而终端画的其实是四列。请您动手改它：循环调用练习版给定的 `NextGlyph`，让它推进剩余的文本，每回累加一个字素的列宽，累加前还要检查 `int` 的上限，超了就封顶。改完跑测试的时候，`A中B` 就该报四列了，`e` 加组合重音占三字节而只有一列的情形也一并对上。

课堂里咱们在 `~/my-tui` 写的 `simple_width` 是按码点的过渡版，一个字素含两个码点的时候它还拆着算，关卡用的 `NextGlyph` 才把字素归成一组，两者您别混。

练习还留了一问给您：把组合重音挪到整段文字的开头，文字测试为什么会期望一个替换字符？咱们下一课把组合符号贴回前面的字素，答案到下一课就清楚了。

## 跑起来对一对

`main.cpp` 咱们换成这一版：

```cpp
#include "base/width.hpp"
#include <iostream>
#include <string>

int main() {
    for (std::string_view s : {"A中B", "SCK", "时钟", "e\u0301"}) {
        auto w = tui::simple_width(s);
        std::cout << s << std::string(w < 8 ? 8 - w : 0, ' ') << "| bytes=" << s.size()
                  << " columns=" << w << '\n';
    }
}
```

四个样例各有各的用处：`A中B` 管中英混排的测量，`SCK` 是纯 ASCII 的对照，`时钟` 量的是连续宽字符，最后一个样例写的是字母 `e` 加上组合重音 `U+0301`。构建还是在 `~/my-tui` 里做的，命令和输出分开给您：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

```text
A中B    | bytes=5 columns=4
SCK     | bytes=3 columns=3
时钟    | bytes=6 columns=4
é      | bytes=3 columns=2
```

`A中B` 的五个字节换来四格，`时钟` 的六个字节也换来四格，字节和格子的换算就在咱们的输出里对上了。`e` 加组合重音的那一行要单独说说，程序按码点给它算出了两格，但是多数终端只画一格。`U+0301` 这个组合重音在咱们的表里落到默认的一格，前面的 `e` 又占一格，于是多算了一格。多算的偏差来自课堂版按码点累加的做法，您屏幕上的终端其实没有画错，咱们下一课把组合符号贴回前面的字素，多算的格数就收回来了。

工程里的状态栏测试照旧在跑，上一课的 `status_test.cpp` 和 `CMakeLists.txt` 原样沿用，咱们没改它们，`ctest` 报出的 `100% tests passed out of 1` 就说明没弄坏旧东西。笔者这次实测是在 WSL2 的 Arch Linux 上做的，编译器是 GCC 16.2.1 的版本，图形终端的字体效果与原生 Windows 那边没验证过，请您在自己机器上照步骤跑一遍，以您屏幕上的输出为准。

## 试坏再改回

咱们留一个能亲手弄坏再修好的实验。往 `main.cpp` 的字符串列表里添一个 `"ＡＢ"`（它们是 `U+FF21` 起步的全角字母），编译了跑 `./build/tui`，判断还在的时候，您就能看到程序给 `ＡＢ` 算出四格，咱们看到的终端画出来的也是四格宽，对齐是齐的。接着咱们把 `width.hpp` 里全角区间的判断整行删掉，等您重新编译再跑一遍，程序嘴里的 `ＡＢ` 就掉回两格了，而终端还是按每字两格把它们画满四格，对齐立刻就歪了。看完效果您把判断放回去，四格也就回来了。您删一段就错一段，咱们多添一段就多管一段，想支持更多的字符，咱们照这样的路子添区间就行。

下一课咱们要解决的就是 `e` 加组合重音的问题，咱们把组合符号和表情补进分组规则，状态栏接着用上一课的 `status`，咱们不用重写它。

## 参考源码

咱们这一课的增量文件放在仓库的 [course/08 目录](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/08)，里面放的只有 `base/width.hpp` 和 `main.cpp` 两份，其余文件咱们沿用您上一课的工程。
