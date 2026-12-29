---
title: "32 · 用 Tab 和回车操作 TinyCounter"
chapter: 6
order: 32
description: "鼠标按下后又移开，下一次回车该交给谁？给按钮排好键盘焦点顺序，再用第三个按钮分辨 Tab 和 Shift+Tab。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["31 · 在加一上按下，在清零上松手"]
related: ["33 · 多加一个按钮，剩余的宽度怎么分？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 32 · 用 Tab 和回车操作 TinyCounter

上回您在[加一上按下，在清零上松手](./31-capture.md)，两个按钮都没有触发。笔者想把这个实验再往后续一个动作。鼠标就搁在「清零」上，别挪它，另一只手敲一下回车。

您觉得计数该加一，还是该清零？

原来的程序当然什么也不干，因为咱们连回车都还没接呢。您先在下面点一下「模拟 Tab」，把小箭头送到「清零」。这时候再从「加一」拖到「清零」，松手以后点「模拟回车」。

<CppTuiCapture inspect />

计数加了一。请您再试一次，拖到一半停下来，看一眼底下那棵控件树。`pressed` 已经变成了 `false`，捕获还在「加一」上。手一松，捕获也没了，可旁边的焦点记号还在。笔者想让键盘接着操作刚才**按下过**的按钮，所以还得给回车留个去处。

## 给下一次回车留个记号

您在 [TinyScope](../05-scope/24-channels.md) 里见过 `>`。高亮移到 MOSI，空格就管 MOSI。现在把这个记号换成一枚 `▼`，指着哪枚按钮，回车就调用谁的 `action()`。

那给每个 `Button` 添个 `bool focused`，和 `pressed` 放在一起，您看怎么样？

这样倒是很好画。可现在我要把焦点从「加一」移到「清零」，除了给后者写个 `true`，还得记得把前者改成 `false`。万一两个都亮着，回车又要找谁？这行按钮里每次只容许一枚拿到键盘焦点，笔者索性给整个计数器留一个下标 `focus`，跟通道列表一样。

还得约好从一个按钮到另一个按钮怎么走。咱们让 Tab 沿 `row.children` 里的顺序往后找，Shift+Tab 倒着找。这里借用了[键盘界面设计里关于焦点顺序的讨论](https://www.w3.org/WAI/ARIA/apg/practices/keyboard-interface/)。不过整个程序眼下就这一行按钮，走到头便绕回来。以后旁边再放个输入框，您要是还让 Tab 永远在这一行里转，键盘用户可就走不出去了。

在 `~/my-tui` 里新建 `tiny_counter.hpp`。上回写的 `click_counter.hpp` 和 `ui/press.hpp` 都留着。

```cpp
#pragma once
#include "click_counter.hpp"

struct TinyCounter : ClickCounter {
    std::size_t focus = 0;

    bool update(const tui::Event& e, tui::Size s) {
        auto n = row.children.size();
        if (e.text == "\t") focus = (focus + 1) % n;
        if (e.text == "\x1b[Z") focus = (focus + n - 1) % n;
        if (e.text == "\r") row.children[focus]->action();
        if (e.kind == tui::Event::pointer && e.mouse.action == tui::Pointer::down) {
            for (std::size_t i = 0; i < n; ++i) {
                if (row.children[i]->box.contains(e.mouse.x, e.mouse.y)) focus = i;
            }
        }
        return ClickCounter::update(e, s);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = Counter::frame(s);
        auto r = row.children[focus]->box;
        c.put(r.x, r.y - 1, "▼", 36, r.w);
        c.put(1, 6, "Tab 选择   Enter 确认");
        return c;
    }
};
```

这里按[解码器](../04-events/20-decoder.md)交过来的字节串认键。`"\t"` 是 Tab，`"\x1b[Z"` 是这套终端配置下的 Shift+Tab，`"\r"` 是回车。反向走那一行，您可以专挑 `focus` 等于 0 的时候代进去算，`(0 + n - 1) % n` 恰好落到最后一枚按钮上。

按下鼠标时，程序先拿每个按钮的矩形去试，找到按中的就把 `focus` 改过去。此时还没有执行它的动作。往下看，为什么还得把这次按下原样交给 `ClickCounter::update`？因为上回记住哪枚按钮在等着松手的 `Press` 也得接到这次按下。您要是在改完 `focus` 后立刻 `return true`，箭头倒是会动，按下和松手却配不成一对了。

眼下两个按钮不重叠，这两处查找到的是同一个按钮。假如把它们叠在一起，`Press` 碰到第一个符合条件的就停了，上面这段循环却会一直找下去，留下最后一个符合条件的下标。到那时最好只做一次命中测试，把同一个结果交给焦点和捕获。谁画在谁上面，也得跟着一起考虑。

::: warning 要给空行一个焦点吗？
这段代码假定 `row.children` 里总有按钮，`focus` 也始终有效。您要是打算动态删除按钮，除了避开 `n` 为 0 的取余，还得管回车取 `children[focus]`、画箭头取 `box` 这两处。最后一个按钮也删掉时，可以显式表示「当前没有焦点」，等有了可用按钮再分配。
:::

## 计数没动，焦点却变了

把 `main.cpp` 里的入口换成 `TinyCounter`：

```cpp
#include "tiny_counter.hpp"

int main(int argc, char** argv) {
    TinyCounter counter;
    return tui::run(counter, argc, argv);
}
```

在工程根目录取一帧初始画面：

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 52 8
```

初始画面里，`▼` 在「加一」上方。它用的是按钮左上角的列号，往上挪一行，正好借用计数和按钮之间那行空白。

运行 `./build/tui`。为了看清楚鼠标有没有改变焦点，咱们先把它放到另一边去。请按 Tab，让 `▼` 移到「清零」，再敲几下 `a`。计数往上涨，箭头可还在「清零」上。因为 `a` 直接调用了「加一」的动作，没经过移动焦点的那几行。

![Tab 后按三次 a，终端里计数已经到了 3，青色的焦点箭头仍在清零上方](../images/terminal/focus.png)

现在试开头的操作。在「加一」上按下，`▼` 挪过来了。按住往右拖，「加一」的反色消失，箭头还在。到了「清零」松手，数字没动。最后敲回车，计数加一。您再按一下 Tab 和回车，才轮到清零。

按 Q 回到命令行，`ctest --test-dir build --output-on-failure` 可以重跑状态行和文本宽度那两项测试。它们都能通过，不过下面这件事您得另外试。

## 要是把 Shift+Tab 也写成向前走呢

您从「加一」出发，往前一步到了「清零」。重开一次，再从「加一」往后退一步，绕回末尾，还是「清零」。好家伙，笔者就算把两个方向写成完全一样，您这么试多少次也看不出来。

不妨在 `main.cpp` 的 `TinyCounter counter;` 后面临时插入一行，给队尾添一枚什么都不干的按钮：

```cpp
counter.row.add({23, 3, 10, 1}, "试试", [] {});
```

重新构建，开到 52 列再运行。现在从「加一」按 Shift+Tab 应该到「试试」，接着按 Tab 回到「加一」，再按 Tab 才到「清零」。要是 Shift+Tab 没有任何反应，您也可以回头查查终端送来的序列是不是这里认的 `"\x1b[Z"`。

第三枚按钮倒是可以留着。等下回[给它换成「加十」](./33-flex.md)，咱们会把添加按钮的地方从 `main.cpp` 挪到计数器里，再把它插到中间。您想想，原来按 `z` 就调用下标 1 的写法，到时候还能清零吗？

对照源码：[`tiny_counter.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/tiny_counter.hpp)、[`examples/lesson30.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson30.cpp)。
