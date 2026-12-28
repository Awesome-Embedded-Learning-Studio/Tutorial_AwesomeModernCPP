---
title: "多加一个按钮，剩余的宽度怎么分？"
chapter: 6
order: 31
description: "CppTUI 第 31 课：把加十插进按钮行，剩余宽度按份数分成弹性三栏，纸上算清余数落到哪一枚"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["用 Tab 和回车操作 TinyCounter"]
related: ["把文字画在自己的区域里"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 多加一个按钮，剩余的宽度怎么分？

[用 Tab 和回车操作 TinyCounter](30-counter.md)那一课咱们留了个话头：当时咱们在画面上只摆了加一和清零两枚按钮，Tab 前进和 Shift+Tab 后退落的是同一处焦点，您从画面上看不出它往哪边走。所以咱们这次把加十插到按钮行中间，凑够了三枚按钮，再顺手把第 28 课摆按钮时写死的坐标换成弹性分栏，扣掉固定开销之后剩下来的宽度就按份数来分。工程还是咱们熟悉的 `~/my-tui`，咱们继续在它上面改。

## 新建 ui/layout.hpp

上一课的 `tiny_counter.hpp` 和 `ui/` 里已有的文件咱们一个字不动，您在 `ui/` 目录下新建 `layout.hpp`，全文是下面的内容：

```cpp
#pragma once
#include "buttons.hpp"

namespace tui {
inline void layout(Row& row, int columns) {
    constexpr int weights[] = {1, 2, 1};
    const int available = std::max(0, columns - 4);
    int used = 0, x = 1;
    for (int i = 0; i < 3; ++i) {
        int width = available * (used + weights[i]) / 4 - available * used / 4;
        row.children.at(i)->box = {x, 3, width, 1};
        used += weights[i];
        x += width + 1;
    }
}
}  // namespace tui
```

固定开销占了多少列，咱们在纸上过一遍再说。左边咱们留 1 列边距，右边也留了 1 列，三枚按钮之间还各隔了 1 列，两道间隔加上两边的边距，一共占了 4 列。52 列的窗口扣掉这 4 列，剩下的 48 列拿来分，份数表 `weights` 写的是 1、2、1，合起来的总份数是 4。咱们拿 48 除以 4，加一得到的是 12 列，加十得到的是 24 列，清零得到的是 12 列。

分宽度的那行公式看着绕，其实是个累计的小机关。要是咱们直接写成 `available * weights[i] / 4`，每一枚拿自己的份额去向下取整，余数就悄悄丢了。咱们现在的写法是拿累计份数算出这一枚的右边界，再减去上一枚的右边界，差值就是这一枚的宽，三枚的宽加起来永远正好等于 `available`，一格都没有多的。代价是读的人得多想一步，您要改动这一行之前，建议您自己也拿份数代进去推一遍。

窗口不止 52 列宽怎么办？笔者拿 53 列算给您看：这时的 `available` 是 49。第一枚拿 `49 * 1 / 4` 得了 12，累计份数也到了 1。第二枚拿 `49 * 3 / 4` 得了 36，减去 12 剩下的 24，累计份数到了 3。第三枚拿 `49 * 4 / 4` 得了 49，减去 36 剩下的 13 全归了清零。多出来的那一列就落在清零头上。余数最后落在谁的头上，其实是个选择，现在的公式把它给了靠后的按钮，换成别的累计顺序它就会挪去别处，您可以拿 50、51、53 列各跑一把，拿画面上的格线数一数就验证了。

## 新建 flex_counter.hpp

咱们在工程根目录新建 `flex_counter.hpp`，全文是下面的内容：

```cpp
#pragma once
#include "tiny_counter.hpp"
#include "ui/layout.hpp"

struct FlexCounter : TinyCounter {
    FlexCounter() {
        row.add({}, "加十", [this] { value += 10; });
        std::swap(row.children[1], row.children[2]);
    }
    bool update(const tui::Event& e, tui::Size s) {
        tui::layout(row, s.cols);
        if (e.text == "z") {
            value = 0;
            return true;
        }
        return TinyCounter::update(e, s);
    }
    tui::Canvas frame(tui::Size s) {
        tui::layout(row, s.cols);
        return TinyCounter::frame(s);
    }
};
```

构造函数里的那两行代码，因果是这样的：继承链最底层的 `Counter`（第 28 课的计数器基类）已经把加一和清零摆进了按钮行，而 `Row::add` 只能往尾部接，所以加十接进去时排在了下标 2，咱们接完立刻把下标 1 和 2 换过来，顺序就成了加一、加十、清零。代价是构造过程里按钮的顺序动过一次，读代码的人得停下来认一下这行 `swap` 在干什么，您要是想免掉这一眼，就得连 `Counter` 的构造一起重写，两头都是有得有失的。

`z` 的分支也得跟着改，原因藏在 `Counter` 的源码里：`Counter::update` 处理 `z` 时调的是 `row.children[1]->action()`，下标 1 是写死的。插入了加十再换位之后，下标 1 就已经是加十了，`z` 要是照旧漏下去的话，清零键就成了加十键。所以咱们在 `FlexCounter` 里抢在事件往下传之前把它接住，清零的活自己干，返回的 `true` 让这次调用到此为止，直接基类 `TinyCounter` 见不到 `z` 的影子。所以 `Counter` 依赖的那个下标，派生类动了顺序，就得有人替它把它守住了。

`update` 和 `frame` 里各调了一遍 `tui::layout`，因为按钮的 `box` 依赖窗口宽度，而鼠标命中、Tab 的标记、绘制全都读它，窗口一改宽窄它就过期了。咱们干脆每次都重算一遍，因为 `layout` 是没有状态的，算它的成本只是几次乘法加法，换来的是谁都不必惦记布局是不是脏了。另外还有一处顺带的改动：`layout` 要写 `box`，`frame` 里调了它就不再能标 `const`，这一点和上一课的签名不同，剩下的把关交给编译器。

## 替换 main.cpp

入口这边咱们把 `TinyCounter` 换成 `FlexCounter`，整份文件都替换成下面的几行：

```cpp
#include "flex_counter.hpp"

int main(int argc, char** argv) {
    FlexCounter counter;
    return tui::run(counter, argc, argv);
}
```

## 编译跑一把

咱们在 `~/my-tui` 里照旧三步：

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 52 8
```

咱们看到的输出是（`--plain` 之下那些移动光标、设颜色的控制字节不会以普通文本出现，行尾用来补齐整行的空格也略去了）：

```text
 计数  0
 ▼
 [ 加一 ]     [ 加十 ]                 [ 清零 ]

 a 加一   z 清零   Q 退出
 Tab 选择   Enter 确认
```

咱们对着纸面算过的结果核一下画面：加一从第 1 列起占了 12 列，第 13 列是留给间隔的，加十从第 14 列起占了 24 列，第 38 列是留给间隔的，清零从第 39 列起占了 12 列，画面上三枚的宽正是 12、24、12。构建目录里咱们接着跑 `ctest --test-dir build --output-on-failure`，通道与文本宽度的两条旧测试照常通过，这一课没碰它们验的东西。

看完了静态画面，真正的正戏是跑 `./build/tui`。现在有三枚按钮了，您按几下 Tab，看 ▼ 是依次挪过加一、加十、清零的，Shift+Tab 从清零往回走的路线是路过加十、再回到加一，前进和后退在画面上的差异，请您自己下判断。回车触发的就是当前那枚按钮，按 `z` 清零的时候留个心眼：要是漏掉了那个拦截分支，按下去的 `z` 会变成加十，您想知道是不是这样，把拦截的那几行注释掉再编译一把，答案就见分晓了，试完了记得改回来。

请您把 `weights` 改成 1、2、1。先从总宽度里扣掉边距和间隔占的 4 列，算出中间按钮应当分到多少列，再用画面核对。把窗口加宽一列，余下的那一列分给了谁？

本课源码：[`flex_counter.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/flex_counter.hpp)、[`examples/lesson31.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson31.cpp)、[`ui/layout.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/ui/layout.hpp)。
