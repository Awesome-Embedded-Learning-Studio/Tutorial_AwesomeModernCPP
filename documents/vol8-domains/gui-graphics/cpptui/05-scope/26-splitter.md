---
title: "26 · 拖到一半按 Esc，分隔线回到哪儿？"
chapter: 5
order: 26
description: "把分隔线拖过波形，比较松手前后按 Esc 的区别。缩窄窗口再放大，看看为什么还得记住画面上已经看不到的原位置。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["25 · 点击通道名还是分隔线？"]
related: ["27 · 给 TinyScope 换一套配色"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 26 · 拖到一半按 Esc，分隔线回到哪儿？

您把下面这条分隔线往左拖一拖，给波形多腾几列地方。等指针到了写着通道名的那一边，留意一下，您拖过的那几路有没有跟着关掉？

<CppTuiScope />

上回咱们[判断点中了谁](./25-hit-test.md)，鼠标只要落在线的左边，行号又对，就能找到对应的开关。现在鼠标从分隔线上跑进了左栏，反倒该让分隔线跟着走。可要是您从左栏按下，一路划过分隔线，笔者又不希望这条线突然跟着您跑了。

光知道指针现在在哪儿，已经分不出这两种操作了。得回头看看它是从哪儿按下去的。

## 真要把鼠标按下去的坐标记下来吗

咱们现在只有一条分隔线。要是按下时正好点中它，就让它一直收到后面的移动和松手，哪怕指针早就跑到了别处。图形界面里把这件事叫**鼠标捕获**。浏览器也提供了[指针捕获接口](https://developer.mozilla.org/en-US/docs/Web/API/Element/setPointerCapture)，可以指定后续的指针事件发给哪个元素。眼下这套终端程序只负责分配自己收到的事件，没法要求终端把窗口外的一举一动也告诉它。

看起来只要一个 `bool dragging` 就够了。偏偏笔者还想给您一个反悔的机会。您从左往右拖了好几格，发现剩下的波形有点挤，按 Esc，程序得把刚才那几格还给波形。要是每次移动都把新位置写进 `split`，等 Esc 来了，谁还记得旧的 `split` 是多少？

那就保存一份吧。可我想请您想仔细一点，存的是按下那一刻**鼠标的列号**，还是 `split` 原来的值？

## 屏幕上明明只有一条线，怎么会有两个位置

请翻回 `scope.hpp` 看看，画线时用的是 `divider(size)`。波形从分隔线往右两列开始，`wave` 至少要 16 列才能画下 16 个半拍，所以分隔线最靠右只能到 `size.cols - 18`。左栏至少要留 9 列。下面的列号都从 0 开始数。

假设您在 48 列的窗口里把线拖到了 `x = 24`，松手。现在把窗口缩到 36 列，右边最多只让您放到 `36 - 18 = 18`。`divider` 只管算出这回能画在哪儿，`split` 里还留着您挑的 24。

您就在这时按住 `x = 18` 的分隔线，往左拖两格，按 Esc 取消。只看眼下的窗口，不管是恢复 18 还是恢复 24，线都只能画在 18。等您把窗口拉回 48 列，区别才出来了。要是记的是鼠标按下时的列号，线就永远留在 18 了。

笔者希望取消这次拖动，连原来挑好的宽度也能找回来。这样一来，连 `dragging` 都可以省了。咱们约好 `start` 里有原来的 `split`，就说明还在拖，空着的时候才去找谁能开始下一次拖动。这里用的是 C++17 就有的 [`std::optional` 的有值判断](https://en.cppreference.com/w/cpp/utility/optional/operator_bool.html)，咱们的工程用 C++23。

## 按下只找一次，松手再算一次

请回到 `~/my-tui`，给以后还要用的界面部件建个目录：

```bash
mkdir -p ui
```

在里面新建 `ui/splitter.hpp`。这里从 `ui` 里往上走一级，才能找到上回写的 `click.hpp`。

```cpp
#pragma once
#include "../click.hpp"

struct DragScope : ClickScope {
    std::optional<int> start;

    bool update(const tui::Event& e, tui::Size size) {
        if (e.kind == tui::Event::resize || e.text == "\x1b") {
            if (start) split = *start;
            start.reset();
            return true;
        }
        if (size.cols >= 27 && size.rows >= 14) {
            if (e.text == "\x1b[D" || e.text == "\x1b[C") {
                split = divider(size) + (e.text == "\x1b[D" ? -1 : 1);
                split = divider(size);
            }
            if (e.kind == tui::Event::pointer) {
                auto m = e.mouse;
                if (m.action == tui::Pointer::down && m.x == divider(size) && m.y >= 1 && m.y < 13)
                    start = split;
                if (start) {
                    split = std::clamp(m.x, 9, size.cols - 18);
                    if (m.action == tui::Pointer::up) start.reset();
                    return true;
                }
            }
        }
        return ClickScope::update(e, size);
    }
};
```

您从 `start = split` 往下读。线画在哪儿，用 `m.x == divider(size)` 去找，只有按下的那一下需要找。紧跟着的 `if (start)` 连这一次按下也会进去，之后只要还在拖，程序就拿收到的横坐标更新位置。拿上面的例子来说，`start` 保存的是 24，按下那一下 `split` 就已经变成了 18。

松手的消息里也带着坐标。谁能保证最后一次移动报告的位置恰好就是松手的位置呢？所以代码先用 [`std::clamp`](https://en.cppreference.com/w/cpp/algorithm/clamp.html) 把这一次的横坐标限制在允许的范围内，写好 `split`，再把 `start` 清掉。到了这里，按 Esc 已经没什么可恢复的了。

倘若您还没松手，程序就收到了单独的 Esc，最上面的分支会把 `*start` 写回去。窗口在拖动中改变尺寸，笔者也按取消处理。即使新尺寸小得只能画一句提示，取消的分支也能执行，因为它排在尺寸判断前面。

::: warning 这段捕获能收到哪些消息？
`if (start)` 放在指针分支里，拖动期间连滚轮报告也会按它带来的 `m.x` 改位置。如果您想让滚轮和拖动互不影响，可以在更新位置前排除 `wheel_up` 和 `wheel_down`。至于键盘，捕获期间上下键和空格仍然能交给 `ClickScope`。Esc 只撤销这条线的移动，不会把您关掉的通道也开回来。
:::

## 左右键为什么要问两遍 divider

不方便用鼠标的时候，您还能按 ← 和 →。假如窗口已经缩到了 36 列，您看到线在 18，按一下 ←，线理应到 17。可从 `split` 里那个 24 开始减，减完还是 23，画出来照样在 18。您得连按好几下才能看见它动！

这就是第一句先取 `divider(size)` 的缘故。从眼前的位置走一步，第二句再问一遍 `divider`，把走过头的那一步收回边界里。因为这是您主动选的新位置，`split` 也跟着改了。

让主程序用上这个版本，请把工程根目录的 `main.cpp` 换成：

```cpp
#include "ui/splitter.hpp"

int main(int argc, char** argv) {
    DragScope scope;
    return tui::run(scope, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

用 `./build/tui --plain 48 14` 取一帧，线的初始位置还是 `x = 17`，也就是从左往右数第 18 列。

接下来运行 `./build/tui`。笔者在 48 列、14 行的伪终端里，从左数第 18 列按住，拖到第 25 列松手。再按 Esc，线没动。第二次从第 25 列往回拖到第 21 列，按住不放，敲 Esc，线回到了第 25 列。再点一下通道名，开关照常能用。

![第一次拖动松手后的终端截图，分隔线已从第 18 列移到第 25 列，四路波形挤到了右边](../images/terminal/split.png)

您还可以接着做刚才纸上推过的实验，趁线还在第 25 列，把窗口缩到 36 列。拖一下，按 Esc，松手，最后拉回 48 列。若想看看存错原位的后果，退出程序，把 `start = split` 暂时改成 `start = m.x`，重新构建，从头做一遍。试完请恢复原来的写法。

反过来，要是您嫌一列的线不好抓呢？把 `m.x == divider(size)` 临时改成 `m.x >= divider(size)`，您就能从波形中间抓到它了。不过手指还没动，线已经跳到了按下的地方。桌面上的 [Qt 分隔条](https://doc.qt.io/qt-6/qsplitter.html#handleWidth-prop) 在手柄特别窄的时候会把可抓取的范围往两侧扩一点。咱们要学它，还可以把按下位置到线的那点距离也记住，拖动时扣掉，免得一按就跳。先保留 `==` 这一版，接下来咱们给[通道名和波形一起换颜色](./27-themes.md)。

对照源码：[`ui/splitter.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/ui/splitter.hpp)、[`examples/lesson25.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/examples/lesson25.cpp)。
