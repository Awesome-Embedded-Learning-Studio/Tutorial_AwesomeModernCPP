---
title: "37 · 给 TinyBoard 排出一张配置表单"
chapter: 7
order: 37
description: "把滑块和两个外设开关放进 TinyBoard，看看按住滑块再用 Tab 切走焦点，松手和 Esc 该交给谁。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["36 · 松手提交还是按 Esc 撤销？"]
related: ["38 · 选中一个汉字，该替换哪几个字节？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 37 · 给 TinyBoard 排出一张配置表单

请您替笔者看看这两行字。

```text
[x] USART
[ ] SPI
```

串口开着，SPI 关着。笔者现在想把 SPI 也打开，手已经放在空格键上了。能按吗？

光凭这两行，您还真没法告诉我。要是键盘焦点正好停在 USART 上，这一按，连串口也没了。

[上回写的滑块](../06-widgets/36-slider.md)独占一屏，按个左右键，程序不用问就知道您想调谁。今天给它找几个邻居。笔者想做一个叫 TinyBoard 的小工具，给一台温度记录仪挑颗芯片，开几个外设，再用这个滑块调采样频率。手边没有开发板也没关系，型号和外设都拿来做模拟，不检查引脚冲突，更不会往板子里写配置。

## 您填完表，准备把哪些东西交给开发板？

笔者挺喜欢拿这个问题来决定表单里该存什么。目标芯片五选一，记一个下标就够了。假如给每个型号配一个开关，还得操心同时选了两颗怎么办。USART 和 SPI 倒真有可能一起用，给它们各留一个开关正合适。

至于您按下空格时高亮停在哪儿，开发板可没兴趣知道。界面自己得记着，因为下一次按键还得靠它找地方。这就是**键盘焦点**。在 [W3C 的键盘交互指南](https://www.w3.org/WAI/ARIA/apg/practices/keyboard-interface/)里，能不能看出焦点在哪、能不能把焦点和选中状态分清楚，专门占了一节。等会儿您就可以试试，去掉反色以后，那个 `[x]` 能不能帮您找回焦点。

咱们接着用 Linux 上的 `~/my-tui` 和 C++23。在 `main.cpp` 旁边新建 `form.hpp`，先写到这里，结构体还没结束。

```cpp
#pragma once
#include "ui/icon.hpp"
#include "ui/painter.hpp"
#include "ui/slider.hpp"

struct Form {
    std::string name = "温度记录仪";
    std::vector<std::string> chips{"F103C8", "F103RB", "F407VE", "F407ZG", "F411CE"};
    int chip = 0;
    bool uart = true, spi = false;
    tui::Slider rate;
    enum Field { project, device, serial, bus, frequency, preview, records };
    int focus = device;
    static bool fits(tui::Size s) { return s.cols >= 68 && s.rows >= 24; }
    static tui::Rect right(tui::Size s) { return {s.cols / 2, 3, s.cols - s.cols / 2 - 2, 13}; }
    static tui::Rect track(tui::Size s) {
        auto r = right(s);
        return {r.x + 2, r.y + 10, r.w - 4, 1};
    }
    std::chrono::milliseconds interval() const { return {}; }
```

这里的 `Field` 恰好也给表单排了个走访顺序。按 Tab 从工程名走到芯片，再去右栏看外设和频率，最后回到下方的预览和记录。五颗芯片合起来只占一个位置。您要是只想去调频率，应该不必把五个型号挨个儿看完吧？所以 Tab 负责换控件，控件内部怎么走，留给方向键。初次打开时笔者让焦点停在 `device` 上，马上就能换型号。

## 同一条轨道，要找两回

您把终端开到 68 列，按从零开始的坐标算，`right` 的左边在第 34 列，右边给终端留两列，宽 32 列。轨道在这个矩形里左右各让两列，从第 36 列起，宽 28 列，占到第 63 列。高度只有一行，行号是 `3 + 10 = 13`。

为什么单独写个 `track` 呢？画滑块要找它一次，鼠标按下时还得再找一次。现在把终端拉到 88 列，轨道左端就去了第 46 列。假如只改了绘制的坐标，您点在左边一片空白上，右边的滑块倒动了。让这两处都问同一个函数，窗口大小就只用传进来，不必另存一份会过期的矩形。

接着往 `Form` 里写：

```cpp
    bool update(const tui::Event& e, tui::Size s) {
        using namespace tui;
        if (e.text == "q" || e.text == "Q") return false;
        if (e.kind == Event::resize) rate.input(e, track(s));
        if (!fits(s)) return true;
        if (e.text == "\t") focus = (focus + 1) % 7;
        if (e.text == "\x1b[Z") focus = (focus + 6) % 7;
        if (e.kind == Event::pointer && e.mouse.action == Pointer::down &&
            track(s).contains(e.mouse.x, e.mouse.y))
            focus = frequency;
        if (rate.start || focus == frequency) rate.input(e, track(s));
        if (focus == device && e.text == "\x1b[B") chip = (chip + 1) % int(chips.size());
        if (focus == device && e.text == "\x1b[A")
            chip = (chip + int(chips.size()) - 1) % int(chips.size());
        if (focus == serial && e.text == " ") uart = !uart;
        if (focus == bus && e.text == " ") spi = !spi;
        return true;
    }
```

刚才那一下空格，到这里终于有着落了。按一下 Tab，从 `device` 去 `serial`，再按一下才到 `bus`。要是多按了一下，可以用 Shift+Tab 退回来。这套终端按键里 Shift+Tab 发来 `\x1b[Z`，走七个位置的环，往前走六步正好退一格。以后若要在枚举里添一个字段，别忘了这里还有两个算位置的式子依赖字段总数。

不过有一行，笔者要请您多看一眼。为什么发给滑块之前还要查 `rate.start`？先把这行留着，等画面出来咱们拿两只手试一试。

## 频率变了，滑块怎么还在原地？

把下面这段接到 `update` 后面，收好 `Form` 的右大括号。

```cpp
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        if (!fits(s)) {
            c.put(0, 0, "Q 退出  请放大到 68x24");
            return c;
        }
        auto r = right(s);
        tui::Painter{c, {0, 0, s.cols, 1}}.centered(0, "TinyBoard  模拟配置", 7);
        c.put(2, 3, "工程名");
        c.put(2, 4, name, focus == project ? 7 : 0, 28);
        c.put(2, 7, "目标芯片");
        c.put(2, 8, chips[chip], focus == device ? 7 : 0);
        tui::icon(c, r.x + 2, r.y, 36);
        c.put(r.x + 2, 8, uart ? "[x] USART" : "[ ] USART", focus == serial ? 7 : 0);
        c.put(r.x + 2, 9, spi ? "[x] SPI" : "[ ] SPI", focus == bus ? 7 : 0);
        c.put(r.x + 2, 12, std::format("采样频率  {} Hz", rate.value + 1),
              focus == frequency ? 7 : 0);
        rate.paint(c, track(s));
        c.put(2, 17, "[预览]", focus == preview ? 7 : 0);
        c.put(16, 17, "[记录]", focus == records ? 7 : 0);
        c.put(2, 22, "Tab 切换   空格勾选   方向键调整   Q 退出");
        return c;
    }
};
```

把 `main.cpp` 换成下面几行，原有的构建目标够用了。

```cpp
#include "form.hpp"

int main(int argc, char** argv) {
    Form form;
    return tui::run(form, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
```

您在 `--plain` 的输出里还能找到开头那两行。光看这张表，还是不知道按空格会改谁。因为它只留下了格子里的字，恰好把咱们用来指示焦点的反色丢了。

把终端调到 68 列、24 行，运行 `./build/tui`，从目标芯片出发，按两下 Tab 和一次空格。请您再回答一回开头那个问题，现在按空格会改谁？

![交互终端里的 TinyBoard，USART 和 SPI 都打了勾，只有 SPI 一行反色](../images/terminal/form.png)

两个开关都打了勾，可只有 SPI 亮着。再按一下 Tab，反色跟着焦点走了，勾还在。

这时焦点已经到了频率。滑块内部的值是 0 到 100，表单用它加一来表示 1 到 101 Hz。初值 20，所以读数是 21 Hz。在 **68 列**的窗口里按一次右键，读数到 22 Hz，`#` 还在原地。您拿上回的公式算一下，28 列的轨道从左到右只有 27 个间隔，20 和 21 分别乘 27 再除以 100，取整后都落在偏移 5 上。笔者要是嫌那行数字占地方，把它删了，您大概就要怀疑键盘不好使了。

## 右手按着鼠标，左手按 Tab

把滑块往右拖，先别松手。现在按 Tab，反色跑到预览上了。再把鼠标往左挪一截，您希望频率还跟不跟着变？

笔者希望它跟。您还在拖，按下去的鼠标总得有人等它松开。这时候键盘焦点已经走了，拖动却还在滑块上。`rate.start` 保存着按下前的值，哪怕那个值刚好是 0，`if (rate.start)` 也能认出这次拖动还没结束。这里用的是 [C++17 起就有的 `std::optional` 有值检查](https://en.cppreference.com/w/cpp/utility/optional/operator_bool.html)。

试着把条件暂时改成只查 `focus == frequency`，重新构建。拖到一半按 Tab，再按 Esc，频率回不去了。即使您松开鼠标，滑块也收不到松手事件。把原来的条件恢复，再做一遍，**松手以前**按 Esc 才能回到起点，松手以后这次调整已经提交了。

::: warning 拖动时并非所有按键都该归滑块
现在只要 `rate.start` 有值，就会把整条事件交给 `Slider::input`。切走焦点以后，左右键仍有机会改频率。倘若隔壁也有个用左右键调整的控件，笔者会把拖动中的转发范围缩到鼠标、Esc 和尺寸变化，让普通按键只去焦点所在的控件。窗口缩到 68×24 以下也得先通知滑块撤销，所以尺寸事件放在 `fits` 检查前面。
:::

预览和记录现在只能停焦点，回车还没接上。工程名也一样，您按 Shift+Tab 回到「温度记录仪」，打一个 `q`，整个程序就退出了。等给它装上[能选中一个汉字的编辑框](./38-editing.md)，这同一个 `q` 就得留给工程名了。

对照源码：[表单与布局](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/form.hpp)、[程序入口](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/examples/lesson35.cpp)。
