---
title: "45 · 每秒采十次，一秒的曲线上有几个点？"
chapter: 8
order: 45
description: "对照 10 Hz 采样的时间戳，分清一秒内新收了几个值和一秒长的折线需要几个点，用 span 从历史里取出要画的部分。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["44 · 画了两次，等待动画该转几格？"]
related: ["46 · 同一批采样，为什么两幅图看起来不一样？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 45 · 每秒采十次，一秒的曲线上有几个点？

假设您给笔者发来十个电流读数，告诉我每两个读数之间隔了 100 毫秒。我把第一个点画在图的最左边，最后一个点画在最右边，给横轴左端标上 0，右端标上 1 秒。您看这张图有毛病吗？

咱们从头一个点开始念时间。0，100，200，300……念到第十个点，才 900 毫秒。笔者把这 900 毫秒的东西画得足足有一秒那么长。

那每秒采十次这句话又没说错呀！

## 一秒整的读数给哪张图

把纸上这条时间轴再往右画一秒，您就容易看出来了。如果在写采集程序，笔者可以把从 0 开始、还没到 1000 毫秒的读数交一批，接着把从 1000 开始、还没到 2000 毫秒的交下一批。每批各有十个，恰好 1000 毫秒的那笔只交一次。

但要把两张一秒长的折线图拼起来，您总得告诉我左边那条线到 1000 毫秒时画到多高吧？这笔读数恰好也是第二张图的起点。两张图可以共用它，没必要让仪器再采一次。

TinyMonitor 采用后一种画法。在 10 Hz 的均匀采样下，两端都要有实测点，跨度 1 秒就要跨过 10 个间隔，用 11 个点。画最近 24 秒，得留出 `24 × 10 + 1 = 241` 个位置。您过 100 毫秒回来再看，整个窗口往右移了一格，过去那 241 个点里有 240 个还用得上。

## 画面只看一秒，前面二十三秒还留不留

笔者要留。要不然您按一下方向键，想回头看看刚才电流突然冲高的那一段，程序只能请您再等二十三秒。而且，等来的也早就不是刚才那一段了。

在 `~/my-tui` 里，跟 `main.cpp` 并排新建 `probe.hpp`。让一个 `Probe` 只管一条通道，新的数交给 `push`，想看最近多少秒，就问 `recent` 要。

```cpp
#pragma once
#include <algorithm>
#include <span>
#include <vector>

struct Probe {
    static constexpr int hz = 10;
    std::vector<int> history;
    unsigned sample = 0;
    void push(int value) {
        if (history.size() == 24 * hz + 1) history.erase(history.begin());
        history.push_back(value);
        ++sample;
    }
    std::span<const int> recent(int seconds) const {
        std::size_t wanted = std::clamp(seconds, 0, 24) * hz + 1;
        return std::span(history).last(std::min(wanted, history.size()));
    }
};
```

您看这里有两个数，平时很容易把它们当成一个。刚收到第 241 笔，`sample` 是 241，`history.size()` 也是 241。再来一笔，`push` 先删掉最老的，再把新来的放到末尾。于是历史里仍有 241 个数，仪表盘上的采样编号却已经走到了 242。这里限制的是留下来的元素个数，没去规定 `vector` 必须分配多大一块内存。

这里笔者倒是想过用环形缓冲区，写满一圈以后直接覆盖最老的数。这样就不用每来一笔都把后面的 240 个整数往前挪了。不过当写入位置绕回数组开头，最近一秒的读数可能一半在数组末尾，另一半在开头。您让我交出一段连续的内存来画图，就得另想办法。眼下我想让后面画图的代码好写一点，便选了前面要搬动元素的办法。

`recent` 先把要看的秒数限制在 0 到 24 之间。您试着代入 `recent(1)`。`wanted` 算出来是 11，可假如程序刚打开，只收到了 3 个数呢？所以调用 [std::span::last](https://en.cppreference.com/w/cpp/container/span/last.html) 之前还要取一次较小值，这时只交出末尾的 3 个。一个读数都没有时，交回去的就是空窗口。别急着问它最后一个值是多少。

::: warning 把最近一秒存下来，过会儿再画行吗？
工程用 C++23。[std::span](https://en.cppreference.com/w/cpp/container/span.html) 从 C++20 起就能用，它让咱们借看一段连续的元素，并没有复制一份历史。[从头部删除元素](https://en.cppreference.com/w/cpp/container/vector/erase.html)会让删除位置及其后的元素引用失效，[追加时若重新分配内存](https://en.cppreference.com/w/cpp/container/vector/push_back.html)也会让旧引用失效。这里每次画图时现取窗口，读完再让程序去接下一笔。您要把这段波形留到明天，得把数据另存一份。
:::

## 先让每笔读数报出自己的时刻

为了看看左端究竟留下了谁，笔者暂时把电流值换成采样时刻，单位用毫秒。把 `main.cpp` 换成下面的程序，原来的 `app/` 和 `spinner.hpp` 留着，工程配置也不用改。

```cpp
#include "probe.hpp"
#include <iostream>

int main() {
    Probe p;
    for (int tick = 0; tick <= 10; ++tick) p.push(tick * 100);
    auto window = p.recent(1);
    std::cout << "samples=" << window.size() << '\n';
    for (int ms : window) std::cout << ms << " ms\n";
}
```

这个 `tick` 是循环变量，不必留出一秒等它慢慢跑。回到工程根目录构建：

```bash
cmake -S . -B build
cmake --build build --parallel 2
```

```console
$ ctest --test-dir build --output-on-failure
    Start 1: status.line
1/2 Test #1: status.line ......................   Passed    0.00 sec
    Start 2: text.width
2/2 Test #2: text.width .......................   Passed    0.00 sec

100% tests passed out of 2
```

上面两个测试只检查状态行和文字宽度，您把循环少写一轮，它俩可不会提醒您。直接运行刚编好的程序，看末尾有没有 1000：

```bash
./build/tui
```

![程序打印 samples=11，接下来从 0 ms 到 1000 ms，每隔 100 ms 一个读数，两个端点都在](../images/terminal/samples.png)

把 `tick <= 10` 改成 `tick < 10`，再构建运行，末尾就只到 900 了。`recent(1)` 没有替您补上缺的那笔。改回去后，再试试 `recent(0)`，您会读到 1000 这一个数。时间跨度为零，左右两端正好落在了一起。

## 如果最后一笔晚到了

您把最后一次传进去的 1000 改成 1300，`recent(1)` 会把开头的 0 扔掉吗？不会。`Probe` 连您塞给它的整数是毫秒还是毫安都不知道。它只会从尾部往前数 11 个。

所以这里的秒数是按均匀采样推出来的模拟时间。还记得[等待动画可能走慢](44-tick.md)吗？要是改接一台采样时刻不匀的仪器，笔者会把每笔的时间戳和读数一起留下来，按时间挑选窗口，也按时间安排横坐标。您可以看看 [Chart.js 的时间轴](https://www.chartjs.org/docs/latest/axes/cartesian/time.html)是怎么给间隔不同的两个点留出距离的。

再把横轴放一放，给 `Probe` 送一串以毫安为单位的模拟读数。笔者准备拿这批数[画两幅高低差得很远的图](46-scale.md)，您看看哪幅更适合放在仪表盘上。

对照源码：[`examples/lesson43.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/examples/lesson43.cpp)、[`probe.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/probe.hpp)。
