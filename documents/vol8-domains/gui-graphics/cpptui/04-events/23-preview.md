---
title: "23 · 把一帧界面保存成纯文本"
chapter: 4
order: 23
description: "为什么把输出重定向到文件，里面却一个字也没有？用同一块面板生成纯文本和带控制序列的预览，再用固定尺寸比较布局。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["22 · 没人按键时，程序在做什么？"]
related: ["24 · 高亮移走了，为什么通道还关着？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 23 · 把一帧界面保存成纯文本

笔者想把[刚才那个能数回车的面板](./22-loop.md)贴到这篇文章里。要是每回改个布局都得把终端窗口拖到指定大小，再截张图，那还挺麻烦的。能不能像保存普通程序的输出一样，直接把画面存到文件里？

请您在 `~/my-tui` 里拿上回编好的程序试试。这里用 `mktemp -d` 单独建一个临时目录，免得重定向时盖了您原来的文件。下面几条命令都在同一个 shell 里敲。

```bash
preview=$(mktemp -d)
./build/tui > "${preview:?}/panel.txt"
echo $?
wc -c < "$preview/panel.txt"
```

程序说「需要交互终端」，退出码是 1，文件里有 0 个字节。等等，消息明明在终端上看见了，怎么文件还是空的？

`>` 把标准输出接到了普通文件上，标准错误还连着终端。您去看一眼[会话的 `open`](./19-session.md)，正是笔者自己写下的 `isatty(1)` 让它提前返回了。`interact` 拿到错误，用 `std::cerr` 报了出来，连第一次 `frame` 都没走到。

## 如果把 isatty 的判断删了呢

先别删，咱们顺着程序走一遍。输入还是终端，于是回显关掉了。切换备用屏、隐藏光标的指令写进了文件。接着 `screen()` 去问这个文件有多少行、多少列，问不出来，退到 1×1。画完这一个格子，它还得等您按 `q`。这跟笔者想要的 32 列、3 行差得也太远了。

回头看 `Panel::frame`，它要的东西其实很少。面板自己记着计数，外边给个尺寸，就能交出画布。您甚至可以一回也不进事件循环，直接问它要一张。这种在指定状态、指定尺寸下取出来的界面，后面咱们会拿它做**快照测试**，也就是把这次画出的结果跟预先认可的结果比较。

这里有个小区别。您刚才在交互程序里敲了五次回车，退出来再运行预览，得到的会是 5 吗？新开的进程会新建一个 `Panel`，所以看到的仍是 0。要留下第五次回车的画面，得在那个状态上调用 `frame`，或者把那五次操作重新交给面板。这件事留到[回放操作](../09-integration/53-replay.md)的时候再做。

## 给同一个面板选个去处

笔者想保留不带参数时的交互方式。要一份能贴进文章的文字，给 `--plain`。想查光标挪到了哪儿，给 `--ansi`，把控制序列也留下。两种预览都允许再跟一对数字，列数在前，行数在后。

请在 `~/my-tui/app` 中新建 `run.hpp`，放在 `loop.hpp` 旁边。原来的面板、终端会话和 CMake 配置都不用改。

```cpp
#pragma once
#include "loop.hpp"
#include <charconv>

namespace tui {
inline bool dimension(std::string_view s, int& value) {
    auto last = s.data() + s.size();
    auto [p, error] = std::from_chars(s.data(), last, value);
    return error == std::errc{} && p == last && value > 0 && value <= 512;
}

template <class View>
int run(View& view, int argc, char** argv) {
    if (argc == 1) return interact(view);
    std::string_view mode = argv[1];
    Size size{88, 26};
    if ((mode != "--plain" && mode != "--ansi") || (argc != 2 && argc != 4) ||
        (argc == 4 && (!dimension(argv[2], size.cols) || !dimension(argv[3], size.rows)))) {
        std::cerr << "usage: tui [--plain | --ansi] [columns rows]\n";
        return 2;
    }
    auto c = view.frame(size);
    std::cout << (mode == "--plain" ? c.plain() : Renderer{}.draw(std::move(c)));
    return std::cout ? 0 : 1;
}
}  // namespace tui
```

这里有个看起来多余的 `p == last`。您把 `32abc` 当作列数交给 [C++17 的 `std::from_chars`](https://en.cppreference.com/w/cpp/utility/from_chars.html)，它能成功读到 32，`error` 也不报错，只是 `p` 停在 `a` 那里。要拒绝这个参数，就得确认数字一直读到了结尾。换成 [C++11 的 `std::stoi`](https://en.cppreference.com/w/cpp/string/basic_string/stol.html) 也可以，不过同样得接住它通过 `pos` 交回的位置再查，光看返回的整数还是会收下 32。

`dimension` 还要核对画布能接受的范围，从 1 到 512，宽高各查一遍。模式和尺寸都对了才去要 `view.frame(size)`。为什么 `--ansi` 这边可以随手造一个临时的 `Renderer`，前面却反复提醒您要把上一帧留着？因为打开一份预览文件的人手里没有上一帧，恰好需要一张能从头画起的完整画面。

把 `main.cpp` 换成下面几行，命令行参数原样交给 `run`：

```cpp
#include "app/run.hpp"
#include "panel.hpp"

int main(int argc, char** argv) {
    Panel panel;
    return tui::run(panel, argc, argv);
}
```

`argc == 1` 时直接进 `interact`，所以不带参数再做开头那个重定向实验，仍然会得到空文件和退出码 1。参数写错则在打开会话、构造画布之前返回 2。预览分支写完一帧就返回，检查到标准输出失败时返回 1。

## 文件里确实有三行吗？

在 `~/my-tui` 里按 C++23 构建：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

<details>
<summary>编译结果和预览之外的两项测试</summary>

```text
[ 66%] Building CXX object CMakeFiles/text_test.dir/text_test.cpp.o
[100%] Built target tui
```

```text
100% tests passed out of 2
```

</details>

接下来要一张宽 32 列、高 3 行的画布。请留意下面的提示符，您能从它的位置数出程序一共写了几行吗？

```bash
./build/tui --plain 32 3
```

![请求 32×3 的画面，第一行写着 32x3 Enter=0 Q 退出，下面留有空行，最后才是 zsh 提示符](../images/terminal/plain.png)

笔者这里 `Q 退出` 和目录名之间居然隔了三行。画布一共才三行，怎么多出一行空白？您回头看[第一次打印通道数](../01-terminal/02-first-line.md)，那回程序只写了一行，目录名上面也空着一行。原来笔者用的提示符自己还会多留一行。要数程序究竟写了几行，还是得看它交出去的字节。

请留在 `~/my-tui`，把结果写到刚才那个临时目录里。要是您中途换过 shell，先重新运行 `preview=$(mktemp -d)`。

```bash
./build/tui --plain 32 3 > "${preview:?}/panel.txt"
wc -l < "$preview/panel.txt"
od -An -tx1 -v "$preview/panel.txt"
./build/tui --ansi 32 3 > "$preview/panel.ansi"
echo $?
od -An -tx1 -N 10 "$preview/panel.ansi"
```

`wc -l` 数的是换行符，您可以在 `od` 的输出里找三处 `0a`。后两行除了换行就是空格 `20`。别拿 `wc -c` 的字节数除以 3 去猜画布宽度，「退出」这两个汉字的 UTF-8 字节数和它们占的列数就不一样。

同样的尺寸换成 `--ansi`，退出码是 0，文件开头先写了清屏 `\x1b[2J`，接着才定位到左上角 `\x1b[1;1H`。把这两份文件直接拿给 `diff`，您比出来的是两种写法的差别。要查布局有没有挪动，请拿两次相同尺寸的 `--plain` 输出去比。若要查颜色，纯文本里连颜色都没有，还得像[检查重画](../03-canvas/16-repaint.md)时那样去看指令。

::: warning 不打开会话也能清屏
预览没有调用 `Session::open`，不会修改 `termios`。但 `--ansi` 如果直接输出到终端，那些指令照样会执行。不给尺寸时两种预览都固定用 88 列、26 行，不会查询您的实际窗口大小。想检查原始字节，请像上面那样先写进文件。
:::

## 让窗口立起来

您可以临时把 `dimension` 的两个输出参数 `size.cols` 和 `size.rows` 对调，重新构建，再跑 `./build/tui --plain 32 3 | wc -l`。明明只改了两个名字，画面就从横着的三行变成竖着的三十二行了。改回来后，分别试试 `--plain 32 3` 和 `--plain 40 5`，行数该跟着第二个数走。再不带参数运行，敲回车确认计数还会涨，按 `q` 回来。

还有个小实验。给它一个没有写过的选项：

```bash
./build/tui --png
```

```text
usage: tui [--plain | --ansi] [columns rows]
```

紧跟着敲 `echo $?`，退出码是 2。换成 `--plain 0 3`、`--plain 513 3` 或 `--plain 32abc 3`，也都打印同一行用法，返回 2。头两个数超出了画布的范围，末尾那个正好可以检查 `p == last` 有没有漏写。

参考工程里可以对照 [`app/run.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/app/run.hpp) 和 [`main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/main.cpp)。您还留着那份 `wave.hpp` 吧？咱们终于能把回车计数器换回逻辑分析仪了。这回试着[关掉 MOSI，再把高亮挪走](../05-scope/24-channels.md)，看看打印的 `通道  3/4` 到底该跟着谁变。

## 参考

- [from_chars — cppreference](https://en.cppreference.com/w/cpp/utility/from_chars)
- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [Xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)
