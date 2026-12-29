---
title: "49 · 暂停 TinyMonitor，为什么还能切换时间窗？"
chapter: 8
order: 49
description: "把 TinyMonitor 停在第 241 笔，换个时间窗重算均值，再给暂停中的仪表盘手动发一次 tick，看看谁在控制采样。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["48 · 少了一段采样，折线该在哪里断开？"]
related: ["50 · 仪表盘只剩三十列，保留什么？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 49 · 暂停 TinyMonitor，为什么还能切换时间窗？

笔者给您把仪表盘停在第 241 笔了。这会儿电流是 77 mA，过去 12 秒里平均是 46.5 mA。您先别点「继续采样」，只把时间窗从 12 秒换到 4 秒，看看图底下的均值。

<CppTuiMonitor />

数字变了吧？可您再看一眼最上面的 `#241`，一笔新的读数也没来，电流还停在 77 mA。那程序刚才忙了些什么呢？

这个网页小程序按下文的公式模拟四路读数，特意从暂停开始，好让大家看见同一张图。它还借用了[后面要写的窄屏布局](50-narrow.md)。今天先把尺寸留在 88 列、26 行，咱们来写它在终端里运行的那一版。

## 暂停的时候，您还想干什么

要是您看见电流突然升高，赶紧按下暂停，多半还想把电压调出来，看看同一段时间里电压有没有往下掉。要是笔者在处理空格的地方写个循环，什么都不干，专等您再按一次空格，那倒真是暂停得彻底。方向键没人理，连窗口拖大了也没人给您重画。

这里有两个地方值得分清。仪表盘手里有什么读数，得问四个 [Probe](45-samples.md)。您眼下想看哪一路、往回看几秒，却得问界面本身。新来一笔，前者要变。您按一下左键，只须改后者。两件事都值得请框架重画一遍。

还记得 `recent` 是怎么从末尾往前数的吗？停在第 241 笔时，12 秒长的窗口从第 121 笔起算，连头带尾是 121 笔。换到 4 秒，左端挪到了第 201 笔，只有 41 笔参与计算。右端还在原处，所以这两个窗口里的最后一个数相同。平均值可没理由一定相同呀。

::: warning 暂停显示和暂停采集，有时候得让用户自己选
在 TinyMonitor 里，空格让程序停止生成新样本。如果接的是一台一直往串口发数据的仪器，您也许只想定住眼前这张图，等看明白了再回到最新数据。那就得让采集继续，另存一份当时的读数供界面查看。只记住一个旧的窗口起点可不够，等历史滚过 24 秒，那一段数据可能已经不在了。
:::

## 第 241 笔怎么来得这么快

回到 `~/my-tui`。上次的 `main.cpp` 只画了一张[中间断开的折线](48-gaps.md)，这回换回带事件循环的写法。把入口整个换成下面几行：

```cpp
#include "monitor.hpp"

int main(int argc, char** argv) {
    Monitor monitor;
    return tui::run(monitor, argc, argv);
}
```

在旁边新建 `monitor.hpp`。原来的 `probe.hpp`、`plot/bars.hpp` 和 `plot/line.hpp` 都会用到，`line.hpp` 会把 `plot/dots.hpp` 一起带进来。读到构造函数的时候，请您留意一下，还没进 `tui::run`，这个对象已经做了多少次采样。

```cpp
#pragma once
#include "app/run.hpp"
#include "plot/bars.hpp"
#include "plot/line.hpp"
#include "probe.hpp"
#include <array>
#include <numeric>

struct Monitor {
    std::array<Probe, 4> probes;
    static constexpr int windows[] = {4, 8, 12, 24};
    static constexpr const char* labels[] = {"电流 mA", "电压 mV", "功率 mW", "温度 C"};
    int channel = 0, window = 2;
    bool paused = false;

    Monitor() {
        for (int i = 0; i < 241; ++i) sample();
    }
    void sample() {
        for (int i = 0; i < 4; ++i) {
            auto& p = probes[i];
            p.push(45 + int(34 * std::sin(p.sample * (0.11 + 0.03 * i))));
        }
    }
    std::chrono::milliseconds interval() const {
        return std::chrono::milliseconds(paused ? 0 : 100);
    }
    bool update(const tui::Event& e, tui::Size) {
        if (!paused && e.kind == tui::Event::tick) sample();
        if (e.text == " ") paused = !paused;
        if (e.text == "\x1b[B") channel = (channel + 1) % 4;
        if (e.text == "\x1b[A") channel = (channel + 3) % 4;
        if (e.text == "\x1b[C") window = (window + 1) % 4;
        if (e.text == "\x1b[D") window = (window + 3) % 4;
        return e.text != "q" && e.text != "Q";
    }
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        if (s.cols < 68 || s.rows < 15) {
            c.put(0, 0, "Q 退出  请放大到 68x15");
            return c;
        }
        auto& p = probes[channel];
        auto values = p.recent(windows[window]);
        c.put(1, 0,
              std::format("{} {}   {}s   #{}  {}", labels[channel], values.back(), windows[window],
                          p.sample, paused ? "暂停" : "模拟采样"));
        tui::Dots dots(c, 1, 2, s.cols - 24, s.rows - 5);
        tui::line(dots, values, 100);
        double sum = std::accumulate(values.begin(), values.end(), 0.0);
        c.put(1, s.rows - 3,
              std::format("均值 {:.1f}  峰值 {}", sum / values.size(), std::ranges::max(values)));
        for (int i = 0; i < 4; ++i) {
            auto data = probes[i].recent(windows[window]);
            int thin[18];
            for (int j = 0; j < 18; ++j) thin[j] = data[j * (data.size() - 1) / 17];
            c.put(s.cols - 21, i * 3 + 1, labels[i], i == channel ? 7 : 0);
            c.put(s.cols - 21, i * 3 + 2, tui::bars(thin, 0, 100));
        }
        c.put(1, s.rows - 1, "↑↓ 通道   ←→ 时间窗   空格暂停或继续   Q 退出");
        return c;
    }
};
```

开头那 241 次 `sample()` 连着做完，根本没等 24 秒。每回它给四个通道各添一个数，拿已经收到的笔数去算[正弦](https://en.cppreference.com/w/cpp/numeric/math/sin.html)，让四条曲线起伏的快慢各有些差别。刚打开就能看满 24 秒的模拟历史，您跑十次，头一张图还是这个样子。这里连功率都是独立造出来的，千万别拿电压和电流去乘，问笔者怎么跟第三条曲线对不上。

因为手里已经有数据，`frame` 才能放心地取 `values.back()`，拿样本数当除数。假如您想看从空白慢慢长出来的曲线，先在 `values` 为空时画上[等待采样](44-tick.md)的提示并返回，再拿掉预填数据的循环。别把这两步颠倒了。

## 右边那张小图把峰画丢了

看 `frame` 里的 `tui::Dots`。在 88 列的终端里，主图从列号 1 起，用掉 `88 - 24 = 64` 个字符，横向一共有 128 个落点。选 12 秒时的 121 笔读数，可以逐笔交给 `tui::line`。可右边每条通道的[方块图](46-scale.md)只有十八个字符宽，剩下的读数放哪儿？

笔者在 `thin` 里挑了十八个。跟计算折线的横坐标正好反过来，这回知道屏幕上有十八个位置，要找对应的样本。左右两端之间隔了十七步，因而用 `j × 120 / 17` 取下标。开头挑到 0、7、14……要是只有下标 3 的位置有个尖峰呢？

您可以回到上面的演示，换几次时间窗，看看下面那行小字。它把整段数据的峰值和抽出来的十八个数的最大值都列出来了。碰巧抽到峰顶时两边相等，也可能差一截。就算刚好抽到，方块也只有八级高度。所以 `frame` 里算均值和峰值用的是 `values`，图画得多宽都不影响这两个数。

如果仪表专门用来找尖峰，笔者宁愿把时间分成十八段，每段找出最大值和最小值，画出这一段读数覆盖的范围。您可以对照一下 [Chart.js 的 Min/Max 抽取方法](https://www.chartjs.org/docs/latest/configuration/decimation.html#min-max-decimation)。这样能保住峰谷，代价是一列里不止要画一个值，还得想清楚怎么表示它们的先后。

## 把空格按下去，再把判断暂停的代码去掉

在工程目录里构建程序。用 `--plain` 看头一帧。画布有 88 列、26 行，终端里还得给命令和底下的提示符多留几行，免得上面的读数滚出去了。

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 88 26
```

![终端中完整的 88×26 仪表盘首帧，第 241 笔电流为 77 mA，12 秒均值 46.5，峰值 78，右侧有四路缩略图](../images/terminal/monitor.png)

跟网页里刚才那一帧对照，电流、编号和均值都对得上。不过这里写着「模拟采样」，因为终端程序一启动就准备好接收 `tick` 了。再看原来的两项测试，摘录如下：

```console
$ ctest --test-dir build --output-on-failure
    Start 1: status.line
1/2 Test #1: status.line ......................   Passed    0.00 sec
    Start 2: text.width
2/2 Test #2: text.width .......................   Passed    0.00 sec

100% tests passed out of 2
```

这两项都没按过空格，得自己来。请您不带参数运行 `./build/tui`，让它走上几笔，按空格，记下此刻的编号。上下键换通道，左右键换时间窗，再按空格继续。您看编号是从哪儿接着走的？用 `Q` 退出。

接下来只去掉 `update` 头一行条件里的 `!paused &&`，让程序收到 `tick` 就采样。重新构建，再按一次空格。诶，编号居然照样能停下来！

去 `app/loop.hpp` 里找一下发出 `tick` 的地方。按了空格，`interval()` 交回 0 毫秒，而这套循环只在周期大于零且没有变更、时间也到了的时候才发通知。暂停以后，连通知都没有，刚才删掉的判断自然也就轮不到了。至于 `poll` 等待输入和终端尺寸检查，照常执行。它们收到变化，还是会请视图再画一遍。

那还留着 `!paused` 干什么呢？您在 `main.cpp` 旁边临时写个 `variant.cpp`，这回咱们不经过事件循环，直接给视图送消息：

```cpp
#include "monitor.hpp"
#include <iostream>

int main() {
    Monitor m;
    tui::Size size{88, 26};
    m.update({tui::Event::key, " "}, size);
    std::cout << m.interval().count() << " ms, sample=" << m.probes[0].sample << '\n';
    m.update({tui::Event::tick}, size);
    std::cout << "manual tick, sample=" << m.probes[0].sample << '\n';
}
```

在同一目录运行 `c++ -std=c++23 variant.cpp -o variant`。刚才删去判断的版本，这回终于有了区别：

```console
$ ./variant
0 ms, sample=241
manual tick, sample=242
```

把 `!paused &&` 加回去，再编译一次 `variant.cpp`，第二行的编号也该停在 241。笔者愿意把判断留在这里，因为以后拿一串录好的事件来回放，您也可以直接调 `update`。就算有人在暂停期间多送来一次 `tick`，仪表盘自己也知道这笔不该收。

记得用 `cmake --build build --target tui` 把交互程序也重新编译一下。现在您把终端缩小到 30 列、8 行，整张图会消失，只剩下放大窗口的提示。笔者觉得那八行地方还挺宽裕的，[您舍得删掉仪表盘上的哪几样东西](50-narrow.md)？

对照源码：[`examples/lesson47.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/examples/lesson47.cpp)、[`monitor.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/monitor.hpp)。
