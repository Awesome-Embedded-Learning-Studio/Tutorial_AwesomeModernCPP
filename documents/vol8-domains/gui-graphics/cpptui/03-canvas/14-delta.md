---
title: "画面没变，还要再发一遍吗？"
chapter: 3
order: 14
description: "CppTUI 第 14 课：让渲染器记住上一帧，逐格比对之后只发真正改动的格子，画面没变就一个字节都不发。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["让终端画出整张画布"]
related: ["改颜色、换宽字和缩放后的重画"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 画面没变，还要再发一遍吗？

上一课笔者让您写下的渲染器，每一帧都把光标挪回了原点，而整张画布还是逐格发一遍。咱们拿 4 列 1 行的时钟实测过，第一帧发了 36 字节，画面完全没变的第二帧还是 36 字节，字节都花在没变化的地方，所以这事得改。上一课的入口在[让终端画出整张画布](13-full-frame.md)，没读过的话您可以从那里接着走。

## 少发了字节，能说明耗时也缩短了吗？

有个容易含糊的地方，咱们把它摆到桌面上说清楚。画面在咱们眼里是 4 个格子，不过到了终端眼里就成了 36 个字节。这一版的 draw 只是返回一个字符串，咱们把它写到终端，字节才会真的发出去。所以程序一秒调一百次 draw 本身，终端其实一个字节都收不到，可只要调用方把返回的字符串写了出去，终端跟着收的就是一百轮重复的字节，哪怕画面其实一个字都没动。带宽和串口缓冲都被这些重复的字节占着，真正的改动反而淹没在里面，所以差量渲染的目标很朴素，画面其实没变的话就一个字节都不发。

咱们常说的差量渲染，意思就是每次只发两帧之间差出来的那部分，而要做到这一点，渲染器手里就得有上一帧的样子，才能知道哪里变了。

## 让渲染器带上上一帧

咱们在 `~/my-tui` 里替换 `base/paint.hpp` 的全部内容：

```cpp
#pragma once
#include "canvas.hpp"
#include <format>
#include <optional>

namespace tui {
class Renderer {
    std::optional<Canvas> previous_;

public:
    std::string draw(Canvas now) {
        bool full =
            !previous_ || previous_->cols() != now.cols() || previous_->rows() != now.rows();
        std::string out = full ? "\x1b[2J" : "";
        for (int y = 0; y < now.rows(); ++y) {
            for (int x = 0; x < now.cols(); ++x) {
                const auto& cell = now.at(x, y);
                if (cell.width == 0) continue;
                if (!full && cell == previous_->at(x, y)) continue;
                out += std::format("\x1b[{};{}H\x1b[{}m", y + 1, x + 1, cell.ink);
                out += cell.text;
            }
        }
        previous_ = std::move(now);
        if (!out.empty()) out += "\x1b[0m";
        return out;
    }
};
}  // namespace tui
```

这里的写法有两个决定值得说一说，咱们一个个看。

第一个是 `previous_` 为什么包在 `std::optional` 里。咱们没给 `Canvas` 写默认构造，渲染器刚出生的时候手里确实没有上一帧，`optional` 正好能表达还没有这么个状态，而 `!previous_` 为真时走整屏路径，咱们清屏之后再逐格全发，所以第一帧就有着落了。

第二个是比对为什么把整个格子都拉进来。`cell == previous_->at(x, y)` 用的等号是咱们在画布那一课给 `Cell` 写的比较，文字、宽度和颜色一起进来了。假如咱们只比文字，您把一个字的颜色从 36 改成 31，文字没变它就被跳过了，终端上的颜色也就永远换不过来，所以光比文字不够，咱们得把整个 `Cell` 拿来比。空间上咱们多存了一份画布，换来的收益是扫描时能跳过没变的格子。咱们算这笔开销到底值不值，得按您自己的界面来：咱们实验里的画布只有 4 个格子，多存一份咱们也扛得住，可要是换成 88 列 26 行的界面，咱们数一数就有 2288 个格子，存储多了一份，比对的时间也跟着涨，所以省下的输出字节和花掉的比对时间，咱们分开记就好。

还有一处您可能注意到了，画布尺寸变了也走整屏。宽字符跨格子的占位信息会随尺寸重排，逐格比对的位置对不上号，这时全画反而稳妥。

## 实测三帧

咱们接着替换 `main.cpp` 的全部内容：

```cpp
#include "base/paint.hpp"
#include <iostream>

int main() {
    tui::Canvas c(4, 1);
    tui::Renderer renderer;
    c.put(0, 0, "时钟", 36);
    auto first = renderer.draw(c);
    auto second = renderer.draw(c);
    c.put(0, 0, "闹", 36);
    auto third = renderer.draw(c);
    std::cout << first.size() << ' ' << second.size() << ' ' << third.size() << '\n';
    return second.empty() && !third.empty() ? 0 : 1;
}
```

咱们的 `main` 里连画三次，同一画面其实画了两遍，随后咱们把原来的字换成了“闹”，返回值顺便当了断言，所以第二帧为空、第三帧不为空才算通过。您在 `~/my-tui` 目录下构建：

```bash
cmake -S . -B build
```

```bash
cmake --build build --parallel 2
```

构建输出里您会看到三个目标依次编译和链接，咱们摘录其中一行，其余的就省略了：

```text
[ 83%] Built target tui
```

接着咱们跑测试：

```bash
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

两个测试都是前面课程写下的，上一课咱们动过渲染器，这一课又替换了 `main.cpp`，它们照旧都通过了，说明咱们没把别处改坏。接着咱们直接运行，看看它报的字节数：

```bash
./build/tui
```

```text
36 0 18
```

咱们逐个念一下输出的三个数。这里打印的是 draw 返回字符串的长度，您把字符串写到终端，它才会真的出去。第一帧生成了 36 字节，跟上一课是一样的，因为咱们手里还没有上一帧，所以只能全画。第二帧生成了 0 字节，画面其实没变，咱们一个字节都没有生成。第三帧生成了 18 字节，改成了“闹”的格子挪了光标、发了新字。要是放在上一课整屏重画的渲染器手里，咱们改字的第三帧也得从头发一遍，发出来的还是 36 字节，这么一比，咱们省下的就是第二帧整份的 36 字节，第三帧也省下了 18 字节。

咱们存一份目标画面，再拿当前的画面逐格对照，而只有差异才被发出去。[BSD curses 论文](https://docs-archive.freebsd.org/44doc/psd/19.curses/paper.html)的第 1.3 节讲优化更新时，对照的就是当前屏 curscr 与目标屏 stdscr，咱们这里做的事和它是同一件，只不过规模小得多。

## 什么时候还得全画

差量其实不是处处都好，笔者给您列两条边界。画面大面积变动的时候，比如动画一帧就动了几十个格子，逐格发的定位序列加起来未必比一次清屏便宜，所以这时全画反而干净。还有程序启动后的第一帧、终端被拉大拉小之后，渲染器手里的上一帧已经不可信，所以都得回到整屏路径。

## 试坏与改回

咱们做个实验体会跳过的价值。咱们用编辑器打开 `base/paint.hpp`，把比对的那一行注释掉：

```cpp
// if (!full && cell == previous_->at(x, y)) continue;
```

您重新构建之后再运行一遍 `./build/tui`，咱们这回看到的是 `36 32 32`，程序也就以退出码 1 停了下来，因为 `second.empty()` 的检查过不去了。输出的三个数咱们一个个看。第一帧还是发了 36 字节，咱们算一下就知道，4 字节花在了清屏上，两个字各占了 14 字节，末尾另有 4 字节的样式复位。后两帧就各是 32 字节了，上一帧已经存进渲染器了，`full` 也就不为真了，清屏的 4 字节就省下来了，剩下的还是两个字加样式复位。跟上一课整屏重画的 36 字节相比，少的就是那一次清屏，其余的字节照旧每帧都发，跳过没变格子的机制整个失效了。实验完了咱们把这行注释放出来，而后再构建一遍，`36 0 18` 就回来了，第二帧就一个字节都不发了，等于改回了原样。

要是只改颜色呢？这版程序打印的是字节数，咱们在终端上看不到颜色。您在画完第三帧以后调用 `c.put(0, 0, "闹", 31)`，这样就只改了“闹”的 `ink`，再把 `renderer.draw(c).size()` 的值也打印出来。要是咱们只比 `Cell` 的 `text`，第四帧的长度就会是 0。恢复整个 `Cell` 的比较后再跑，笔者这里第四帧就有了 18 个字节。

## 本课小结与下一步

本课咱们把每帧全画的渲染器改成了持有上一帧的差量渲染器，同一画面第二帧从 36 字节降到了 0，改一个字的第三帧只要 18 字节。您再看看光标的定位序列，整屏重画从左上角的第一格开始，差量重画就直接定位到有变化的第一格。两版在输出末尾加的 `\x1b[0m` 都只复位样式，咱们并没有让光标自动回到左上角。下一课笔者陪您把改颜色、宽窄替换和改尺寸这几路改动过一遍。

本课源码咱们放在 GitHub 上，地址是[仓库里的 course/14 目录](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/14)。

想再多练一把的话，练习库里给本课配了一道选做题 CP04，练的正是跳过两帧之间没变的格子，入口在[实验工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/README.md)的练习关里，不在您自己的 `~/my-tui`。要改的是导出目录里 `cp04-delta/practice/base/src/renderer.cpp` 的 `Renderer::render`，那边的起点版本连相同的画面也在反复发送，您要在不需要整屏重画的时候才比对上一帧的同一位置，对续格的处理照旧保留。改完以后您连发两帧相同的画面，第二帧在您手里就该一个字节都不发，接着来一个文字不变、只换颜色的测试，看看这时候您手里的比较该落在字符串上，还是您得把整个 Cell 拉进来一起比。
