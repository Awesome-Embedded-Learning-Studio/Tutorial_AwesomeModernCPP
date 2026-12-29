---
title: "34 · 把文字画在自己的区域里"
chapter: 6
order: 34
description: "把八列宽的标签放进二十四列宽的按钮。点在空白里也能加十，缩窄到只放得下半个汉字时，又该在哪儿停笔？"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["33 · 多加一个按钮，剩余的宽度怎么分？"]
related: ["35 · 用一个字符画出上下两盏灯"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 34 · 把文字画在自己的区域里

您在[上回分好的三栏](./33-flex.md)里点过「加十」右边那一大片空白，明明没点着字，计数居然也加了十。等咱们把「加十」挪到正中间，左边又空出一块地方来，您猜原来写着「加十」的那几格还管用吗？

您要是先在桌面上摆过按钮，大概不会犹豫。按钮有块底色，文字印在正中间，点在文字边上也好，靠近边框也好，都算点了按钮。咱们这个终端程序只画了 `[ 加十 ]`，可鼠标认的地方比这几个字宽得多。今天把字挪到中间去，顺便拿鼠标探探这个按钮到底有多大。

## 给我一块地方，我只管在里面写字

把窗口开到 52 列，布局分给「加十」的矩形是 `{14, 3, 24, 1}`，坐标从 0 开始。两只方括号加两个空格占了 4 列，「加十」按咱们的[列宽表](../02-text/09-width.md)又占了 4 列。总共 8 列，左右各空 `(24 - 8) / 2 = 8` 列，第一只方括号应该画到 `x = 22`。

可笔者不想让按钮自己去算那个 14。哪天这排按钮挪到了窗口右下角，难道还要回到画文字的地方，把所有坐标再算一遍吗？咱们把矩形左上角当作自己的原点，在里面说「第 0 行，往右空 8 列」就行了。这个相对于自己原点量出来的位置，叫**局部坐标**。

在 `~/my-tui` 里新建 `ui/painter.hpp`，让 `Painter` 接过画布和布局分好的矩形。这里目前只需要一种画法，居中写一行字。

```cpp
#pragma once
#include "buttons.hpp"

namespace tui {
struct Painter {
    Canvas& canvas;
    Rect area;
    void centered(int line, std::string_view text, int ink = 0) {
        if (line < 0 || line >= area.h || area.w <= 0) return;
        auto used = width(text);
        int pad = used < static_cast<std::size_t>(area.w) ? (area.w - int(used)) / 2 : 0;
        canvas.put(area.x + pad, area.y + line, text, ink, area.w - pad);
    }
};
}  // namespace tui
```

您把刚才的数代进去，`area.x + pad` 正好是 22，`area.y + line` 是 3。要是您请它写第 1 行呢？这枚按钮总共就一行，从 0 开始数，开头的判断让它直接返回，画布上原来有什么还是什么。

笔者想请您多看一眼 `put` 的最后一个参数。既然分给按钮 24 列，怎么这里只给了 `area.w - pad`，也就是 16 列？因为起笔的地方已经往右走过 8 列了。从 22 到 37，数上两头，正好还剩 16 列。写完这 8 列的标签，右边还空 8 列。要是总共剩下奇数列空白，多出来的一列就留在右边。

## 还剩一列，「十」要不要写一半

把刚才的矩形收窄到 5 列。左方括号和后面的空格占两列，`加` 占两列，只剩一列了。照 `Canvas::put` 的写法，它取到下一个要画的 `十`，一看得有两列才够，就停在这里。后面的空格和右括号也不再画了。至于前面怎么算居中呢？字都放不下了，`pad` 直接取 0，尽量把开头留给您看。

图形界面里把限制绘制范围的做法叫**裁剪**。譬如 [Qt 的 QPainter](https://doc.qt.io/qt-6/qpainter.html#clipping) 可以设置裁剪矩形，还能用一条路径圈出允许绘制的区域。咱们现在只检查行号，再给文字规定还能写几列。终端用字符占格，剩下的空间不够一个宽字，就把整个字留在外面。若要允许按钮里再嵌一个控件，还得把它想画的区域和外层允许画的区域取交集，不能光看它自己有多宽。

::: warning 留心矩形边上原来就有的宽字
这里限制了新写进去的文字。可您要是把矩形的左边界放在了一个已有汉字的第二格上，[画布](../03-canvas/13-cells.md)里的 `erase` 会把那个旧字的两格一起清掉，连左边界外的第一格也会受影响。眼下每个按钮从一开始就在各自的矩形里画，彼此还隔了一列，才不用替邻居收拾半个旧字。
:::

## 怎么左边还多了一只方括号

请在工程根目录新建 `centered_counter.hpp`。咱们借 `FlexCounter::frame` 画好计数、按钮和按键提示，再把按钮那一行重画一遍。

```cpp
#pragma once
#include "flex_counter.hpp"
#include "ui/painter.hpp"

struct CenteredCounter : FlexCounter {
    tui::Canvas frame(tui::Size s) {
        auto c = FlexCounter::frame(s);
        for (auto& b : row.children) {
            auto r = b->box;
            c.put(r.x, r.y, std::string(r.w, ' '));
            tui::Painter{c, r}.centered(0, "[ " + b->label + " ]", b->pressed ? 7 : 0);
        }
        return c;
    }
};
```

您可以临时注释掉写空格的 `c.put` 看看。原来的「加十」从 `x = 14` 开始，到 21 为止。现在从 22 起笔，连原来那个右括号都碰不到，结果这一栏里会并排出现两个「加十」。旁边两枚按钮往右只挪了两格，原来开头的左方括号和一个空格还留在那儿。这事和终端有没有清屏无关，您在同一张画布上就已经画了两次。

让旧版本画一遍，再清掉再画，确实有点绕。如果以后再给标签加上左对齐、右对齐，笔者会回头把 `Counter::frame` 里画按钮的那几行单独拿出来，让调用方选一次画法。眼下保留两个版本，咱们正好可以对照。

把 `main.cpp` 换成：

```cpp
#include "centered_counter.hpp"

int main(int argc, char** argv) {
    CenteredCounter counter;
    return tui::run(counter, argc, argv);
}
```

请保留擦除旧字的那行，再在 `~/my-tui` 里运行：

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 52 8
```

请您对照一下[文字还贴在左边时的画面](./33-flex.md)。现在三个标签都往右挪了，可按钮能点的地方挪了没有？

## 点在第 16 列，亮的怎么是第 23 列

现在把交互终端也调成 52 列、8 行，运行 `./build/tui`。这回请从 1 开始数，笔者在伪终端里按下的是第 4 行第 16 列，也就是程序里的 `(15, 3)`。您看下图，那里连个标点都没有。

![在加十左边的空白处按下，焦点箭头指着区域左端，只有居中的加十标签反色](../images/terminal/centered.png)

按下去，反色的却是从左数第 23 到 30 列的 `[ 加十 ]`。再松手，计数变成了 10。原来鼠标查的还是 `box`，整个 24 列都归这个按钮。`Painter` 只给文字传了反色编号，两侧的空白没变色，连 `▼` 也仍然指在按钮左边界上。您要是觉得这一下点得有些没把握，倒可以试着把整个按钮的底色一起换掉，让人看清自己能点多宽。

按 `z` 清零，再试试 Tab 和回车。按 Q 退出后，运行 `ctest --test-dir build --output-on-failure`，原来检查状态行和文本宽度的两项测试仍能通过。至于今天的裁剪，咱们可以拿两种宽度来比：

```bash
./build/tui --plain 20 8
./build/tui --plain 24 8
```

20 列扣掉边距和间隔，三枚按钮分到 4、8、4 列。24 列时分到 5、10、5 列。左右两枚各多了一列，您能多看到一个汉字吗？再临时给中间那枚按钮换个比 10 列还宽的名字，重新构建，看右边的「清零」有没有被它挤掉。试完把名字改回去。

刚才那半个汉字咱们没法画。不过要是笔者就想让一个格子只亮一半呢？还真有几个[专门画半格的字符](./35-half-block.md)。

::: details 对照参考工程
[局部绘图](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/ui/painter.hpp)、[居中排字的计数器](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/centered_counter.hpp)、[程序入口](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson32.cpp)。
:::
