---
title: "44 · 画了两次，等待动画该转几格？"
chapter: 8
order: 44
description: "写一个等待读数的转动符号，跟进事件循环，看看重新绘制、定时通知和动画进度有什么关系。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["43 · 表单上哪些框线可以去掉？"]
related: ["45 · 每秒采十次，一秒的曲线上有几个点？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 44 · 画了两次，等待动画该转几格？

您还记得 [TinyBoard 表单](../07-board/43-whitespace.md)底下那根进度条吗？按下确认以后，每过一阵子就往前走 5%。等它走到 100%，模拟器就把配置存好了。

现在笔者想给这块板子接个电流表。程序把串口打开了，等着电流表把头一笔读数发过来。请问，这时候进度条该画百分之几？

笔者也不知道。说不定人家压根儿没插线呢。

那就老老实实写上「等待采样」，旁边放根小棍儿，让它转起来。您看见它在转，至少知道界面还在工作。至于电流表通没通，这根小棍儿可作不了证。今天连串口也用不着，咱们单独写个小程序，把等待时的这几格动画做出来。

## 要是拖一下窗口，表针就跟着跑了呢

竖线、斜杠、横线、反斜杠，轮流往同一个地方写，您就能看到它转。那我每画完一次，顺手把下标往后挪一位，行不行？

您翻翻自己写的[事件循环](../04-events/22-loop.md)，找一下 `app/loop.hpp` 里调用 `view.frame(size)` 的地方。它上面有句 `if (dirty)`。这里的 `dirty` 是个重画标记，意思是上次画出来的东西可能已经过时了。终端改了尺寸要重画，键盘送来一个普通按键，哪怕程序根本不认识这个键，只要没退出，循环也会把这个标记设上。

这么一来，您拖一拖终端边框就能让表针加速。反过来，要是程序没申请定时通知，您又把手从键盘上拿开，循环倒是隔一阵就会醒来查尺寸，可尺寸没变，它连 `frame` 都不必再调用。等待动画偏偏在您坐着等的时候不转了。

还有件更有意思的事。循环用 `while` 取走解码器里已经凑齐的输入。如果一回读到了两个按键，`update` 可以接连执行两次，`dirty` 设了两次还是一个 `true`，绕到循环开头才画一次。GUI 里把好几次重画请求合到一起处理很常见，您可以对照 Qt 6 的 [QWidget::paintEvent](https://doc.qt.io/qt-6/qwidget.html#paintEvent)。要是拿绘制次数计时，连程序这回在终端里读到了几个字节都可能影响转速。

## 让表针走一步，得有人告诉它时间到了

在 `~/my-tui` 里新建 `spinner.hpp`，跟 `main.cpp` 放在一起。下面的 `phase` 就是此刻该画哪个字符。您找找整个 `Spinner` 里有几个地方会改它。

```cpp
#pragma once
#include "app/run.hpp"

struct Spinner {
    int phase = 0;
    int delay = 200;
    std::chrono::milliseconds interval() const { return std::chrono::milliseconds(delay); }
    bool update(const tui::Event& e, tui::Size) {
        if (e.kind == tui::Event::tick) phase = (phase + 1) % 4;
        if (e.text == " ") delay = delay == 200 ? 600 : 200;
        return e.text != "q" && e.text != "Q";
    }
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        c.put(0, 0, std::format("{} 等待采样  {} ms", "|/-\\"[phase], delay));
        c.put(0, 2, "空格换速度  Q 退出");
        return c;
    }
};
```

只有 `update` 收到 `tui::Event::tick` 的时候，`phase` 才从 0 走到 1，再到 2、3，接下来对 4 取余又回到 0。`frame` 拿着这个下标去取字符，您连着问它两遍，它就照着同一份状态画两遍。

这个 `tick` 是谁发的？回到 `interact` 里，循环一开始就问 `view.interval()` 要了个时间间隔 `period`。第一次问，`Spinner` 回答 200 毫秒。于是循环读一下钟，在当前时刻的基础上加 200 毫秒，记作 `due`，也就是下一次该通知视图的时刻。中间有按键进来，`poll` 可以提前返回，循环办完按键的事再看看有没有到 `due`。

您要是按了空格，标题上的数字立刻就可以换成 600。这一下不用转表针。因为间隔已经变了，循环末尾的 `period == view.interval()` 不成立，原定的那次通知就不发了。下一轮发现间隔有变化，才按新间隔重新算 `due`。您不妨接连按几下空格，每次都赶在下一格之前，看看表针还能不能走。

::: warning 等待符号转了五格，能当作过去了一秒吗？
即使一直用 200 毫秒那一档也不行。假如输出这一帧花了太久，错过两个通知时刻，这个循环只发一次 `tick`，发完从当时重新计时。要画一只走时的钟，笔者会在画的时候取实际时间。Qt 的[模拟时钟例子](https://doc.qt.io/qt-6/qtwidgets-widgets-analogclock-example.html)就很适合对照着读，定时器负责请窗口重画，指针的角度要看现在几点了。
:::

把 `main.cpp` 里原先启动表单的入口换掉，`tui::run` 还是您写的那个：

```cpp
#include "spinner.hpp"

int main(int argc, char** argv) {
    Spinner spinner;
    return tui::run(spinner, argc, argv);
}
```

## 怎么只有一根竖线

请您在工程目录里配置并构建程序：

```bash
cmake -S . -B build
cmake --build build --parallel 2
```

运行 `./build/tui --plain 32 4`，留意「等待采样」左边那个字符。

![在终端中预览 32 列 4 行的等待动画，第一帧是竖线，旁边显示 200 ms](../images/terminal/tick.png)

您再运行十遍，还是竖线。每次都新建了一个 `Spinner`，而 `app/run.hpp` 里处理 `--plain` 的那段代码只问它要一帧，打印完就退出了。那在**同一个对象**上问两次呢？

可以临时把 `main` 里 `return tui::run(...)` 那一行换成下面几行，保留它上面的 `Spinner spinner`。先画两遍，再亲手发一个 `tick`，不用守着表等。

```cpp
    const tui::Size size{32, 4};
    auto first = spinner.frame(size).plain();
    if (first != spinner.frame(size).plain()) return 1;
    spinner.update({tui::Event::tick}, size);
    return spinner.frame(size).at(0, 0).text == "/" ? 0 : 2;
```

用 `cmake --build build --target tui` 重新构建，执行 `./build/tui` 后马上敲 `echo $?`。如果是 1，连着两张画面不一样。如果是 2，发了通知之后左上角没画出斜杠。两项都符合预期才返回 0。

把 `main` 换回上面调用 `tui::run` 的版本，重新构建，再运行 `./build/tui`。用空格换到 600 毫秒，趁表针没动，敲几下 `a`。如果您把 `update` 里检查 `e.kind` 的条件暂时去掉，让每个事件都能推进 `phase`，同样这几下 `a` 就能让它加速了。试完记得恢复条件，按 `Q` 退出。

现在假定电流表总算送数过来了，每隔 100 毫秒一个读数。笔者想把刚过去的一秒画满整张图，从左端到右端，[手里要有几个读数才够](45-samples.md)？

对照源码：[`examples/lesson42.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/examples/lesson42.cpp)、[`spinner.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/spinner.hpp)、[事件循环里的定时通知](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/app/loop.hpp)。
