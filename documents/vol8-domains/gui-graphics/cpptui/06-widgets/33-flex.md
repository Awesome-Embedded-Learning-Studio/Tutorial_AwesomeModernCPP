---
title: "33 · 多加一个按钮，剩余的宽度怎么分？"
chapter: 6
order: 33
description: "把加十插到按钮行中间。52 列分得正好，53 列少了一格，54 列又怎样？用同一份矩形安排绘制和鼠标命中。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["32 · 用 Tab 和回车操作 TinyCounter"]
related: ["34 · 把文字画在自己的区域里"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 33 · 多加一个按钮，剩余的宽度怎么分？

把[上回用来试 Tab 方向的第三枚按钮](./32-counter.md)留下来吧。这次给它个正经差事，按一下加十，就放在「加一」和「清零」中间。

笔者有个不大讲理的要求。「加十」明明也就两个字，我想让它占两份地方，左右两个按钮各占一份。哪天觉得不好看，改这几个数就行了，别让笔者再拿着尺子去量「清零」应该放在第几列。

您把下面的窗口调到 52 列。左右各空一列，按钮之间也各空一列，一共拿走 4 列。剩下的 48 列照着 1、2、1 分，正好是 12、24、12。两种算法画出来一模一样。

现在，给窗口加一列。

<CppTuiLayout />

## 那一格归谁？

如果笔者只问「加一」能分到多少，它说 49 的四分之一，12 格。中间那枚呢？一半，24 格。右边也是 12 格。三位各自算得都没毛病，合起来还是 48。咱们刚刚加进去的那一列，谁也没拿着。

把它给最后一枚不就得了吗？当然可以。不过您再调到 54 列，这回中间那枚自己就能多拿一列了。笔者想试个别的办法，免得再写一段代码专门找剩下来的格子。

请您暂时把四列空白拿开，把 49 格首尾排好。笔者从左往右数，第一刀切在四分之一处，落在 12。第二刀切在四分之三处，落在 36。最后当然就切在 49 了。现在您问中间的按钮有多宽？它从 12 起，到 36 为止，左边算进去，右边留给下一位，宽就是 `36 - 12 = 24`。最后一枚得到 `49 - 36 = 13`。

咱们给**分界的位置**取整。中间这道分界，左边拿来当终点，右边拿来当起点，算宽度的时候一减一加正好抵消。只要开头从 0 算起，最后用完全部的份数，三段宽度加起来就恰好等于能用的宽度。

到这儿容易留下一个印象，除不尽的那一格，笔者全塞给了「清零」。您把 55 列加到 56 列试试，这回是谁拿到了多出来的一格？

## 让容器去算，按钮自己知道多少？

做 GUI 的时候，这段替控件安排位置和大小的代码常叫**布局管理器**。咱们这里由一行按钮的容器决定各自占地。按钮拿到一个矩形，至于窗口有多大、隔壁拿了几份，它自己不用问。

在 `~/my-tui/ui/` 里新建 `layout.hpp`。咱们现在只处理恰好三个孩子的这一行。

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

代码里有两个 4，凑巧长得一样。`columns - 4` 扣掉的是两条边距和两个间隔，除法里的 4 才是总份数。您要是像上面那样把中间的权重换成 3，记得把两处分母都改成 5，边距可别跟着改了。`used` 记着排到眼前这个按钮之前，左边已经分了几份。`x` 才是放回了空白以后，按钮在画布上的起点。

::: warning 给它分了位置，未必放得下字
咱们没有给按钮要求最小宽度。把窗口缩得很窄，有的矩形连一个汉字都放不下，甚至可能只有零列。这个例子里的权重只分配可用空间，不能当成所有 GUI 布局的算法。比如 Qt 的布局系统还得参考控件建议的尺寸、最小和最大尺寸以及伸缩策略。<RefLink :id="1" preview="Qt 文档的 Adding Widgets to a Layout 一节列出了分配空间时要考虑的尺寸限制。" />
:::

## 按 z 的时候，怎么多了十？

咱们回到 `Counter` 里翻一下原来清零的代码。`z` 会调用 `row.children[1]->action()`。笔者请您把「加十」放在两枚按钮中间，您现在看看，下标 1 是谁？

这下知道为什么要把安排按钮和处理命令分开了吧。只要有人调整按钮的顺序，拿下标当功能名称的地方就得跟着查一遍。要是准备长期维护，笔者会让清零快捷键和按钮都调用同一个清零函数。为了能回去运行前面那几版，咱们这回把基类留着，在 `FlexCounter` 里先处理 `z`，不再把这个键传下去。请在工程根目录新建 `flex_counter.hpp`：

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

`Row::add` 把孩子加在末尾，所以笔者又把最后两个换了一下。`return true` 告诉事件循环继续运行，`z` 就到这里为止。您也可以暂时拿掉整个 `if`，运行以后按一次 `z`，看看标题里那件怪事是怎么来的。试完请把它放回来。

不过，`layout` 为什么要调两次？刚进程序还没按过一个键，`frame` 就得交出一张画布，这时候等不到 `update`。反过来，假如窗口尺寸变了，读到的那一批输入里还跟着一次点击，下一张画布可能还没来得及画。咱们在 `update` 里就得拿新尺寸找按钮。鼠标和画笔要用的是同一套矩形，这一行只有三个孩子，笔者宁愿再算一次。等哪天布局得递归走完整棵控件树，咱们再考虑记住上回的结果，以及什么变化会让它失效。

## 看看 53 列和 54 列的差别

请把 `main.cpp` 换成下面这几行。上回如果您临时加过一枚「试试」按钮，这里就不再加了。

```cpp
#include "flex_counter.hpp"

int main(int argc, char** argv) {
    FlexCounter counter;
    return tui::run(counter, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 52 8
```

下面是同样尺寸下运行 `./build/tui` 的画面。您能看出来「加十」占的那一栏在哪里结束吗？

![三枚按钮都贴着各自区域的左边画，文字后面留白最多的是加十](../images/terminal/flex.png)

52 列时，从 0 数，「加一」从第 1 列起，「加十」从第 14 列起，「清零」从第 39 列起。可是您改成 `./build/tui --plain 53 8`，除了每行末尾多了一个不大好数的空格，几乎看不出差别。因为多出的那一列分给了「清零」，它的左边没动，文字又是贴左写的。

所以[按下和松手那个小实验](./31-capture.md)还留了几行输出，直接读三个按钮的 `box.w`。在参考工程的 `ch06-widgets` 目录下执行 `g++ -std=c++23 -I. examples/gesture.cpp -o /tmp/tui-gesture`，再运行 `/tmp/tui-gesture`。笔者用 GCC 16.2.1 得到的末三行是：

```text
52 cols: 12 24 12
53 cols: 12 24 13
54 cols: 12 25 13
```

再来算刚才留下的 55 和 56。55 列时留给按钮 51 格，两道分界分别在 12 和 38，三枚宽 12、26、13。56 列时可用 52 格，分界在 13 和 39，宽 13、26、13。这次「加十」和「清零」都往右挪了一格，自己一格也没多拿。原来加宽的是最左边的「加一」。

去掉 `--plain 52 8` 再运行，按几下 Tab 和 Shift+Tab，箭头走的方向终于能分辨了。现在请您在「加十」那几个字右边空出来的地方点一下。明明指着一片空白，计数还是加了十。笔者有点想把字移到中间，再让人看清它到底占了多大一块。咱们去[把文字画在自己的区域里](./34-clipping.md)。

::: details 对照参考工程
[布局函数](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/ui/layout.hpp)、[三枚按钮的计数器](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/flex_counter.hpp)、[程序入口](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson31.cpp)、[读取按钮矩形的实验](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/gesture.cpp)。
:::

<ReferenceCard title="控件能不能再小一点？">
  <ReferenceItem :id="1" author="Qt Project" title="Layout Management" chapter="Adding Widgets to a Layout" url="https://doc.qt.io/qt-6.8/layout.html" />
</ReferenceCard>
