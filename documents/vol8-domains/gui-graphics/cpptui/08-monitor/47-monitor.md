---
title: "暂停 TinyMonitor，为什么还能切换时间窗？"
chapter: 8
order: 47
description: "CppTUI 第 47 课：把 Probe、盲文折线和方块缩略图组装成 TinyMonitor，暂停时停掉的是咱们自己的周期 Tick，键盘照样换通道换时间窗，均值峰值从完整样本统计而不拿缩略图算。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["少了一段采样，折线该在哪里断开？"]
related: ["仪表盘只剩三十列，保留什么？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 暂停 TinyMonitor，为什么还能切换时间窗？

上一课咱们在[少了一段采样，折线该在哪里断开？](46-gaps.md)里把折线画了出来，零件也就凑齐了。这一课咱们把它们组装成 TinyMonitor，主图用的是盲文折线，右侧摆的是四条方块缩略图，暂停的事交给空格，换通道和时间窗的活交给方向键，而退出的活交给 Q。验收咱们在交互模式下做，按了空格之后画面冻结，方向键和读数倒是照样有反应，等咱们再按一次空格，曲线就接着往前走了。

## 暂停停在哪里

暂停的事咱们得挑个位置下手。一种做法是定时照旧地醒，醒来发现 paused 为真就不采样了，画面自然也就不动了，可是定时唤醒其实还在空转。另一种做法是把 interval() 的返回值和 paused 挂钩，暂停时返回的是 0 毫秒，咱们选的是后者，理由藏在 app 库的循环源码里。period 大于 0 的时候，循环才拿 due 当唤醒的时刻，到点了就发一个 tick 事件。period 是 0 的话，这段就整个跳过了，循环每轮咱们至多等上 100 毫秒，才轮到咱们去看一眼键盘，有按键进来咱们就交给 update() 处理。还有一点咱们得说清，窗口尺寸的检查不归 interval 管，循环每一轮都会查一遍终端的尺寸，变了就发 resize 并重画，所以咱们暂停期间拖动终端边框，画面照样跟着新的尺寸重排，冻结的其实只有采样这件事。

数据的来历咱们也交代一句。sample() 造数用的是正弦函数，模拟出来的只是曲线形状，跟硬件寄存器和中断其实都没有关系，往后要换成真实读数的话，那是嵌入式章节的事。

## 文件怎么摆

咱们还是在同一个 `~/my-tui` 工程里往前做。这一课咱们要新写一份 `monitor.hpp`，咱们让它和 `main.cpp` 待在同一个目录里。`probe.hpp` 沿用第 43 课的，`plot` 目录下的 `dots.hpp`、`line.hpp` 和 `bars.hpp` 分别来自第 45、46、44 课，您核对一遍都还在就行，其余的文件不用动。

`main.cpp` 得换一换了。从第 43 课起它连着四课都被咱们整个换成了离线实验的入口，第 46 课结尾留在您手里的还是打印 Canvas 的实验版，所以这一课咱们把 `main.cpp` 整个换回带界面的版本，下面的全文您照着把工程里的 `main.cpp` 换掉就行。

```cpp
#include "monitor.hpp"

int main(int argc, char** argv) {
    Monitor monitor;
    return tui::run(monitor, argc, argv);
}
```

`monitor.hpp` 是这一课真正的新东西，咱们把全文贴在下面。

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

## 慢慢读一遍

状态这一块咱们慢慢看。四个 Probe 各存一条 10 Hz 的历史，窗口的档位是 4、8、12、24 秒，window 是从 2 起步的，也就是说咱们开屏看到的是 12 秒。咱们在构造函数里给每个通道预填了 241 个模拟采样点，从头一个点到末尾的点隔了 240 个采样周期，按 10 Hz 算下来正好是 24 秒的跨度。还有一点得跟您说清，您在读数里看到的 # 是样本编号，这个号在咱们采样的时候只往上加，而咱们的历史最多存 241 个，存满以后咱们就丢掉最旧的，所以编号和历史长度不是一回事。

update() 是暂停还能按键的答案所在，咱们逐个 if 看。键盘事件的几个 if 都不看 paused，空格翻转的是暂停，上下键和左右键分别管通道与时间窗的切换，取模的用意是让档位首尾相接。update() 返回 false 的场合只有收到 q 和 Q 的时候，那是退出的通道。tick 事件的前面其实还挡着咱们写的 `!paused &&` 这道闸门，不过咱们得说清，暂停时 interval() 返回的是 0，循环那边其实就不再发 tick 过来了，所以这道闸门实际拦不到东西，算是笔者留下的第二道保险。留着它的理由咱们也交代一句：暂停时不采样这个意思写在了 update() 自己身上，咱们读代码的时候不用翻循环的实现，就能把这层意思看出来了。

frame() 咱们一段一段看。窗口小于 68 列 15 行的时候只给一行提示。主图的 `tui::Dots` 宽度取 `s.cols - 24`，咱们一共扣掉 24 列，左边咱们留 1 列空白，右边剩下的 23 列才是缩略图的地盘，线是 `tui::line` 拿 values 画出来的，scale 咱们传 100，为的是跟采样范围对齐。均值和峰值咱们从 values 全量算出来，这里有个值得停一下的地方：缩略图里的 `data[j * (data.size() - 1) / 17]` 是从当前窗口的几十到两百多个样本里挑 18 个点出来，挑点的时候可能正好跳过波峰，所以方块图上看着平的一段，真峰值其实藏在中间。咱们想说的就是，缩略图只负责显示挑出来的那 18 个点，统计的事不能拿它算，它的用途只是让咱们扫一眼走势。主图和缩略图每回调用 recent(windows[window]) 时读的都是同一段当前的窗口范围，您切到 4 秒，两边读的就是 4 秒，切到 24 秒的时候读的就是 24 秒，不会各看各的。

## 构建与实测

咱们在 WSL2 里的 Arch Linux 上做这轮实测，交互走的是 Linux 伪终端，编译器用的是 GCC 16.2.1。配置的命令和输出咱们贴在下面，中间的探测行省掉了。

```console
$ cmake -S . -B build
-- The CXX compiler identification is GNU 16.2.1
-- Configuring done (0.2s)
-- Build files have been written to: /tmp/cppclass-47.cfilylhe/source/build
```

（末行里的路径是笔者实测目录，您那边跑出来的是您自己的工程目录，不一样是正常的）

```console
$ cmake --build build --parallel 2
[ 66%] Building CXX object CMakeFiles/text_test.dir/text_test.cpp.o
[100%] Linking CXX executable tui
[100%] Built target tui
```

（输出咱们删节过，`status_test` 那行的构建在省略掉的部分里，上面只留下了 `text_test`，它们都是工程里早就有的测试目标，笔者没动过它们）

```console
$ ./build/tui --plain 88 26
 电流 mA 77   12s   #241  模拟采样
                                                                   电流 mA
                                                                   ▅▆▆▄▂▁▂▃▅▆▆▄▃▁▁▃▄▆
   ⢀⡠⠤⢄⡀                         ⢀⡠⠤⢄⣀                         ⢀⣀
  ⢀⠎   ⠘⢄                       ⢀⠎    ⠱⡀                      ⢀⠎   功率 mW
 ⢠⠃     ⠈⡆                     ⢠⠃      ⢱                     ⢠⠃    ▆▅▂▁▄▆▅▃▁▃▅▆▃▁▂▅▆▄
 均值 46.5  峰值 78
 ↑↓ 通道   ←→ 时间窗   空格暂停或继续   Q 退出
```

（摘录咱们做了删节，整幅 26 行咱们只留下头尾几行，中间的盲文和另外两条缩略图略去了，为方便您对照，行尾的填充空格也一并略去了）左边是当前通道 12 秒的盲文折线，右上角的四条缩略图各占两行，读数和按键提示咱们给它们各留了一行。测试咱们也过一遍：

```console
$ ctest --test-dir build --output-on-failure
    Start 1: status.line
1/2 Test #1: status.line ......................   Passed    0.00 sec
    Start 2: text.width
2/2 Test #2: text.width .......................   Passed    0.00 sec

100% tests passed out of 2
```

（摘录咱们做了删节。）交互验收您得自己在终端里跑一遍：`./build/tui` 不带参数进交互模式，您按一下空格，画面就冻住了，状态字换成了暂停两个字，采样停了，读数那一行还留在原地，按方向键的时候通道和时间窗照样切换，等您再按一次空格，曲线就接着往前走了。

## 试坏再改回的实验

咱们冲 `!paused &&` 这道闸门下手，不过笔者看到的现象和直觉不太一样。笔者把它从 update() 里删掉，让 tick 来了无条件采样，重新构建完了再进交互模式，按了空格之后画面居然还是冻着的，读数一动不动地停在原地。道理咱们得回到 app 库的循环里找：暂停时 interval() 返回的是 0 毫秒，循环就不再自动发 tick 了，而 update() 照样收得到按键和改尺寸的事件，所以闸门删不删，采样都照旧停住了。笔者把删掉闸门的版本跑在 88x26 的伪终端里，表现也是同样的，按空格暂停之后的 600 毫秒里一帧都没进来，Q 退出的反应也照常。两版写法的差别得由咱们手动注入一个 tick 才看得出来，笔者为此另写了一个几行的小入口，构造好 Monitor 以后咱们按空格把它暂停，把 interval() 和样本编号给打印了出来，接着咱们再手动喂一个 tick 事件给 update()，删掉闸门的版本输出咱们贴在下面：

```console
$ ./variant
0 ms, sample=241
manual tick, sample=242
```

（咱们打印出来的间隔是 0 毫秒，起点是停在 241 的样本编号，咱们手动注入的 tick 把它推到了 242，涨的是编号，咱们的历史还是那 241 个。同样的注入要是喂给原版的话，编号就停在 241 不动了）

所以真正起作用的是 interval() 返回 0 的这道防线，咱们光靠它一个就能把采样停下来，`!paused &&` 在当前循环里其实是够不着的第二道保险。您看完把 `!paused &&` 放回去再构建，画面和您原来看到的一样冻结着，恢复之后曲线就接着往前走了，验收要过的其实就是这一关。

课外可选关卡 CP24 其实跟这一课同题，它要求的是按暂停状态返回零间隔或正常周期，同时保住键盘和鼠标的响应。正文里的 interval() 已经是这个写法，您拿它当补练正好。

下一课的正题在[仪表盘只剩三十列，保留什么？](48-narrow.md)里，咱们到时候看它怎么取舍。

咱们把本课的源码放在这里：<https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/47>
