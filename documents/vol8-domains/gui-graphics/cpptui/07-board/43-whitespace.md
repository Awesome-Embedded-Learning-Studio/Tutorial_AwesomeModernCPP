---
title: "43 · 表单上哪些框线可以去掉？"
chapter: 7
order: 43
description: "把 TinyBoard 的文字和命中区域留在原处，用 Ctrl+L 换粗线、细线和留白，再挪动一行读数观察分组。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["42 · 进度条还在走，工程名已经改了"]
related: ["44 · 画了两次，等待动画该转几格？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 43 · 表单上哪些框线可以去掉？

这次笔者把图放到前面来。请您找一下 USART 现在开没开，再看一眼采样频率是多少。三张图随便挑一张就行。

![TinyBoard 的同一区域。粗线和细线版都用一条竖线隔开左右两栏，留白版去掉了分隔线，21 Hz 下方的滑轨仍在](../images/lesson41-frames.png)

好，现在麻烦您从最下面那张图里找一条横线。

还真有一条，就在 21 Hz 底下。要是笔者嫌画面上横线太多，把它也擦了，您上哪儿去拖那个 `#` 呢？

## 一条线是画给谁看的

[刚做完的 TinyBoard](./42-snapshot.md) 更接近最下面那张。上面两张的线是这次特意加回去的。两道横线从头到尾把配置项夹在中间，下方才轮到预览和记录。中间那条竖线隔开左右两栏。它们都用来告诉您哪些东西放在一组，拿掉以后，没有哪个控件因此少了一块能点的地方。

滑轨上的短横就有点儿意思了。哪怕只删掉 `Slider::paint` 里画短横的那一句，程序照样会拿 `track(s)` 去判断您有没有点在轨道上。您只是看不出哪里能点了。右下角用来缩放窗口的 `+` 也一样，去掉它，鼠标照旧能把窗口拽大，前提是您知道该去抓那一格。

笔者愿意先留下能提示操作范围的符号。至于分组用的线，咱们有别的办法可以试。

## 把 21 Hz 挪远一点

您看第三张图，左边「已选 F103C8」和右边「采样频率 21 Hz」恰好排在同一行。为什么我们仍然很容易把 21 Hz 跟它下面的滑块看成一组，而不把它当作左边那颗芯片的型号说明？

在这张 68 列的表里，左边的文字从第 2 列起，右边那组从第 36 列起。频率和轨道的左端又恰好对齐，行号一个是 12，一个是 13，中间连一行空白也没有。您往上看，SPI 在第 9 行，中间倒留出了第 10、11 两行。

人容易把位置靠近的东西看作一组，界面设计里常把这条经验叫作[邻近原则](https://lawsofux.com/law-of-proximity/)。用明确的边界把元素围起来也能提示分组，叫作[共同区域原则](https://lawsofux.com/law-of-common-region/)。同一张表上这两种提示可以一起用，也可能互相干扰。您把频率读数挪到第 10 行，紧挨着 SPI，再把滑轨留在第 13 行。数字没变，可它读起来像不像在交代 SPI 的工作频率了？

这个实验笔者想留到后面单独做。要是一边擦掉线，一边挪文字，您觉得好读了，到底是哪一次改动帮的忙呢？

## 换版式时，刚输入的名字还在吗？

在 `~/my-tui` 里新建 `study.hpp`，保留原先的 `board.hpp`。咱们用同一个正在运行的 `TinyBoard` 换版式，这样编辑到一半的工程名、正在走的进度，都不必为了看下一张图重新来一次。

```cpp
#pragma once
#include "board.hpp"

struct BoardStudy : TinyBoard {
    int style = 0;
    bool update(const tui::Event& e, tui::Size s) {
        if (e.text == "\x0c" && layer == none) {
            style = (style + 1) % 3;
            return true;
        }
        return TinyBoard::update(e, s);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = TinyBoard::frame(s);
        if (!fits(s) || layer != none) return c;
        c.put(2, 21, "Ctrl+L 换版式");
        if (style == 2) return c;
        auto vertical = style == 0 ? "┃" : "│";
        auto horizontal = style == 0 ? "━" : "─";
        for (int y = 2; y <= 15; ++y) c.put(s.cols / 2 - 1, y, vertical);
        for (int x = 1; x < s.cols - 1; ++x) {
            c.put(x, 2, horizontal);
            c.put(x, 15, horizontal);
        }
        return c;
    }
};
```

`Ctrl+L` 在这里对应 `\x0c`。没有浮窗时，`style` 从 0 走到 1，再到 2，然后回到 0。`frame` 每次都从 `TinyBoard::frame` 拿一张新画布，所以选到 2 直接返回就行。您不必找出上次画线的那一百多个格子，一个接一个改回空格。还记得[渲染器为什么要保留上一帧](../03-canvas/15-delta.md)吗？这回轮到它去比较哪儿该擦了。

笔者把竖线放在右栏起点左边一列，也就是 68 列时的第 33 列。工程名从第 2 列起最多占 28 列，连编辑框最右边那格也只到 29。右边的轨道从第 36 列起。拿这两个数核对一下，就知道竖线会不会碰到正在反色的字。竖线先画，横线后画，所以最上面和最下面的交点都只留下横线，并没有额外拼接头。

::: warning 窗口打开时，连原来的分隔线也不画了
代码先让 `TinyBoard` 画完，拿到的画布里可能已经有一扇您拖到任意位置的记录窗。如果最后才往上加竖线，线就会穿过窗。这里遇到浮窗直接返回，连换版式的提示也一起省掉了，关闭以后再按原来的 `style` 画。要是嫌开关窗时背景变化太大，就得把分隔线挪到画表单和画浮窗之间。
:::

`main.cpp` 里让 `BoardStudy` 接手，仍然用原来的 C++23 工程。

```cpp
#include "study.hpp"

int main(int argc, char** argv) {
    BoardStudy board;
    return tui::run(board, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
```

开头的对照图把按钮下面那几行裁掉了。去掉 `--plain 68 24`，在同样大小的终端里启动程序，这回您还能看到最下面换版式的按键提示。

![TinyBoard 粗线版的完整终端窗口，右栏滑轨、底下的进度条和 Ctrl+L 换版式提示都在](../images/terminal/frames.png)

## 把选区也留下来试试

运行 `./build/tui`，从初始的芯片位置按 Shift+Tab，回到工程名。用 Ctrl+A 选中「温度记录仪」，连按两次 Ctrl+L。现在粗线、细线都没了，那几个字还反着色吗？直接打一个 `A`。如果只剩下这个 `A`，说明刚才那次全选确实还在。打开确认框，再按 Ctrl+L，关窗后应当仍是留白版。

接下来再做前面挪读数的实验。在 `form.hpp` 里找到画「采样频率」的 `c.put`，只把行号 12 改成 10，别动 `track`。重新构建，换到留白版，把鼠标落在频率读数的正下方按一下。那儿现在是第 11 行，离能拖的轨道还差两行。等您比较完，把读数挪回去。

这张表笔者会选留白版。左栏最长的名字也还够不着右栏，拿掉中线，我照样能顺着两组左边缘往下找。要是把型号、封装、频率改成一张要横着读的大表，我倒想先试试每隔几行加一道细线，看看会不会读串行。

可要是窗口窄得连这两栏都塞不下，您去掉第 33 列上的竖线也没用。那一列本来就空着，擦掉它，右栏并不会自己往左挪。等咱们[写动态仪表盘](../08-monitor/index.md)，还会回来看看[只剩三十列时，哪些内容值得留下](../08-monitor/50-narrow.md)。

对照源码：[三个版式的切换](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/study.hpp)、[程序入口](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/main.cpp)。
