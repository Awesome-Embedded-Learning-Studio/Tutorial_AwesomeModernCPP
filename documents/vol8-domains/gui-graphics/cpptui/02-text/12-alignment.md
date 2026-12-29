---
title: "12 · 数字变长了，怎么让单位留在原位？"
chapter: 2
order: 12
description: "给不断变化的频率读数留一列，比较右对齐和小数点对齐的区别，再试试文字比预留位置更宽时怎么办。"
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["11 · 拿自己的终端核对列宽"]
related: ["13 · 往“时”字的右半格写一个 A"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 12 · 数字变长了，怎么让单位留在原位？

```text
SCK 9.5 Hz
时钟 19.5 Hz
备用 100.0 Hz
```

笔者想请您帮忙看一下第二行的频率是多少。就这么点字，估计您扫一眼就找着了。可要是同一行的读数在 `9.5` 和 `100.0` 之间来回跳呢？您想看的是频率的变化，旁边那个从来没改过的 `Hz` 也跟着左右挪，多少有点碍眼。

上回咱们[拿竖线核对列宽](./11-width-probe.md)，竖线的位置是定好的。那干脆先定下 `Hz` 从哪一列开始，再倒回去看，前面的数字能往哪儿写。

## 从 `H` 往左数

您在纸上从 1 开始标一下列号。笔者把 `H` 放在第 16 列，第 15 列留个空格，免得数字和单位连在一块儿。再往左的第 14 列，正好放最后一位小数。这样 `9.5` 里的 `5` 和 `100.0` 里的最后一个 `0` 就在同一列了。

从第 9 列到第 14 列一共六格，短的 `9.5` 只占三格，左边补三个空格。长的 `100.0` 占五格，就只在左边补一个。至于开头那八格，留给通道名，从左往右写。您把名字改成长一点的中文，下边几个通道名的开头仍旧能对齐。

等一下，这两段代码需要各写一遍吗？不管是通道名还是读数，都得问同一个问题：分给它的地方去掉文字占的宽度，还多出几格？知道这个数，剩下的区别就只有空格放哪边了。

## 给一段文字分几格

在 `~/my-tui` 里新建 `base/align.hpp`，跟 `text.hpp` 放在一起。上回写的 `width` 正好给咱们量一段文字占几列。

```cpp
#pragma once
#include "text.hpp"

namespace tui {
inline std::string field(std::string_view text, std::size_t space, bool right) {
    auto used = width(text);
    std::string pad(space > used ? space - used : 0, ' ');
    return right ? pad + std::string(text) : std::string(text) + pad;
}
}  // namespace tui
```

`field` 里的 `space` 是留出来的列数，`right` 为真，就把空格放在文字前面。请您拿“时钟”代进去算一算，两个汉字用了四格，八格里还剩四格。要是换成 `text.size()`，您就会回到[那两个没对齐的勾选框](../01-terminal/07-test-status.md)了。

那行 `space > used` 值得多看一眼。假如只给“时钟”分了三格，数学上 `3 - 4` 是负一。这里两个变量都是 `std::size_t`，在咱们用的 Linux C++23 环境里直接相减会按[无符号整数运算的规则](https://en.cppreference.com/w/cpp/language/operator_arithmetic.html#Overflows)得到一个非常大的数。再把它交给[字符串构造函数](https://en.cppreference.com/w/cpp/string/basic_string/basic_string.html)当成空格个数，程序可就有意见了。既然本来就没地方添空格，咱们只在有余量的时候才做这个减法。

请把根目录的 `main.cpp` 换成这份程序。同一批数据打两遍，前半段就是开头那三行，后半段让 `field` 来排。笔者特地把数值写成了字符串，先把“一位小数”这件事定下来，稍后再单独动它。

```cpp
#include <iostream>

#include "base/align.hpp"

int main() {
    struct Reading {
        const char* label;
        const char* value;
    };
    Reading rows[] = {{"SCK", "9.5"}, {"时钟", "19.5"}, {"备用", "100.0"}};
    for (const auto& row : rows) {
        std::cout << row.label << ' ' << row.value << " Hz\n";
    }
    std::cout << '\n';
    for (const auto& row : rows) {
        std::cout << tui::field(row.label, 8, false) << tui::field(row.value, 6, true) << " Hz\n";
    }
}
```

`base` 已经把头文件的查找路径传给 `tui` 了，这回 `CMakeLists.txt` 不用改。请在 `~/my-tui` 里执行：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

跟着写的工程里，CTest 的报告摘出来是这一行：

```text
100% tests passed out of 2
```

`status.line` 和 `text.width` 还在检查原来的状态行和文字测量，今天新写的 `field` 要看最后一条命令的输出：

![同一窗口里打印两遍 9.5、19.5 和 100.0 Hz。上半段单位跟着数字跑，下半段三个小数点和三个 Hz 分别对齐](../images/terminal/alignment.png)

请从第二段任意一个 `H` 往上或往下看，再沿着小数点看一遍。按汉字占两格、数字和标点各占一格来排，`H` 在第 16 列，小数点正好在第 13 列。

::: details 要是数到一半串了行，看看这张示意图
![同一批读数直接拼接和分栏排版的对照，右边标出了三个小数点的位置](../images/lesson11-alignment.png)
:::

## 咱们写过对齐小数点的代码吗

笔者把 `field` 翻来覆去读了一遍，连 `'.'` 这个字符都没找着。您试试把第一行读数从 `"9.5"` 改成 `"9.50"`，重新构建并运行：

```bash
cmake --build build --parallel 2
./build/tui
```

这次 `Hz` 仍在原处，`9.50` 的小数点却往左挪了一格。因为 `field` 只答应把最右边的字符排齐。刚才每一行都恰好留了一位小数，小数点才跟着排齐了。

这也是笔者愿意让 `field` 接受字符串的理由。要是仪器规定频率只报到十分之一赫兹，就让负责把数字变成文字的代码统一保留一位小数。如果精度不一，末尾那个零还不能随便丢呢？可以把小数点左右的部分各分一栏，整数靠右，小数靠左，中间固定一列画小数点。这时再去改 `field` 里面的列宽表就没什么道理了。

您若是喜欢居中的读数，也可以另写一个 `center`，余量的一半补到左边，剩下的补到右边。先把 `9.50` 恢复成 `9.5`，再拿这三行分别试试。笔者更愿意把居中留给标题，读数还是选靠右那版，因为比较两个频率时，个位数字正好落在同一列。

## 只给两格画 `100.0` 呢

您把标签的宽度从 8 调成 10，再把它恢复成 8，单独把数值宽度从 6 调成 8。两次都多出两列，`H` 都会往右挪两格。反过来试试，把两个宽度缩成 3 和 2，再构建运行一次。

这回您会发现 `100.0` 还是原原本本的五个字符。`field` 只是不再补空格，旁边的单位得跟着往后让。刚才纸上定好的位置，到这里就守不住了。

::: warning 预留宽度管不到越界的文字
`field` 给的是最少占用的格数。它既不裁字，也不负责把控制字符换成可显示的文字。这里的标签和读数都是程序自己准备的普通文本。要把一段外来的文字限制在一个按钮里，得在绘制时检查范围，遇到宽字还得决定剩下的一格怎么处理。
:::

请把宽度恢复成 8 和 6。您可以对照仓库里[给文字补空格的函数](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/base/align.hpp)和[打印读数的程序](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/main.cpp)，再看看第二行开头的“时钟”。

如果现在只想改动从左数第二格，咱们可就没法只靠前后拼字符串了。因为那一格正好落在“时”字的右半边。您说，[往这里写个 A，原来那个“时”字怎么办](../03-canvas/13-cells.md)？
