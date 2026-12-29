---
title: "14 · 让终端画出整张画布"
chapter: 3
order: 14
description: "“时钟”两个字占六个 UTF-8 字节，为什么画一遍要写三十六个？从控制序列里找出每个字的位置和颜色，再看看续格花了多少字节。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["13 · 往“时”字的右半格写一个 A"]
related: ["15 · 画面没变，还要再发一遍吗？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 14 · 让终端画出整张画布

麻烦您把[画布上的「时钟」](./13-cells.md)换成青色。`put` 的第四个参数正好空着，填个 36，重新运行一下。要是您还像上回那样拿 `plain()` 打印，您看见颜色变了吗？

笔者倒是很希望它能变。可您翻一下 `plain()`，每格只取了 `text`，连 `ink` 都没读过，终端上哪儿猜去呀。

给 `plain()` 添上设色指令当然可以。不过这样一来，您想把通道表存进文件，拿一个不认识控制序列的编辑器打开，文字里就会夹着一堆奇怪的符号。笔者想留着这份干净的文本，再给同一张画布写一个专门供终端显示的函数 `draw`。把内存里的画面变成显示设备能用的东西，这一层咱们叫它**渲染器**。

## 画完「时」，「钟」写在哪儿？

最省事的办法是把「时钟」一起交给终端，让它自己往右写。笔者想给日后留个方便，哪怕要画的只有一个「钟」，也能跳到它的位置单独写它。您还记得[把光标移到第三行第五列](../01-terminal/05-cursor-position.md)那条指令吗？

画布上「钟」的坐标是 `(2, 0)`，即从 0 数起的列、行。终端的光标定位指令（CUP）把行放前面，两头都从 1 数起。要去的地方写成 `\x1b[1;3H`，紧跟一条 `\x1b[36m` 选择青色前景，再写「钟」。这里的 `\x1b` 表示一个 ESC 字节。

光标定位和擦除显示区（ED）在 [VT100 用户手册第三章](https://vt100.net/docs/vt100-ug/chapter3.html)就能查到。至于青色，您得翻一翻 [xterm 的 SGR 显示属性表](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)，别在老 VT100 的手册里找 36 号颜色了。

## 把「钟」左边的字也画上

给 `~/my-tui/base` 添一份 `paint.hpp`，和 `canvas.hpp` 放在一起。这次不管终端原来写着什么，每画一帧（一幅完整的画面），就从清屏开始。

```cpp
#pragma once
#include "canvas.hpp"
#include <format>

namespace tui {
inline std::string draw(const Canvas& now) {
    std::string out = "\x1b[2J";
    for (int y = 0; y < now.rows(); ++y) {
        for (int x = 0; x < now.cols(); ++x) {
            const auto& cell = now.at(x, y);
            if (cell.width == 0) continue;
            out += std::format("\x1b[{};{}H\x1b[{}m", y + 1, x + 1, cell.ink);
            out += cell.text;
        }
    }
    return out + "\x1b[0m";
}
}  // namespace tui
```

您把 `x = 2`、`y = 0` 和 `ink = 36` 代回 [C++20 引入的 `std::format`](https://en.cppreference.com/w/cpp/utility/format/format.html)，三个 `{}` 刚好填出上面两条指令。工程继续按 C++23 编译。这个自由函数和前面几个一样，定义放在头文件里，写成 `inline`，方便多个源文件包含同一份定义。

这里笔者宁可多发一次颜色。您想，「时」用青色，「钟」要用默认色，假如 `ink` 为 0 时索性什么也不发，刚设的青色还在，连「钟」也跟着变青了。现在填入 0，发出的 `\x1b[0m` 会把显示属性恢复到默认值。末尾再发一次，免得影响您接着敲的命令。

唯独宽度为 0 的续格，渲染器连位置也不去。它占的地方已经由左边那个字画过了。要是您觉得 `text` 反正是空的，走一遍循环也无妨，待会儿咱们专门量量。

::: warning 清屏和光标归位是两条指令
`\x1b[2J` 会擦掉整个可见显示区，连四列画布外的内容也会擦掉，但它不负责把光标送到左上角。第一格能从左上角画起，靠的是循环里发出的 `\x1b[1;1H`。请在方便清屏的终端里试。
:::

## 屏幕上明明只有一行字

把 `~/my-tui/main.cpp` 换成下面这段。顺便留意一下，调用 `draw` 的地方还没有往终端写东西，直到 `std::cout << first << second`，两份指令才一起交给标准输出。

```cpp
#include "base/paint.hpp"
#include <iostream>

int main() {
    tui::Canvas c(4, 1);
    c.put(0, 0, "时钟", 36);
    auto first = tui::draw(c);
    auto second = tui::draw(c);
    std::cout << first << second << '\n';
    std::cout << first.size() << ' ' << second.size() << '\n';
}
```

在 `~/my-tui` 里配置工程，原来的 `status_test` 和 `text_test` 也一起跑：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

<details>
<summary>配置、编译和测试的输出节选（耗时和进度可能不同）</summary>

```text
-- Configuring done (0.2s)
-- Generating done (0.0s)
```

```text
[ 83%] Built target tui
```

```text
1/2 Test #1: status.line ......................   Passed    0.00 sec
2/2 Test #2: text.width .......................   Passed    0.00 sec

100% tests passed out of 2
```

</details>

现在再运行主程序。您留意一下，命令敲下去以后，刚才那行 `./build/tui` 还在不在？

```bash
./build/tui
```

![终端左上角只留了一份青色的「时钟」，下面两个 36 分别是两帧的字节数](../images/terminal/full-frame.png)

清屏指令连刚才敲的命令也擦掉了。前后两帧都往同一个地方画，屏幕上只剩下一份青色的「时钟」。倒是底下这行 `36 36`，把两回的长度都留下了。

「时钟」用 UTF-8 写出来才 6 个字节，另外 30 个字节花到哪里去了？您可以运行 `./build/tui | od -An -tx1`，这时终端不会清屏，`od` 会把原来的控制字节也显示出来。只数开头一帧，别把末尾打印数字用的换行算进去。

清屏占 4 字节，末尾复位又占 4 字节。余下的 22 个字节正好平分给「时」和「钟」，每个字定位要 6 字节，选青色要 5 字节。您把坐标换成两位数，定位串还会再长一点。

## 空字符串能让一帧多出多少字节

请把 `draw` 里跳过续格的 `if (cell.width == 0) continue;` 注释掉。用 `cmake --build build --parallel 2` 重新构建，再跑 `./build/tui`。这回数字变了：

```text
58 58
```

空字符串确实没添一个字节。可轮到「时」的续格时，光标照样往第 1 行第 2 列跑了一趟，还重新选了一回青色。两个续格各多花 11 字节，36 就变成了 58。原来用 GNU Screen 留下的文字硬拷贝里，可见的仍是「时」「钟」两个字，光看文字您并不能发现多发了哪两组指令。

请把跳过续格的判断放回去，再构建一次。您还可以试试 `Canvas c(10, 3)`，摆上几行字，算的时候记得把没填过的普通空格也算进去。

参考工程为了让两版渲染器并存，把您手里的 `base/paint.hpp` 另存成了 [`examples/full_frame.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/examples/full_frame.hpp)，配套的入口是 [`examples/lesson13.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/examples/lesson13.cpp)。您不用跟着改名。

不过笔者还有点不甘心。明明第一次就把「时钟」写好了，[第二个 36 能不能干脆省掉](./15-delta.md)？
