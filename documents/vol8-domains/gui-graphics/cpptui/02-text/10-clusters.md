---
title: "10 · 给字母加上重音，光标要多走一格吗？"
chapter: 2
order: 10
description: "两个看起来一样的 é，在 UTF-8 里却差一个字节。试着让编辑器把字母和重音一起读走，再看看孤立的重音往哪儿放。"
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["09 · 为什么 A中B 有五个字节却只占四列？"]
related: ["11 · 拿自己的终端核对列宽"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 10 · 给字母加上重音，光标要多走一格吗？

请您看看下面这两个字母，笔者给它们中间留了点距离。

```text
é    é
```

要是您觉得笔者把同一个字母复制了两遍，倒也不奇怪。右边那个在 Unicode 里有个现成的编号 U+00E9，左边那个却是先写普通的 `e`，再跟一个 U+0301，也就是组合用的尖音符。咱们[刚才画竖线](./09-width.md)时，偏偏挑了左边这个，结果程序算出来它要占两格。

要是只为排齐那根竖线，碰上 U+0301 少算一格似乎就行了。可笔者还有个要求，您往后写编辑器的时候，能不能让光标从字母左边一次就走到整个带重音的字母右边，别停在字母和重音之间？

## 让 `e` 和重音一起走

您可以把上面的两个字母分别复制到这里试试。再给左边那个添一个 `A`，看 `A` 是从第几个字节、哪一个显示格开始的。也可以试着只留下 `e` 后面的重音符号。

<CppTuiText />

这个小组件按咱们接下来要写的规则分组、计数。它模拟的是程序怎样分配格子，没有去量您电脑上的字体。输入法有时还会替您选好其中一种写法，所以请认准显示的 UTF-8 字节。`65 cc 81` 是分着写的，`c3 a9` 是现成的那个。

把哪些码点合在一块儿当作一个字来处理，Unicode 有一份专门讲这件事的[文本分段附录 UAX #29](https://www.unicode.org/reports/tr29/)。您可以在里面找到扩展字素簇（extended grapheme cluster）这个名字。它给编辑器提供了划分用户眼里“一个字”的默认办法。至于这一组占几个格子，您得另外去量。比如 `e` 加重音是一组，汉字“中”也可以单独成一组，咱们却想给它们留不同的宽度。

笔者打算从一个很小的需求开始做。每次从一段文字的开头取出一个普通码点，先别交给调用者，看看它后面还跟着几个 U+0300 到 U+036F 之间的组合符号。要是有，把它们的字节一起带走。这样既能原样画出带重音的 `e`，又能让接下来要画的 `A` 跟在它后面。

## 程序已经看见 `A` 了，要不要读走它？

请在 `~/my-tui/base` 里新建 `text.hpp`，前面写的 `utf8.hpp` 和 `width.hpp` 都留着。`Glyph` 是咱们给这小组文字起的名字，里面存一份要画的文本和它占的列数。这里没做字体排印里从文本到字形的转换，日后看到字体库也用 glyph 这个词，别以为两边的对象可以互换。

```cpp
#pragma once
#include <string>

#include "width.hpp"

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

拿刚才的 `éA` 走一遍，输入是 `65 cc 81 41`。第一回 `decode` 认出了 `65`，也就是 `e`。`part` 里留下它，`s` 往前走一步，还剩 `cc 81 41`。于是拿去建 `Glyph` 的是一个 `e`，它的宽度是 1。

进到循环里，`decode` 看见 `cc 81`，认出 U+0301。`accent` 点了头，这两个字节才会接到 `g.text` 后面，`s` 也跟着往前挪两个字节。您留意一下，循环里没有哪一行给 `g.width` 做加法。

有意思的是下一轮。明明 `decode` 已经读到了 `41`，函数交回去的时候，`s` 里却还剩着 `41`。因为 `decode` 拿的是 [`string_view`](https://en.cppreference.com/w/cpp/string/basic_string_view.html) 的一份副本，看看开头是什么，并不会让调用者的视图往前走。发现 `A` 跟重音没关系，`break` 就赶在 `remove_prefix` 之前退出了。下次调用 `next_glyph`，正好从 `A` 开始。

反过来，`next_glyph` 的参数上却多了个 `&`，它挪动的是调用方的视图。所以您读 `width` 的循环，明明没见它自己挪过一次起点，字符串照样会读完。

## 单独给您一个重音怎么办

笔者不想让一个标签开头的重音，跑去和左边那个按钮的最后一个字合到一起。要是一个组合符号在 `next_glyph` 一开始就出现，说明这一次没有可以供它附着的前一个字。咱们干脆画一个替换字符 U+FFFD，占一格，提醒写界面的人这里有个没处理好的符号。

再回头看开头那串判断。除了这样的重音，`U+0000` 到 `U+001F`、`U+007F` 到 `U+009F` 的控制字符和 U+FFFD 本身也走这里。您还记得把光标挪到第三行的那个 ESC 吗？要是它出现在用户取的通道名里，笔者希望它老老实实占一个位置，别让通道名指挥光标到别的地方去。

::: warning 算过宽度，原字符串并不会跟着改掉
`width` 只交回一个数。要显示替换后的文本，您得用 `next_glyph` 返回的 `text`。下面的小程序为了对比原始字节，打印的仍是原串，输入都是写在程序里的样例。以后接收外面的文字时不要把它原样发给终端。
:::

## 两个字母现在各走几格

把工程根目录的 `main.cpp` 换成这一版。笔者特意用 `\u` 把开头两个字母的写法标出来，省得您往编辑器里复制时弄混了。

```cpp
#include <iostream>

#include "base/status.hpp"
#include "base/text.hpp"

int main() {
    std::cout << status(3, 4) << '\n';
    for (std::string_view s : {"e\u0301", "\u00e9", "\U0001f642", "A中B"}) {
        std::cout << s << " bytes=" << s.size() << " columns=" << tui::width(s) << '\n';
    }
}
```

仍在 `~/my-tui` 里编译运行，C++23 的设置沿用原先的工程配置：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

![终端里两种 é 看起来相同，分别占 3 字节和 2 字节，程序都算作一列。笑脸算两列，A中B 算四列](../images/terminal/clusters.png)

前两行字母的编码仍然差一个字节。咱们没有把其中一种改写成另一种，只是让它们都占了一格。您要是怀疑是程序恰好算对了，把 `accent` 的函数体临时换成 `return false;`，重新构建运行，看看这两行里的哪一个 `columns` 会变成 2。可别指望 CTest 会告诉您，眼下它通过的那一项 `status.line` 还只认识“通道”。试完请把 `accent` 恢复原样。

至于那个笑脸 U+1F642，它只有一个码点，宽度 2 是前面那张小表给的。拿两个区域指示符拼成的旗帜来试，或者拿零宽连接符连起的多人表情来试，咱们这个小函数就不会按完整的字素簇分组了。哪怕总宽恰好对了，按一下方向键该走到哪儿仍然可能算错。

上面输出里的 `columns` 全是程序自己算出来的。想知道您正在用的终端同不同意，还得[把那根竖线请回来](./11-width-probe.md)。

您可以在仓库里核对[分组和测量的实现](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/base/text.hpp)和[两种写法的对照程序](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/examples/lesson09.cpp)。
