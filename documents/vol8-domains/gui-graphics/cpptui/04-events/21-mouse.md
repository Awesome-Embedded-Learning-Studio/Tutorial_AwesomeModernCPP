---
title: "21 · 鼠标点的是画布上哪一格？"
chapter: 4
order: 21
description: "在终端里点一下，让一个反色加号落在鼠标下面。对着左上角和右下角的两份报告，弄清坐标从哪儿开始数、行列又为什么换了次序。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["20 · 分三次读到一个“中”字"]
related: ["22 · 没人按键时，程序在做什么？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 21 · 鼠标点的是画布上哪一格？

请在终端里找一段编译输出，按住鼠标左键拖过去。您多半选中了一片文字。可要是将来咱们在逻辑分析仪里拿鼠标拖一下分隔线，终端还替您选文字，这条线怎么知道您要把它拖到哪儿呢？

有意思的地方是，程序连鼠标设备都不用打开。问终端要就行。支持鼠标报告的终端可以把刚才发生的事编成一串字节，和上方向键一样，从标准输入交给程序。

## 这一下点在第 35 行，还是第 35 列？

假设[刚写好的解码器](./20-decoder.md)交来了 `\x1b[<0;35;12M`。您还记得往终端上写字用的 `\x1b[35;12H` 吧？那条指令让光标去第 35 行第 12 列。要是照着它读鼠标报告，笔者这台只有 26 行的终端，鼠标都快点到桌子上去了。

您翻一下 [xterm 手册里 Mouse Tracking 这一节](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)，SGR 鼠标报告里写的是按钮编码、**列、行**。开头的 0 配上末尾的大写 `M`，表示没有修饰键的左键按下。报告里的 `(35, 12)` 从 1 数起，换到画布上就是 `(34, 11)`。再把这个位置送给画笔，定位指令得写成 `\x1b[12;35H`。

笔者想让以后的按钮直接拿着这个 `(34, 11)` 去和自己画的位置比。倘若每个按钮都要记得从终端坐标里减一，等把按钮挪进窗口，窗口又减了一回，您就知道有多难查了。

## 什么时候报告，用什么格式报告

在 `~/my-tui/terminal` 里新建 `pointer.hpp`，`session.hpp`、`decoder.hpp` 和现有的构建目标先留着。`MouseMode` 构造时发出两条指令。`?1002h` 让终端报告按下、松开，以及按住按钮跨格拖动。`?1006h` 再请它用刚才那种十进制格式写坐标。一个选时机，一个选格式。

```cpp
#pragma once
#include <charconv>
#include <iostream>
#include <optional>
#include <string_view>

namespace tui {
struct MouseMode {
    MouseMode() { std::cout << "\x1b[?1002h\x1b[?1006h" << std::flush; }
    ~MouseMode() { std::cout << "\x1b[?1006l\x1b[?1002l" << std::flush; }
    MouseMode(const MouseMode&) = delete;
    MouseMode& operator=(const MouseMode&) = delete;
};

struct Pointer {
    enum Action { down, move, up, wheel_up, wheel_down } action;
    int x, y;
};

inline std::optional<Pointer> pointer(std::string_view s) {
    if (!s.starts_with("\x1b[<")) return {};
    s.remove_prefix(3);
    auto field = [&](int& value, char stop) {
        if (s.empty()) return false;
        auto end = s.data() + s.size();
        auto [p, ec] = std::from_chars(s.data(), end, value);
        if (ec != std::errc{} || p == end || *p != stop) return false;
        s.remove_prefix(p - s.data() + 1);
        return true;
    };
    int button, x, y;
    if (!field(button, ';') || !field(x, ';') || s.empty()) return {};
    char last = s.back();
    if (!field(y, last) || !s.empty() || x <= 0 || y <= 0) return {};
    --x;
    --y;
    if (button == 0 && last == 'm') return Pointer{Pointer::up, x, y};
    if (last != 'M') return {};
    if (button == 0) return Pointer{Pointer::down, x, y};
    if (button == 32) return Pointer{Pointer::move, x, y};
    if (button == 64) return Pointer{Pointer::wheel_up, x, y};
    if (button == 65) return Pointer{Pointer::wheel_down, x, y};
    return {};
}
}  // namespace tui
```

沿着 `pointer` 读一遍刚才那串字节。去掉 `ESC [ <`，剩下 `0;35;12M`。第一次 `field` 调用 [C++17 的 `std::from_chars`](https://en.cppreference.com/w/cpp/utility/from_chars.html) 读出 0，还拿到了停下来的位置 `p`。必须正好停在分号上，才能连分号一起略过，继续读 35。末尾的 12 后面跟的是动作标记。这里先借 `s.back()` 找到它，再检查读完后有没有多余的字节、标记和按钮编码能不能配上。

把末尾的 `M` 改成小写 `m`，同样的 0 就成了左键松开。要是按着左键拖动，按钮字段会加上表示移动的 32。滚轮向上和向下分别认 64、65。`Pointer` 留下动作和画布坐标，到了画按钮的时候就用不着再认识这些编号了。

::: warning 读出了坐标，不见得点在按钮上
`pointer` 拒绝非正的原始坐标，可它手里没有画布尺寸，没法检查右边和下边是否越界。这版只认上面那几种组合，中键、右键或带修饰键的报告会返回空。有的终端还会把 Shift 加拖动留给选中文字。咱们没开 `1003`，单纯移动鼠标也别指望收到悬停通知。
:::

## 拿一枚加号当画笔

要检查这次换算，最直观的办法是在刚才点过的位置画个 `+`。不过笔者还想留一份不用鼠标也能做的检查。请把 `~/my-tui/main.cpp` 换成下面的内容：

```cpp
#include "terminal/decoder.hpp"
#include "terminal/pointer.hpp"
#include "terminal/session.hpp"
#include <format>

int main(int argc, char**) {
    if (argc == 1) {
        for (auto s : {"\x1b[<0;1;1M", "\x1b[<0;88;26M"}) {
            auto p = tui::pointer(s);
            if (!p) return 1;
            std::cout << p->x << ',' << p->y << '\n';
        }
        return 0;
    }
    auto session = tui::Session::open();
    if (!session) return 1;
    tui::MouseMode mouse;
    tui::Decoder decoder;
    char byte;
    while (read(0, &byte, 1) == 1) {
        decoder.push({&byte, 1});
        auto input = decoder.pop();
        if (!input) continue;
        if (*input == "q" || *input == "\x03") break;
        if (auto p = tui::pointer(*input)) {
            std::cout << std::format("\x1b[{};{}H\x1b[7m+\x1b[0m", p->y + 1, p->x + 1)
                      << std::flush;
        }
    }
}
```

前面 `argc == 1` 那一段，给 `pointer` 的是一个 88 列、26 行窗口的左上角和右下角。您故意把 `--x` 和 `--y` 去掉，光在终端里看加号，很容易和输出时的换算混在一起。这里把中间结果单独打印出来，直接看画布坐标就清楚了。`if (!p)` 只检查能否认出报告，数字对不对还得自己核对。

有额外参数才打开[终端会话](./19-session.md)。先建 `session`，再建 `mouse`。退出时顺序刚好反过来，`MouseMode` 的析构函数先把开关末尾的 `h` 换成 `l`，依次关掉两种模式，再由会话切回主屏。这里也禁止复制 `MouseMode`，免得副本先销毁，替还在工作的程序关掉报告。

循环里只有认出的报告能画加号，按下、拖动、松开和滚轮都走同一个分支。先按行列顺序把坐标加回一，再用 `\x1b[7m` 设反色，写 `+`，随即复位。想看原始报告，可以在 `pointer` 前面另记一份十六进制字节，别把输入中的控制序列原样送回终端。

在 `~/my-tui` 里构建：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

<details>
<summary>构建和两项文字测试的输出节选</summary>

```text
[ 83%] Built target tui
[100%] Built target text_test
```

```text
100% tests passed out of 2
```

</details>

不带参数，看看刚才留的两份报告：

```bash
./build/tui
```

![两次离线解码分别打印 0,0 和 87,25](../images/terminal/mouse.png)

为什么笔者非要您看第二行呢？左上角的横纵坐标都是 0，您就算把两个数的位置写反了，第一行也看不出区别。第二行要是变成 `25,87`，就该回去看看究竟把谁当成列了。

## 用鼠标画条斜线试试

在支持上述鼠标模式的终端里运行：

```bash
./build/tui live
```

在四角和中央各点一下，挪开鼠标，看看加号有没有偏一格。再按住左键慢慢拖一条斜线。您要是拖得快，线中间还可能断开，因为程序只在收到报告的位置点一个加号，并没有把相邻两点连起来。按小写的 `q` 或 `Ctrl+C` 退出。

![32 列 9 行的终端里，四个角各有一个反色加号，中间七个加号斜着排开](../images/terminal/mouse-live.png)

为了让您看清哪些点没画，笔者给 `live` 回放了四角的点击，又从第 7 列、第 2 行按下，往右每隔三列、往下每隔一行才送一次移动报告。中间这几处空白就是这样来的。

还可以把离线的两份输入换成 `"\x1b[<64;5;5M"` 和 `"\x1b[<0;5;5m"`。两次都是 `(4, 4)`，可一个在滚动，一个在松手。您得另外打印 `p->action`，或在调试器里看一眼 `Pointer`，才能区分它们。

这个小程序有件事还没办妥。单按 Esc，`decoder.pop()` 决定等等看，紧跟着程序就回到 `read` 里等下一个字节去了。您若把手拿开，谁来告诉解码器已经等够了？还真得想想[没人按键时程序在做什么](./22-loop.md)。

两种运行方式都在 [`examples/lesson20.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/examples/lesson20.cpp)，坐标换算请对照 [`terminal/pointer.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/terminal/pointer.hpp)。

## 参考

- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [poll(2) — Linux man page](https://man7.org/linux/man-pages/man2/poll.2.html)
- [Xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)
