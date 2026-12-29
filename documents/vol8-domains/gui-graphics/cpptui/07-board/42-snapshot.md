---
title: "42 · 进度条还在走，工程名已经改了"
chapter: 7
order: 42
description: "从确认配置到第 20 次时钟事件，追踪表单、预览和记录各自保存的名字，看看任务完成时该把焦点留给谁。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["41 · 移动和缩放窗口时，谁处理 Esc？"]
related: ["43 · 表单上哪些框线可以去掉？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 42 · 进度条还在走，工程名已经改了

您看左上角，工程名是 `Aq`。再往右下方看一点，笔者刚刚请 TinyBoard 应用的配置里，工程名居然还叫「温度记录仪」。这两个名字怎么跑到同一扇终端窗口里来了？

![终端里同时出现两份名字，表单的工程名已改成 Aq，记录窗里保存的仍是温度记录仪 F103C8 21Hz UART](../images/terminal/snapshot.png)

您要是问笔者，写这点程序最怕哪儿出错，我倒是挺怕最后那个小写的 `q` 没写进去。因为那就很可能连程序都退出了。

在[刚能拖动记录窗的版本](./41-drag-window.md)里，按回车确认，`accepted` 变成了真，接着呢？没人往下办了。今天让程序花几秒钟模拟一次应用配置，在按钮下方画条进度条。趁着它还在走，咱们把「温度记录仪」整个换成 `A`。等进度到了 100%，手别碰鼠标，再敲个 `q`。

## 如果等进度走完，才问表单要名字

那个写着「确认配置」的浮窗，打开时已经做过一次 `pending = settings()`。您按回车表示同意的，就是眼前这份摘要。如果等进度走到头再调一次 `settings()`，到那时工程已经叫 `A` 了。您压根儿没确认过这个新名字，记录里却说刚给它应用了一份配置。

这种错误跟有没有另开线程没什么关系。只要两次读表单之间允许用户输入，就可能读出不一样的东西。GUI 里常用的一个办法是拍一份**快照**，把某一刻要用的数据单独存下来。这里存的是参与配置的字段拼成的字符串，连光标在哪儿都没存，更没必要截一张屏幕。

那就直接拿 `pending` 用到最后好了？笔者给您留个机会去改写它。等会儿应用还没完成，您把工程名改成 `A`，又按了一次「预览」。这次虽然看不到新弹窗，底下的 `Dialogs::update` 却已经把新的摘要写进 `pending` 了。

原来还得给正在执行的任务留一份。咱们把它叫作 `applying`，直到任务完成，才用它去更新记录里的 `saved`。这样，您在下一份配置应用到一半时打开记录，读到的仍然是上一份已经完成的配置。

## 进度条画了多少回，跟工作做了多少没关系

在 `~/my-tui` 里，挨着 `windows.hpp` 新建 `board.hpp`。下面先把处理事件的部分写完，暂时不画进度条。

```cpp
#pragma once
#include "windows.hpp"

struct TinyBoard : Windows {
    int percent = 0;
    std::string applying;
    bool busy = false;

    std::chrono::milliseconds interval() const { return std::chrono::milliseconds(busy ? 200 : 0); }
    bool update(const tui::Event& e, tui::Size s) {
        if (e.kind == tui::Event::tick) {
            if (busy && (percent += 5) == 100) {
                saved = applying;
                busy = false;
                if (focus == preview) focus = records;
            }
            return true;
        }
        bool keep = Windows::update(e, s);
        if (busy && layer == confirm) layer = none;
        if (accepted && !busy) {
            applying = pending;
            busy = true;
            percent = 0;
        }
        return keep;
    }
```

先从 `Windows::update` 下面读起。回车落在确认框里，`Dialogs` 关掉确认框，留下 `accepted`。这一次调用还没结束，`TinyBoard` 就来读它了。只在空闲时把 `pending` 复制给 `applying`，把进度归零，开始申请时钟事件。这里的两个成员都是 `std::string`，`applying = pending` 用的是 [C++23 中的字符串复制赋值](https://en.cppreference.com/w/cpp/string/basic_string/operator%3D.html)，后面再改 `pending` 不会跟着改掉 `applying`。

忙的时候再点一次预览，`Windows::update` 里面照常准备摘要，回来后 `layer` 刚变成 `confirm` 就又被设回 `none`，下一帧根本看不见这个确认框。拿已经有的分发代码来用，改动很小，代价是按钮看着能按，按了却没有反馈。要是做成日常使用的配置器，笔者会在这段时间把按钮画成不可用，并且在打开预览之前就拒绝这次请求。

现在回到开头的 `tick`。这里的时钟事件只在 `busy` 时推进进度，每次加 5，二十次才完成。您可以在中间打二十个字，程序也许重画了好多回，可打字不算任务进度。反过来，您打开记录窗，连进度条都看不见，时钟仍然在走。

`interval()` 忙时返回 200 毫秒，算下来大约四秒。您要是打算拿秒表对一对，请翻到[事件循环](../04-events/22-loop.md)里安排下一次 `due` 的地方。到期后执行完这次更新，程序才在当下的时间上再加一个周期。中间如果耽搁了，也不会一口气补发好几个 `tick`。Qt 的 [QTimer 精度说明](https://doc.qt.io/qt-6/qtimer.html#accuracy-and-timer-resolution)里也专门谈了超时通知迟到的情况。不过咱们约定返回 0 就停发应用的时钟事件，Qt 的零间隔定时器含义不同，别混着用。

::: warning 这条进度条没有问过开发板
这里用二十次时钟事件模拟一件事做完了。真要给设备写数据，已经发了多少、设备确认了多少、最后校验过没有，得让负责传输的代码报告。指针走到最后一格，不能替设备回答「写成功了」。`saved` 也只留着最近一次的记录，退出程序就没了。
:::

接着把 `frame` 写进 `TinyBoard`：

```cpp
    tui::Canvas frame(tui::Size s) const {
        auto c = Dialogs::frame(s);
        if (fits(s) && layer == none) {
            int bars = percent / 5;
            c.put(2, 19,
                  std::format("[{}{}] {}%", std::string(bars, '#'), std::string(20 - bars, '-'),
                              percent));
        }
        return c;
    }
};
```

底下的表单先画好，没开窗时才补上这一行。`percent` 到了 20 就填四格，您可以拿 `[####----------------] 20%` 跟它对一对。这里故意不让进度条最后画到窗口上，您把记录窗一直拖到第 19 行，应该也不想看到一排 `#` 从窗口中间穿过去。代价是记录窗哪怕只占左上角，这条进度也暂时看不见了。

## 再给笔者留一个 q

把 `main.cpp` 换成下面的入口，继续用原来的 C++23 构建配置。

```cpp
#include "board.hpp"

int main(int argc, char** argv) {
    TinyBoard board;
    return tui::run(board, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
./build/tui
```

纯文本首帧在按钮下面多了一条空的进度条，旁边写着 `0%`。您运行多少次 `--plain` 都不会看到它往前走，程序画完初始画面就退出了。

进交互后点预览，按回车。这一回先别打字，等到 100% 再按回车。您应该直接看到了记录。因为完成时焦点还在预览，`if (focus == preview)` 让它走到了记录按钮，回车才开窗，程序没有擅自弹出一扇窗。

按 Esc 关掉记录，再来一次。这次确认之后马上点工程名，Ctrl+A 全选，敲一个 `A`。笔者截到下面这张图的时候，进度才走到 55%，光标已经在 `A` 后面等着了。

![进度到 55% 时，工程名已改成 A，编辑光标还在名字末尾](../images/terminal/progress.png)

等到 100% 再敲 `q`。如果您还在编辑框，得到的就是 `Aq`。打开记录，仍是「温度记录仪」。想把问题看得更清楚，可以临时去掉 `if (focus == preview)` 这个条件，让进度完成时无论如何都把焦点交给记录。重新构建，再试，最后那个 `q` 就会交给表单的退出分支。看完记得把判断放回去。

开头的截图就是第二次操作结束后，点开「记录」留下的。单看截图，您能知道最后那个 `q` 是在进度到 100% 之前还是之后敲的吗？为了把这个先后顺序也查一遍，后面写[界面回放测试](../09-integration/53-replay.md)时，咱们直接给 `TinyBoard::update` 送足二十次 `tick`，检查 `saved` 和 `focus`，然后才送最后那个 `q`。

还有个办法可以专门试试 `applying` 有没有用。进度还在走的时候，改名再点预览，等结束了去看记录。您也可以把完成时用的 `applying` 暂时换成 `pending`，比较两次留下的名字。要是不点第二次预览，两个版本可能都给出正确答案。

笔者接下来想请您把鼠标放到一边，[给这张表换几种排版](./43-whitespace.md)。刚才那个 `Aq`，换完了也得留在原处。

对照源码：[应用中的配置与进度](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/board.hpp)、[程序入口](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/examples/lesson40.cpp)。
