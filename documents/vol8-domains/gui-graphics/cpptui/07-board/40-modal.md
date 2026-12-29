---
title: "40 · 确认框外的按钮，为什么点不动？"
chapter: 7
order: 40
description: "在同一张 TinyBoard 表单上打开确认框和记录窗，对比窗内、窗外的一次点击怎样经过浮窗到达列表。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["39 · 列表滚远了，选中的那一行还在吗？"]
related: ["41 · 移动和缩放窗口时，谁处理 Esc？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 40 · 确认框外的按钮，为什么点不动？

咱们上回给[型号列表](./39-scrolling.md)留了 14 列，从第 2 列一直到第 15 列。今天笔者想往表单上面盖一扇窗，特意把它的左边放在第 18 列。您看，连列表右边的空白都没挨着。

下面已经打开了「确认配置」。请您点左边的 F407VE，再点底下的「记录」。要是两处都没动静，先别关窗，把演示上方的「限制底层输入」取消，再点一次 F407VE。留意一下，确认框里写的型号，跟底下的「已选」还对得上吗？

<CppTuiWindows />

在演示上方切到「记录窗」，点另一个型号。这一回，窗关了，芯片也换了。您可只按了一次鼠标呀。

上方的切换按钮是笔者给您准备的实验开关。真正写进终端的程序只有表单底下的两个按钮，平时可不能让用户自己把确认框的限制关掉。

## 既然已经画在前面了，为什么还得拦一下？

想想 `Canvas` 里有什么。假如在 USART 那一行覆盖几个空格，下次把这一帧交给渲染器，串口的字就看不见了。可您用鼠标去点，收到的照样是一次按下和一对坐标。画布没给这个空格留个字段说「我属于确认框」，更不可能告诉程序第 2 列那个跟它隔老远的芯片还能不能换。

GUI 里把同一个位置上谁盖着谁的顺序叫作**层叠顺序**，英文里常见 `z-order`。咱们只有两层，画的时候从后往前，先画底下的表单，再加浮窗。分发点击的时候倒过来，先问最上面的窗。假如点在记录窗的空白处，光凭「这块儿没有按钮」就继续往下找，底下要是恰好有个滑块，您点的是空白，采样率却变了。

可这还解释不了左边那颗 F407VE。您点的地方从来就没被遮住过。

预览有个要求，您正在确认哪一份配置，按下回车就得应用哪一份。笔者选择先让表单等一等，等您确认或取消了再接着改。一个对话框打开以后，暂时不许您操作它背后的界面，这种交互叫作**模态**（modal）。记录窗只供查看，翻开记录时仍然可以回到表单继续工作，不必先答应它什么。

## 一下鼠标能不能办两件事

回到 `~/my-tui`，在 `list_form.hpp` 旁边新建 `dialogs.hpp`。这里有个省事的决定，任一时刻只开一扇窗。用 `layer` 在没开窗、确认、记录之间选一个，省得再处理两扇窗叠起来的顺序。`settings()` 把表单当前的内容排成一行，界面写的是 USART，这行摘要里串口简写为 UART。

```cpp
#pragma once
#include "list_form.hpp"

struct Dialogs : ListForm {
    enum Layer { none, confirm, history } layer = none;
    tui::Rect window{18, 5, 36, 8};
    bool accepted = false;
    std::string pending, saved = "暂无记录";

    std::string settings() const {
        return std::format("{} {} {}Hz {}{}", name, chips[chip], rate.value + 1,
                           uart ? "UART " : "", spi ? "SPI" : "");
    }
```

接下来这段 `update`，请您从中间的 `layer == history` 那儿读起，看看在窗外按下以后，还差没差一句 `return`。

```cpp
    bool update(const tui::Event& e, tui::Size s) {
        using namespace tui;
        accepted = false;
        if (e.kind == Event::resize) {
            layer = none;
            return ListForm::update(e, s);
        }
        if (!fits(s)) return ListForm::update(e, s);
        auto m = e.mouse;
        bool press = e.kind == Event::pointer && m.action == Pointer::down;
        if (layer != none && e.text == "\x1b") {
            layer = none;
            return true;
        }
        if (layer == confirm) {
            if (e.text == "\r") {
                accepted = true;
                layer = none;
            }
            return true;
        }
        if (layer == history && e.kind == Event::pointer) {
            if (window.contains(m.x, m.y)) return true;
            if (press) layer = none;
        }
        if (press && Rect{2, 17, 6, 1}.contains(m.x, m.y)) focus = preview;
        if (press && Rect{16, 17, 6, 1}.contains(m.x, m.y)) focus = records;
        bool button = press && m.y == 17 && ((m.x >= 2 && m.x < 8) || (m.x >= 16 && m.x < 22));
        if ((button || e.text == "\r") && (focus == preview || focus == records)) {
            layer = focus == preview ? confirm : history;
            if (layer == confirm) pending = settings();
            return true;
        }
        return ListForm::update(e, s);
    }
```

记录窗开着，在初始列表的 F407VE 上按下，鼠标可以在 `(4, 10)`。`window.contains` 查到点在窗外，于是 `layer` 改成 `none`。笔者故意没在这里返回。往下走，鼠标又不在第 17 行，跟两个按钮都无关，末尾的 `ListForm::update` 就拿到了同一个按下事件。它算出 `0 + 10 - 8 = 2`，所以选中项换成 F407VE。

要是您更喜欢第一次只关窗，第二次才选中，在 `if (press)` 的大括号里关完窗就返回即可。笔者在这张表上喜欢少点一下。但假如窗外紧贴着一个「删除记录」，您关窗的手稍微偏一点，后果就不只是换个型号了。**点在窗外怎么处理，是这扇窗自己的设计选择。** 比如现在鼠标在窗外滚动，`press` 为假，列表照样能滚，记录窗也不用关。

再回头看 `confirm`。回车把 `accepted` 设为真，随后关窗。即使您按的是普通字母、Tab，或者在列表上滚动，它也会执行外面那句 `return true`。这里 `true` 的意思是请事件循环继续运行。表单没收到消息，靠的是函数在调用 `ListForm::update` 之前就已经返回了。

::: warning 只挡住鼠标还不够
如果只检查指针坐标，您照样可以按 Tab 走到背后的芯片列表，按方向键换型号。可以对照 [W3C 的模态对话框说明](https://www.w3.org/WAI/ARIA/apg/patterns/dialog-modal/)，有多个控件的对话框要把键盘焦点移进窗内，Tab 在里面走，关闭后还要考虑焦点回哪儿。TinyBoard 这扇确认框只收 Enter 和 Esc，没有内部的焦点顺序，底下的 `focus` 留在预览按钮上。网页演示只模拟程序内的分发，不会把您的浏览器焦点困在文章里。
:::

Esc 在两扇窗前面统一处理，一次只关窗。终端尺寸变了还要通知底下的编辑框和滑块结束拖动，所以关窗以后继续调用 `ListForm::update`。至于 Ctrl+C，外面的[事件循环](../04-events/22-loop.md)在把按键交给表单之前就已经处理了。

## 窗里什么都没写的地方也得画

把下面一段接在 `update` 后面。您可以暂时略过那行写空格的循环，等运行起来再把它放回去。

```cpp
    tui::Canvas frame(tui::Size s) const {
        auto c = ListForm::frame(s);
        if (!fits(s) || layer == none) return c;
        auto [x, y, w, h] = window;
        for (int i = 0; i < h; ++i) c.put(x, y + i, std::string(w, ' '));
        c.put(x, y, layer == confirm ? "确认配置" : "查看记录", 7);
        c.put(x + 1, y + 2, layer == confirm ? pending : saved, 0, w - 2);
        c.put(x + 1, y + h - 2, layer == confirm ? "Enter 应用  Esc 取消" : "Esc 关闭", 0, w - 2);
        c.put(x + w - 1, y + h - 1, "+");
        return c;
    }
};
```

在 68 列宽的终端里，USART 那个 `[x]` 从第 36 列起，行号是 8，正好落在窗的肚子里。您要是不先铺一层空格，标题在第 5 行，摘要在第 7 行，提示在第 11 行，谁也没改过第 8 行。看起来就好像 USART 成了对话框里一个能勾选的选项。把循环恢复，它才会消失。关窗时倒不用存一份原画面再贴回去，下次 `ListForm::frame` 自己就会把它画回来。

`w - 2` 给左右各留一列，初始窗口能显示 34 列摘要。工程名长了，摘要的尾巴可能显示不完，`pending` 里仍有完整的文本。真要拿这个确认框决定是否往设备写配置，笔者宁愿让摘要换行，也不愿意让您看不见后面的外设选项就按回车。

将 `main.cpp` 改为：

```cpp
#include "dialogs.hpp"

int main(int argc, char** argv) {
    Dialogs form;
    return tui::run(form, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
./build/tui
```

进入交互，点左下方的「预览」，或从初始的芯片位置按四次 Tab，再按回车。下面这扇窗宽 36 列、高 8 行，左上角是「确认配置」，右下角有个 `+`。

![确认框盖住了右侧部分设置，左边的工程名和芯片列表仍然看得见，窗内提示 Enter 应用、Esc 取消](../images/terminal/modal.png)

点窗外工程名，按一个 `A`，再按 Esc，名字应该没变。换成「记录」再点那个位置，这次窗关了，`A` 能写进名字。您也可以把 `if (layer == confirm)` 那一整段临时注释掉，重新构建，重复开头的实验。试完请恢复它。

您也许还发现了两处奇怪的地方。确认后再打开记录，写的仍是「暂无记录」。目前 `accepted` 只把您的决定带出这次调用，等[写进度条](./42-snapshot.md)时才有人接着办。还有右下角那个 `+`，鼠标按上去毫无反应。笔者是给您留了个[可以拽着窗口改大小的地方](./41-drag-window.md)。

对照源码：[浮窗的绘制与事件分发](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/dialogs.hpp)、[程序入口](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/examples/lesson38.cpp)。
