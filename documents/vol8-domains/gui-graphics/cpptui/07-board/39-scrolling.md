---
title: "39 · 列表滚远了，选中的那一行还在吗？"
chapter: 7
order: 39
description: "五颗芯片只露三行。用两次滚轮和一个向下键，推导列表的可见范围、鼠标坐标换算与选中项跟随。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["38 · 选中一个汉字，该替换哪几个字节？"]
related: ["40 · 确认框外的按钮，为什么点不动？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 39 · 列表滚远了，选中的那一行还在吗？

假如您手里有一块 F103C8 的板子，想翻翻型号表，看 TinyBoard 支不支持 F411CE。翻完以后，您希望配置里的目标芯片是什么？

当然还是 F103C8 啊。我又没换板子。

可您在[刚写好的表单](./38-editing.md)上试试看。芯片那一栏只有 `chips[chip]`，想知道还有哪些型号，只能拿上下键挨个换过去。等您看见 F411CE，表单里填的也已经是它了。今天腾三行出来做个能滚动的列表。型号还是五个，刻意少给两行，省得咱们写完了还没地方试滚轮。

## 列表明明有三行，怎么一行都没选中？

刚打开表单时，列表里依次是 F103C8、F103RB、F407VE，第一行前面有个 `>`。笔者把鼠标放到列表上，往下滚了两格。您找找那个 `>`，再看看列表底下写着什么。

![列表滚到底，三行显示 F407VE、F407ZG 和 F411CE，没有选中标记，底下仍然写着已选 F103C8](../images/terminal/scroll.png)

三行的位置全占满了，那个 `>` 呢？它还跟着 F103C8，只不过咱们已经把这一行滚到上面去了。

GUI 里把显示内容的这一小块区域叫作**视口**（viewport）。型号表有五行，视口高三行，滚动时变的是视口从哪儿开始看。给第一项的下标起名叫 `top`，原来的 `chip` 仍记着工程选了哪颗芯片。就算 `>` 离开了视口，下面那句「已选」也能直接问 `chip`。笔者愿意为它多花一行，免得您滚到下面，还要再翻回去核对。

`focus` 呢？它记的是键盘交给哪个控件。焦点在[工程名](./38-editing.md)里时，您可以把鼠标挪到列表上滚一滚，回头接着打字。只要没有点下去，键盘还归编辑框。把鼠标指着哪儿、正在改哪儿、工程选了什么分别看，就容易决定这次该动哪个数了。

## 同一个位置，刚才还写着 F103C8

五项的下标从 0 到 4，一次要画 `top`、`top + 1` 和 `top + 2`，所以最下面一屏只能从 2 开始。每收到一次向下的滚轮报告，`top` 加一，到了 2 就停。向上同理，到 0 为止。

现在滚到底，鼠标点第一行。画布行号是 8，跟滚动前一模一样。您要是直接拿 `8 - 8` 当下标，选中的就又是 F103C8 了。得先减去视口在画布上的起点 8，得到视口内的第 0 行，再加上 `top` 的 2，才找到眼前的 F407VE。

这事倒过来就是绘制。若型号表里有一项的下标为 `j`，只要它在 `[top, top + 3)` 内，就画在 `8 + j - top` 这一行。您可以拿同一项代进去再算回来，画在哪儿，点那里就得找得回它。以后给列表上方再加个搜索框，别忘了这两处的 8 都要跟着挪。

## 往下按了一次，列表反而往上滚了

再来个有点别扭的操作。您没点 F407VE，选中项还在最初的 F103C8，焦点也在列表。滚到底以后，按一次向下键。

方向键应该从您选中的那一项接着走，所以 `chip` 从 0 变成 1，该轮到 F103RB 了。但屏幕上是下标 2、3、4。笔者要是只改 `chip`，您看不见新的 `>`。要是每次都让新选中的型号占第一行，那就算它原来好好地待在第二行，整个列表也得跟着挪。

能不能只在看不见时滚一下，刚好把它露出来就停？Qt 的列表视图给这种请求起了个很直白的名字，叫 [EnsureVisible](https://doc.qt.io/qt-6/qabstractitemview.html#ScrollHint-enum)。咱们手里全是等高的行，倒过来算就好。要露出 `chip`，视口第一行不能超过它，最后一行又得够得着它：

```text
top <= chip <= top + capacity - 1
chip - capacity + 1 <= top <= chip
```

把 `chip = 1` 和 `capacity = 3` 放进第二行，满足可见要求的 `top` 是 −1 到 1。旧值 2 太大，往回挪到最近的 1 就够了。所以您按的是向下键，视口却从 2 往上回到了 1。接着再按向下键，选中 F407VE，它已经在视口里，这回列表就不必动了。

## 把纸上的三行放回 TinyBoard

在 `~/my-tui` 里新建 `list_form.hpp`。前面算了两种范围，正好可以在代码里找找两次 [C++17 引入的 `std::clamp`](https://en.cppreference.com/w/cpp/algorithm/clamp.html) 各用的是哪一组上下限。工程继续用 C++23。

```cpp
#pragma once
#include "edit_form.hpp"

struct ListForm : EditForm {
    static constexpr int capacity = 3;
    int top = 0;

    bool update(const tui::Event& e, tui::Size s) {
        using namespace tui;
        auto m = e.mouse;
        if (fits(s) && e.kind == Event::pointer && Rect{2, 8, 14, capacity}.contains(m.x, m.y)) {
            int step = (m.action == Pointer::wheel_down) - (m.action == Pointer::wheel_up);
            if (step != 0) {
                top = std::clamp(top + step, 0, int(chips.size()) - capacity);
                return true;
            }
            if (m.action == Pointer::down) {
                focus = device;
                chip = top + m.y - 8;
                return true;
            }
        }
        bool keep = EditForm::update(e, s);
        if (focus == device && (e.text == "\x1b[A" || e.text == "\x1b[B")) {
            top = std::clamp(top, chip - capacity + 1, chip);
        }
        return keep;
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = EditForm::frame(s);
        if (!fits(s)) return c;
        for (int i = 0; i < capacity; ++i) {
            auto label = (chip == top + i ? "> " : "  ") + chips[top + i];
            c.put(2, 8 + i, label, focus == device && chip == top + i ? 7 : 0);
        }
        c.put(2, 12, "已选 " + chips[chip]);
        return c;
    }
};
```

`Rect{2, 8, 14, capacity}` 把列表的命中范围放得比型号本身宽，点在字右边的空白处也能选这一行。鼠标滚轮只动 `top`，按下才把焦点和选中项一起换掉。方向键的处理已经写在 `Form` 里了，所以要等 `EditForm::update` 返回，拿到改过的 `chip`，再去算第二个范围。把这两句调个顺序试试看，列表就会慢一回才想起来让您看到新选项。

刚才的范围里明明有个 −1，`top` 会不会跑到负数去？初值是 0，滚轮只准它在 0 到 2 里走。方向键若让它变小，最小也只会退到 `chip`，而 `chip` 至少是 0。若让它变大，最多只会增到 `chip - 2`，这五个型号里最大也就是 2。原来合法的起点经过这一步仍合法。

::: warning 把型号表缩成两项试试？先别直接运行
这段代码约好至少有三项。只剩两项时，滚轮计算出的上限会是 −1，比下限 0 还小，不满足 `std::clamp` 的要求，绘制也还会去读第三项。真要做可筛选的列表，非空时让可见行数取容量和项数中较小的一个，点击范围也跟着缩。空表还得单独画，因为此时连 `chips[chip]` 都没有了。
:::

用下面几行替换 `main.cpp`，保留原先的构建配置。

```cpp
#include "list_form.hpp"

int main(int argc, char** argv) {
    ListForm form;
    return tui::run(form, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
./build/tui
```

纯文本输出左边还能看到 `> F103C8`。进入交互后，把鼠标放在型号上，向下滚到开头截图里的位置，再按一次向下键。这里把用 Linux 伪终端回放的两次操作放在一起比较，每次都从初始状态重新开始：

| 操作 | 从上到下看见的型号 | 「已选」一行 |
| --- | --- | --- |
| 向下滚两格 | F407VE、F407ZG、F411CE | F103C8 |
| 接着按 ↓ | F103RB、F407VE、F407ZG | F103RB |
| 重新启动，向下滚两格，点第一行 | F407VE、F407ZG、F411CE | F407VE |
| 接着按 ↓ | F407VE、F407ZG、F411CE | F407ZG |

再按 Tab 把焦点移到 USART，您还能在列表里看到 `>`，反色却跟着焦点去了右栏。想单独验证键盘跟随的作用，可以临时去掉最后那句限制 `top` 的代码，重新构建，重复表格前两步。等「已选」变成了 F103RB、屏幕上却找不到它，再把那一句恢复。请留下滚轮分支里的范围检查。

有意思的是，咱们自己一路写下来的工程，到这里还只给 CTest 登记过 `status.line` 和 `text.width`。当时跑出来的汇总是：

```console
$ ctest --test-dir build --output-on-failure
100% tests passed out of 2
```

就算您故意拿掉了键盘跟随，检查状态行和文字宽度的这两项测试也没问列表要过一次 `top`。仓库的参考工程还另有预览和键盘测试，数量会不同。后面写[操作回放测试](../09-integration/53-replay.md)时，表格里的两次按键正好可以用上。

接下来让底下的预览按钮弹出一个[确认框](./40-modal.md)。刚才还可以一边改名字一边滚列表，等您确认配置的时候，鼠标留在列表上，还能滚吗？

对照源码：[三行视口](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/list_form.hpp)、[程序入口](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/examples/lesson37.cpp)。
