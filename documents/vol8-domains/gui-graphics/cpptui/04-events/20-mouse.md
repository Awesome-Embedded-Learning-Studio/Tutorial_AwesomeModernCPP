---
title: "鼠标点的是画布上哪一格？"
chapter: 4
order: 20
description: "CppTUI 第 20 课：打开十进制坐标的鼠标报告，把序列里的按钮、列、行解出来，坐标减一换算到画布原点，点击处画一个反色的加号。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["分三次读到一个“中”字"]
related: ["没人按键时，程序在做什么？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 鼠标点的是画布上哪一格？

[上一课咱们让解码器把攒齐的序列整条交了出去](19-decoder.md)。这一课处理新的输入来源：咱们点一下鼠标，终端送来的也是一条序列，长得就像 `Esc [ < 0 ; 35 ; 12 M` 似的，里头装的是按钮、列、行三个数，坐标还从屏幕左上角的 `(1, 1)` 数起，而咱们画布习惯从 `(0, 0)` 数起。所以这一课就写 `terminal/pointer.hpp`，把序列翻成带画布坐标的事件，再让程序在点击的位置画一个反色的加号，您点了就能看到它是不是正好落在鼠标底下。

## 为什么需要这个抽象

终端默认是不理鼠标的，咱们不跟它约好，点击就会被当成几个普通字符送了进来，位置信息全丢了。想把点击收进来的话，咱们就得跟终端约好两件事。第一件用 `?1002h` 打开：终端开始报告鼠标的按下、松开，还有按住按键拖动时的移动。第二件用 `?1006h` 打开：坐标也改成了十进制数字直接写进序列，一份完整的报告形如 `Esc [ < 按钮 ; 列 ; 行 M`，末尾大写 `M` 表示的是按下或移动，小写 `m` 表示的是松开。按钮的字段里，0 指的是左键，32 表示报告装的是移动，64 和 65 指的是滚轮向上、向下。坐标的原点在屏幕左上角，而且从 1 数起，咱们画布从 0 数起，所以换算的规则很简单：减一，而且只在解码时做这一次，后面的代码拿到的直接就是画布坐标。上一课的 `Decoder` 正好在这等着：序列攒齐了才整条交出，`pointer` 收到的就是完整报告，咱们不用再操心半截的事。

## 新增 terminal/pointer.hpp

这一课咱们还在 `~/my-tui` 里动手，`session.hpp`、`decoder.hpp`、已有的测试文件和 CMake 目标笔者都留着不动，主程序目标还是原来的 `tui`。`terminal` 目录上一课已经建好了，您不用再建。

`terminal/pointer.hpp` 的全文咱们放在下面，您可以照着敲一遍：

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

`MouseMode` 跟咱们第 18 课写的 `Session` 是同一个思路：构造函数发 `\x1b[?1002h\x1b[?1006h` 打开两种报告，析构函数发带 `l` 的对应序列关掉，谁开的后关。对象活着的时候报告就在，离开作用域就自动还原了，复制被 `= delete` 明令禁止了，免得一份对象把另一份还在用的报告关掉。`pointer` 是个再普通不过的函数，接收解码器交出的完整序列：头三个字节对上 `Esc [ <` 才往下走，然后用 `std::from_chars` 一个字段一个字段地把数读出来，每个字段后面必须跟着咱们期待的字符。读到最后笔者还检查结尾必须是 `M` 或 `m`，尾巴上多了一个字节都算坏序列，咱们就整份拒掉。`x`、`y` 小于等于 0 的也拒：真实报告从 1 起，0 只会来自编造的输入。这三关都过了才减一，画布坐标的换算到这儿就结束了，后面再没人碰报告里的原始数字。动作是按按钮字段和结尾字符来分类的，左键的按下、移动、滚轮各归各，右键和中键本课是不认的，`pointer` 一遇到就只好返回空了。

## 替换 main.cpp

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

不带参数跑时程序做离线对照：喂进两组真实形状的序列，头一组报告的是 `(1, 1)`，另一组报告的是 `(88, 26)`，`pointer` 换算完应该交出的是 `(0, 0)` 和 `(87, 25)`，对不上的话就以退出码 1 收场。而带上参数跑就进入交互：`Session::open` 进的是原始模式，`MouseMode` 打开的是鼠标报告，主循环一个字节一个字节喂给上一课的 `Decoder`，交出的东西里碰到 `q` 或 Ctrl+C（`\x03`）就退出，剩下的交给 `pointer` 认。它认出了点击，咱们就在那个位置画标记：`\x1b[{};{}H` 把光标挪到指定行列，行写在前面而列写在后面，写的是屏幕坐标，所以咱们拿画布坐标加回一。`\x1b[7m` 开的是反色，咱们画一个 `+`，`\x1b[0m` 把颜色恢复了。咱们不把收到的原始序列写回屏幕，屏幕上留下的就只有标记，您想看原始字节的话，可以在 `pointer` 之前把 `*input` 里的可打印字符打出来自己瞧。

## 实测

咱们照旧在 `~/my-tui` 目录下构建，敲的是：

```bash
cmake -S . -B build
cmake --build build --parallel 2
```

旧的目标照常编译，笔者从输出里摘两行给您看：

```text
[ 83%] Built target tui
[100%] Built target text_test
```

接着咱们跑测试：

```bash
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

接下来咱们跑离线对照，敲的是：

```bash
./build/tui
```

```text
0,0
87,25
```

两组输出跟咱们的推演一致，旧测试也照旧通过了。交互的路径要走能送鼠标事件的终端窗口，咱们执行 `./build/tui live`。您在画布左上角和右下角各点一下，反色的加号应该正好落在鼠标底下，按 `q` 退出后屏幕就恢复正常了，鼠标报告也随 `MouseMode` 析构一起关掉了。实测是笔者在 WSL2 里的 Arch Linux 加 GCC 16.2.1、C++23 下做的，鼠标点击用的是 Linux 伪终端回放，也就是用伪终端把录好的点击序列喂给程序。图形终端各自的配置可能不一样，真人手点送进来的字节是不是也这样，笔者没有验证过，Windows Terminal 上真人手动点笔者没试过，字体和输入法的表现请您在自己那边验证。

::: warning 鼠标报告的覆盖面
本课只认 1002 加 1006 组合里按钮相关的几条序列，管的是左键按下松开、按住拖动，滚轮也在内了。
遇到右键、中键的序列，还有按住 Shift 时终端改发的另一套，咱们都没有单独处理，`pointer` 遇到了会返回空，程序就当没看见了。1003 是不按键也报告移动的模式，咱们没开它，鼠标悬停也就收不到事件了。
:::

## 动手试一把

练习 CP07 是一道独立的导出关，题目把 SGR 报告里的坐标换成零基的画布坐标，正好可以拿咱们这课的 `pointer` 去验。这课自己的扩展是四角加中心的点击试验：您在四个角和中心各点一下核对换算，左上角报告的是 `(1, 1)`，换算后的答案是 `(0, 0)`，右下角换算完正好是画布的最后一格。标记要是偏离了一格，多半是加一减一的顺序弄反了。您还可以把离线对照里的序列换成 `"\x1b[<64;5;5M"` 和 `"\x1b[<0;5;5m"`，不过离线主程序只打印坐标，换了输入也不会自动显示动作，想看清滚轮和松开各自被认成了什么，您得自己加一行打印 `p->action`，或者咱们拿调试器看返回值。

## 本课小结与下一步

这一课咱们把鼠标接进了输入管线：`MouseMode` 管报告的开关，`pointer` 把整份序列换成一个按钮加一对画布上的坐标，换算只在解码减一的那次完成，点击的位置会留下一个反色的加号。不过主循环的读取是阻塞式的，咱们只有等图形终端送来按键才收得到输入，您不按键时程序就停在 `read` 上等着，这本身不费什么。可咱们等不到按键的时候，程序也腾不出手来替咱们检查终端尺寸，窗口一变就察觉不到了。下一课咱们把等待和检查尺寸的循环提取成 `app`，状态的改动交给 `update`，画布的呈现交给 `frame`，顺便也回答了没人按键时程序在做什么。

您可以拿它对照着检查自己的版本：

笔者把完整源码的地址放在这里：[第 20 课（GitHub）](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/20)

## 参考

- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [poll(2) — Linux man page](https://man7.org/linux/man-pages/man2/poll.2.html)
- [Xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)
