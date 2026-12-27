---
title: "给字母加上重音，光标要多走一格吗？"
chapter: 2
order: 9
description: "把组合重音贴回前面的字素，é 与 🙂 的格子数一次算清，孤立重音和控制字符换成替换符，分组规则补全到字素级。"
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["为什么 A中B 有五个字节却只占四列？"]
related: ["拿自己的终端核对列宽"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 给字母加上重音，光标要多走一格吗？

上一课咱们在 [为什么 A中B 有五个字节却只占四列？](08-width.md) 里按码点把列宽算对了，可 `e\u0301` 那一行留了个尾巴：程序报出来的却是两格，终端画出来的只有一格。毛病出在咱们的分组上。`U+0301` 其实是组合重音，它本身是不占地方的，贴在前面的 `e` 上合成一个带声调的字母，终端画的却是一个字素。这一课咱们把这两类字符补进分组函数，再顺手量一量表情的格子，光标该走几格就有准数了。

## 两类字符，两种算法

咱们要管的是字素集群，就是屏幕上看着是一个、实际由几个码点拼成的单位。Unicode 在 [Unicode 文本分段建议（UAX #29）](https://www.unicode.org/reports/tr29/) 里给了完整的分组规则，整套规则咱们要查一堆表才能实现，所以取其中最常见的两条，把咱们的支持范围明着写出来：

- 组合重音：`U+0300` 到 `U+036F` 这一段的符号自己不计格子，贴回前面那个码点，宽度跟着前面的算。`e\u0301` 就是一个字素、一格。
- 表情：`🙂` 这类字符在上一课的表里已经是两格，一个码点就是一个字素，列宽函数已经能算对，这一课只是拿它当验收样例。

范围外的咱们不管：零宽连接符（ZWJ）拼出来的家族表情、国旗这一类成对的区域指示符，这些集群咱们不合并，有几个码点咱们就照几个字素算。孤立出现的重音符号、控制字符也不给格子放行，咱们把它们换成替换符 `U+FFFD`，给它计一格的宽度，替换出来的符号屏幕上看得见，宽度也跟着对上了。

## 新建 base/text.hpp

咱们接着 `~/my-tui` 工程做。上一课的 `columns` 和 `simple_width` 原样保留，它们管的还是码点这一层。这一课咱们在 `base` 目录里新增一个 `text.hpp`，把缺的分组补上：

```cpp
#pragma once
#include "width.hpp"
#include <string>

namespace tui {
struct Glyph {
    std::string text;
    int width;
};

inline bool accent(char32_t c) {
    return c >= 0x0300 && c <= 0x036f;
}

inline Glyph next_glyph(std::string_view& s) {
    if (s.empty()) return {"", 0};
    auto [c, n] = decode(s);
    auto part = s.substr(0, n);
    s.remove_prefix(n);
    if (c < 32 || (c >= 0x7f && c <= 0x9f) || c == 0xfffd || accent(c)) {
        return {"\ufffd", 1};
    }
    Glyph g{std::string(part), columns(c)};
    while (!s.empty()) {
        auto mark = decode(s);
        if (!accent(mark.value)) break;
        g.text.append(s.substr(0, mark.bytes));
        s.remove_prefix(mark.bytes);
    }
    return g;
}

inline std::size_t width(std::string_view s) {
    std::size_t sum = 0;
    while (!s.empty()) sum += next_glyph(s).width;
    return sum;
}
}  // namespace tui
```

咱们带着您走一遍 `next_glyph`。开头的一行判空，空字符串返回空的字素。接着 `decode` 从第 7 课写好的 `utf8.hpp` 来，解出一个码点加它的字节数。落地的那串判断是咱们的替换规则：码点小于 32 的算控制字符，`0x7F` 到 `0x9F` 的也拦下来，轮到 `U+FFFD` 本身咱们也照替换符算，孤立的组合重音更得拦，这几类咱们统统换成 `U+FFFD` 占一格。正常码点就交给上一课的 `columns` 查宽度，然后是咱们的贴回循环：只要下一个码点还是 `U+0300` 到 `0x036F` 里的重音，就把它的字节接在当前字素后面，接着往里吞就是了。等循环停下来了，字素就算分完了。`width` 把每个字素的宽度加起来，咱们对外只报一个总数。

## 跑起来对一对

`main.cpp` 咱们换成这一版：

```cpp
#include "base/status.hpp"
#include "base/text.hpp"
#include <iostream>

int main() {
    std::cout << status(3, 4) << '\n';
    for (std::string_view s : {"e\u0301", "\u00e9", "\U0001f642", "A中B"}) {
        std::cout << s << " bytes=" << s.size() << " columns=" << tui::width(s) << '\n';
    }
}
```

`status` 状态栏还是咱们之前写好的样子，状态行函数是第 6 课咱们在 `main.cpp` 里写出来的，第 7 课咱们才把它搬进 `status.hpp`，`status.line` 测试也是咱们第 7 课登记的，`ctest` 跑起来的时候您就能看到它跟着一起过。咱们四个样例各有各的用处：`e\u0301` 是字母加组合重音的样例，`\u00e9` 走的是预组字符，就是 Unicode 里直接给好的一个带声调字母，它一个码点就完事了，咱们把两个放在一起正好并排比。`🙂` 量的是表情的宽度。`A中B` 是上一课的老朋友，咱们看看它还稳不稳。咱们在 `~/my-tui` 里依次执行下面四条构建和运行命令，命令和输出分开贴给您：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

```text
通道  3/4
é bytes=3 columns=1
é bytes=2 columns=1
🙂 bytes=4 columns=2
A中B bytes=5 columns=4
```

验收就看咱们贴的这批输出。两行 `é` 的字节数差一个，格子数倒是一致的：组合重音的版本是三个字节，重音贴回了 `e`，只算出了一格，上一课多出来的空格收回来了。预组的版本两个字节一个码点，所以本来就是一格。`🙂` 占的是四个字节两格，跟终端画的一致，表情按自己的宽度算，这样就对上了。`A中B` 的五字节四格没变，说明旧的分组没被咱们改坏。咱们再看 `ctest`，报出来的是 `100% tests passed out of 1`。`status.line` 查的只是状态栏内容的顺序，列宽的检查咱们没往里放，所以格子数还是得您自己数一遍才算数。

笔者这次实测是在 WSL2 的 Arch Linux 上做的，GCC 的版本是 16.2.1，上面的输出就是笔者机器上跑出来的。不同终端的字体和实现仍可能有出入，请您照步骤跑一遍，以您机器上的结果为准。

## 试坏再改回

咱们留一个能亲手弄坏再修好的实验：把 `text.hpp` 里 `accent` 的函数体改成 `return false;`，重新编译了再跑 `./build/tui`。贴回的循环从此一步都不走了，`e\u0301` 就变成了一个 `e` 加一个孤立重音，输出里的 `columns=1` 应该会变成 `columns=2`，跟终端画的一格对不上，分组被弄坏的样子就是这样。您跑完把数字对一遍，报出来的格子数跟这里说的不一样，就说明您的 `columns` 表对重音符号另有安排，顺手把它的归类记下来。您看完效果，把函数体改回原来的 `return c >= 0x0300 && c <= 0x036f;`，散开的那片格子又并回来了。这一来一回您就亲手试出了贴回规则管到哪：咱们把它改坏，您会看到组合重音被多计了一列，咱们再改回来，您数的格子又能对上。您也顺带看到了，咱们这版并非对所有序列都通用，范围外的那些集群咱们本来就没打算合并。

下一课咱们把终端字体和显示差异记成一张观察表，分清楚哪些不一致其实出在咱们的分组上，哪些只是您自己终端的画法不同。

## 参考源码

本课的增量源码笔者放在这里：[第 9 课的源码目录（course/09）](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/09)。您进目录一看，新增的其实只有 `main.cpp` 和 `base/text.hpp`，其余都要沿用您 `~/my-tui` 工程里前面课程的版本：`utf8.hpp`、`status.hpp` 和 `status_test.cpp` 是第 7 课咱们写的，`width.hpp` 是第 8 课咱们写的，`CMakeLists.txt` 咱们建议您拿第 8 课的。您构建对不上的时候，就回工程里把您缺的文件补齐，再拿笔者放在源码目录里的增量对照一遍。
