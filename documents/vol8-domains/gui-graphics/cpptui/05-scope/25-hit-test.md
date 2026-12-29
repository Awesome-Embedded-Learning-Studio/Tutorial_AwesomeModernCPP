---
title: "25 · 点击通道名还是分隔线？"
chapter: 5
order: 25
description: "点在 MOSI 下面的空白里算不算点中了通道？从画波形的坐标反推命中区域，再给分隔线留出一列。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["24 · 高亮移走了，为什么通道还关着？"]
related: ["26 · 拖到一半按 Esc，分隔线回到哪儿？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 25 · 点击通道名还是分隔线？

笔者想请您在[刚画出来的逻辑分析仪](./24-channels.md)上找两个空格。一个紧挨着竖线左边，一个紧挨着竖线右边。挑 MOSI 那一行就行。

![上篇的 TinyScope 终端截图，通道名称到竖线之间留有空白，竖线右边又空出一列才开始画波形](../images/terminal/scope.png)

要是请 `Canvas::at` 把这两格的文字取出来，您拿到的都是 `" "`。现在我想让您点左边那个空格就能关掉 MOSI，点右边的却别关。那您准备到哪里去找这两个空格的区别呢？

## 从画面上找字，还是回去找画字的人

咱们画 MOSI 的时候，明明知道它从哪一行开始，占了多大的一块地方。等 `frame` 画完了，画布里留下了字、宽度和颜色，至于谁往这儿写过字，`Cell` 里可没这个成员。再说那两个空格，可能压根儿就没人往里写过东西。

图形界面里的**命中测试**（hit testing），问的就是给定一个位置，界面上哪个对象应该接到这次操作。网页上也可以用 [`document.elementFromPoint(x, y)`](https://www.w3.org/TR/cssom-view-1/#dom-document-elementfrompoint) 问浏览器，视口里这个点能点到哪个元素。咱们暂时没有互相遮挡的窗口，只需要回到画图时用的布局，倒着算一遍。

[解码鼠标报告](../04-events/21-mouse.md)的时候，`pointer` 已经把终端发来的列号和行号各减过 1 了。下文和 `Canvas::put` 一样，从 0 开始数，左上角是 `(0, 0)`。

拿刚才 48 列的图来看，`divider(size)` 算出来是 17，`│` 画在 `x = 17` 上，波形从 `x = 19` 开始。笔者想让左边整块区域都能点，免得您每次都得对准小小的 `[x]`。于是 `x = 16` 还算通道名，`x = 17` 留给分隔线，`x = 18` 虽然空着，也已经到了波形那边。

横着数完了，竖着呢？

| 通道 | `frame` 在哪一行写名字 | 左栏里哪几行可以点 |
| --- | --- | --- |
| SCK | 1 | 1、2、3 |
| MOSI | 4 | 4、5、6 |
| MISO | 7 | 7、8、9 |
| CS | 10 | 10、11、12 |

譬如您点了 `(16, 6)`。把头顶状态行占掉的 1 行扣掉，还剩 5。每路分了 3 行，5 里面装得下 1 组完整的 3 行，所以落在下标 1 的 MOSI。只要再往下挪一行，`(7 - 1) / 3` 就是 2 了。您看，画的时候用 `1 + i * 3` 找行号，点的时候恰好反过来。

## 鼠标按下去的那一下，顺带把焦点也带过去

请在 `~/my-tui` 新建 [`click.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/click.hpp)。原来的 `Scope` 会画图，也已经会处理空格和方向键了。现在让 `ClickScope` 先看看自己认不认识这个事件，剩下的留给 `Scope::update`。

```cpp
#pragma once
#include "scope.hpp"

struct ClickScope : Scope {
    bool update(const tui::Event& e, tui::Size size) {
        const auto& m = e.mouse;
        if (e.kind == tui::Event::pointer && m.action == tui::Pointer::down && size.cols >= 27 &&
            size.rows >= 14 && m.x < divider(size) && m.y >= 1 && m.y < 13) {
            focus = (m.y - 1) / 3;
            enabled[focus] = !enabled[focus];
            return true;
        }
        return Scope::update(e, size);
    }
};
```

这里有个小决定。比方说您用键盘走到了 SCK，伸手点了一下 MOSI，接着又按空格。您打算让空格操作谁？笔者希望刚才那一下要是点错了，不用再找一次 MOSI，按空格就能开回来。所以先改 `focus`，再动它指着的那一路。

咱们还挑了 `Pointer::down`，按下就切换。您拖着鼠标经过别的行，那几行不会跟着变，松手时也不会再切换一次。代价是手指还没抬起来，操作就已经生效了。往后写[有机会反悔的按钮](../06-widgets/31-capture.md)，咱们再来挑一次，到底在哪个时刻让它生效。

::: warning 窗口小得画不出通道了，还能点吗？
把窗口缩到 26 列，`Scope::frame` 只会画一句放大提示。可 `(5, 4)` 在这样的窗口里照样是个有效坐标。要是少了 `size.cols >= 27 && size.rows >= 14`，您点一下提示下面的空白，再把窗口拉大，MOSI 就莫名其妙地关了。这一版只在这里限制鼠标，交回 `Scope::update` 的方向键和空格仍然能改状态。
:::

您再看一下 `return true`。外面[等输入的循环](../04-events/22-loop.md)拿它决定还要不要往下跑，给画面做重绘标记的是循环里的 `dirty = true`。所以哪怕您点的是一块没反应的空地，程序也可能又画了一帧，只是渲染器比完发现跟上一帧一样，用不着往终端写字。

## 这回拿鼠标试试两个空格

把 `main.cpp` 换成下面几行，让 `tui::run` 用上 `ClickScope`。这份[程序入口](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/examples/lesson24.cpp)在参考工程的 `examples` 目录里。

```cpp
#include "click.hpp"

int main(int argc, char** argv) {
    ClickScope scope;
    return tui::run(scope, argc, argv);
}
```

在工程根目录执行：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

运行 `./build/tui --plain 48 14`，您会发现除去颜色，字和线的位置跟开头一样。要是这张图就能告诉咱们左边的空格可不可以点，也不用写前面那一大段判断了。请把终端调成 48 列、至少 14 行，运行 `./build/tui`。

笔者用伪终端回放时，先按 ↓ 和空格关掉 MOSI，再点 MOSI 的名称区，`[ ]` 变回 `[x]`，上面也回到了 `4/4`。接着点 SCK 左栏紧挨分隔线的那一列，连点两次，波形消失又出现。手指往右挪一列，点在线上，开关不动。再往右进了波形区，也不动。您也可以从 MOSI 的名字往下挪两行，试试表里最后那一行空白。

现在请您按 Q 退出，把 `m.x < divider(size)` 里的 `<` 换成 `<=`，重新构建，再点一下竖线。要是哪一路跟着关了，您就知道多出来的等号把哪一列划给了通道。试完换回 `<`，重新构建。

笔者特意给这条线留了一整列。下一回您把鼠标按在[分隔线上往右拖](./26-splitter.md)，刚一挪，指针就已经不在线上了。要是每次移动都来问一遍「现在还点在线上吗」，这条线怕是一步也走不出去。
