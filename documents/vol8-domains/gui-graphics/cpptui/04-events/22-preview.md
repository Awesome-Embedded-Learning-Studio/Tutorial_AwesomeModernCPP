---
title: "把一帧界面保存成纯文本"
chapter: 4
order: 22
description: "CppTUI 第 22 课：给 tui 加命令行参数，交互模式重定向直接报错退出，--plain 32 3 出一帧纯文本即退，--ansi 保留控制序列供预览，用 from_chars 校验尺寸参数。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["没人按键时，程序在做什么？"]
related: ["高亮移走了，为什么通道还关着？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 把一帧界面保存成纯文本

[上一课讲了没人按键时程序在做什么](21-loop.md)，咱们把等待输入和查尺寸的循环提取进了 `app`。现在笔者想存一帧画面贴进文档里对照两版布局。可您试试把上一课程序的标准输出重定向到文件里，文件却是空的。程序往标准错误里写了一句 `需要交互终端`，就以退出码 1 结束了。

## 为什么需要这个抽象

咱们顺着上一课的 `main` 往下找，它直接进了 `interact`。您看 `Session::open` 里的 `isatty(1)`，它查的是标准输出是不是终端。咱们把输出改到普通文件里，`Session::open` 在改动终端属性之前就报错了。您要是只想存一帧画面，咱们就得绕开交互，向应用要一张画好的画布。

参数入口咱们交给 `run` 来管：它读参数，交互模式照旧走原来的 `interact`，带了参数就向应用要一帧画布，按纯文本或者带控制序列的写法写进标准输出，然后就退出了。预览的分支不碰终端属性，重定向到文件里就是干净的文本或者序列。咱们把两种模式压在同一个函数里，剩下的 `main` 就只剩转发。

参数里的行列数得检查，笔者在这里挑过解析函数。`std::stoi` 也能把 `32` 这样的字符串变成数字 32，可它遇到 `32abc` 时就把 32 交出来了，尾巴上的 `abc` 不吭声（cppreference 对这个行为有说明）。所以咱们选了 `std::from_chars`：它交回两个信息，一个是读到哪儿停下的位置，一个是出错与否的标记，两个都查过了才算数。正数、不超过 512 这些界限也在这一步卡住了，免得有人传个 0 进来把画布做没了。

## 新增 app/run.hpp 和替换 main.cpp

咱们还在 `~/my-tui` 里动手，留着 `terminal` 目录、`base` 目录、`panel.hpp`、已有的测试文件和 CMake 目标不动，默认的主程序目标还是 `tui`。CMakeLists.txt 咱们不用改，目标还是原来的那几个源文件。`app` 目录上一课已经建好了，咱们直接进它，把新的头文件写进去。咱们把 `app/run.hpp` 写成下面这样，头文件咱们一个都不能漏，要用的 `from_chars` 住在 `<charconv>` 里：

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

咱们看 `dimension`：它把一个参数当字符串看，`string_view` 就是一段不拥有内容的字符区间，省去了拷贝。`from_chars` 的结构化绑定一次拿到位置 `p` 和错误码 `error`，`p` 必须走到字符串的末尾，意思是整个参数都被当成了数字，`32abc` 在这儿就过不去了。`run` 的第一个分支最要紧：不带参数就交给原来的 `interact`，咱们把标准输出重定向到文件里时，`Session::open` 开不了原始模式，于是程序向标准错误写了 `需要交互终端`，拿到的退出码是 1，而标准输出一个字节也没有，所以文件还是空的。这是上一课定好的行为，而本课没动它。咱们传错参数时，程序打的用法说明带着退出码 2，行列数都合法了才向应用要画布。`--plain` 走 `Canvas::plain` 出来的是纯文本，`--ansi` 用第 14 课的 `Renderer` 保留控制序列，输出失败时的退出码是 1。您不给尺寸的话，用的就是默认的 88 列 26 行。

咱们把 `main.cpp` 整个换掉，剩下的就这几行：

```cpp
#include "app/run.hpp"
#include "panel.hpp"

int main(int argc, char** argv) {
    Panel panel;
    return tui::run(panel, argc, argv);
}
```

`Panel` 咱们一行没改，交互模式下它的表现跟上一课一模一样，差别只在多了一条不碰终端的预览路。

## 实测

咱们在 `~/my-tui` 目录下构建：

```bash
cmake -S . -B build
cmake --build build --parallel 2
```

咱们这边新旧目标都过，从输出里摘两行给您看：

```text
[ 66%] Building CXX object CMakeFiles/text_test.dir/text_test.cpp.o
[100%] Built target tui
```

接着咱们跑测试：

```bash
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

咱们敲下面的命令，出 32 列 3 行的纯文本一帧。画布每一行都补足到了 32 列宽，为方便您对照，咱们把行尾的填充空格略去了：

```bash
./build/tui --plain 32 3
```

```text
32x3 Enter=0 Q 退出


```

咱们给 `--ansi` 喂同一份画布，交出来的却是控制序列，开头是清屏加光标归位的那一批（`\x1b[2J` 和 `\x1b[1;1H`），一帧交完就退出了，拿回来的是退出码 0。咱们把两种输出各重定向到一个文件，`diff` 一下就能看出纯文本和序列的差别。预览的分支没打开过 `Session`，终端的属性一个字节没动，跑完命令行还在原来的模式里。

错误路径笔者挨个试过，写错的参数它也拦得住，换成不存在的 `--png`：

```bash
./build/tui --png
```

```text
usage: tui [--plain | --ansi] [columns rows]
```

拿到的是退出码 2。行列数笔者传过 0、传过 513、传过 `32abc`，全在 `dimension` 那一关退了回来，打的也是这行用法说明。咱们不带参数、把标准输出重定向到文件里，文件依然是空的，`需要交互终端` 这句打在了终端上，它走的是标准错误，咱们查到的退出码是 1，终端的模式没被动过。

实测在 WSL2 里的 Arch Linux 加 GCC 16.2.1、C++23 下做，上面的输出都能对上号。交互路径咱们另在伪终端里回放过：回车计数照常涨，Ctrl+C 干净退出了，屏幕模式也恢复了。您在别的终端模拟器里跑的时候，结果怎么样，欢迎告诉笔者。

::: warning 预览尺寸是定值
您带 `--plain` 或 `--ansi` 却不给行列数时，画布按默认的 88 列 26 行画，与当前终端窗口的实际大小无关，咱们没有让它自己去适配窗口。想让预览跟着命令行参数走的话，见下面的练习 CP09。
:::

## 动手试一把

您可以选做练习 CP09。咱们刚写的 `run` 和参考工程都按列数、行数的顺序读参数。只有导出的练习里，`Driver::Driver` 故意把行列读反了，结果短的一边放不下标题。您打开 `cp09-loop/practice/libs/app/src/app.cpp`，沿用已有的 `dimension` 校验，把 `--plain 列数 行数` 的参数顺序改回来。

您改完拿 `--plain 32 3` 敲一遍，就该看到您指定的 32 列、3 行。您再换成 `--plain 40 5`，咱们期望得到 40 列、5 行。交互模式下您敲回车，咱们就能看见计数照常涨。最后您把宽度改成 0 试一下，您想一想，预览的参数错了的话，程序应不应该接管终端？

## 本课小结与下一步

这一课咱们给程序装上了参数入口，不带参数就走交互的老路，`--plain` 交出一帧纯文本就退出了，`--ansi` 留着控制序列供咱们预览，尺寸参数咱们用 `from_chars` 连尾巴一起查，错的和超界的都退回用法说明。下一课[高亮移走了，为什么通道还关着？](../05-scope/23-channels.md)用一个行号记录焦点，给每条通道各留一个自己的开关，把通道数改成从开关里算出来的数。

咱们把本课的增量源码放在仓库的 [course/22 目录](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/22)里了。

## 参考

- [from_chars — cppreference](https://en.cppreference.com/w/cpp/utility/from_chars)
- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [Xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)
