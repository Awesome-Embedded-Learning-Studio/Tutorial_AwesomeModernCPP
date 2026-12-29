---
title: "50 · 仪表盘只剩三十列，保留什么？"
chapter: 8
order: 50
description: "把 TinyMonitor 从 68 列缩到 67 列，主图反而变宽了。沿着终端的行列数设计响应式布局，再用一列宽的窗口检查退出提示。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["49 · 暂停 TinyMonitor，为什么还能切换时间窗？"]
related: ["51 · 用伪终端检查退出后的屏幕和输入"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 50 · 仪表盘只剩三十列，保留什么？

笔者想请您做个有点奇怪的实验。回到 [TinyMonitor 的演示](49-monitor.md)，先暂停，选下面的 `68 × 15`。然后在宽度滑块上按一下左方向键，把终端缩窄一列。您猜左边那张主图会少掉几个点？

一个也没少，横着反倒多了 46 个。

刚才主图要让出 24 列，自己只剩 `68 - 24 = 44` 列。缩到 67 列以后，笔者干脆把右边的四张小图收起来，整行都给主图用。一来一回多出 23 个字符，每个盲文字符横着有两个点，这才多了 46 个。您刚才没动时间窗，数据也没换，变的只是每两个读数之间能隔多远。

## 三十列能给您留几行曲线

在自己写的程序里试试 `./build/tui --plain 30 8`，这会儿应该还只看得到 `Q 退出  请放大到 68x15`。让程序在窄窗口里继续画，改一改那个 68 和 15 不就成了？

咱们算算。宽版的主图这时只剩 6 个字符宽、3 个字符高。右侧温度那张小图的标题打算写在行号 `3 × 3 + 1 = 10` 上，可终端的行号到 7 就没了。就算画布替您裁掉了越界的字，留在屏幕上的东西也不大够用。

![按仪表盘输出重绘的三档布局，88 列时能看到右侧缩略图，30 列时保留主图，29 列时提示放大窗口](../images/lesson48-responsive.png)

如果这会儿您在看电流，笔者宁愿把整行都给电流曲线。要看电压，向下按一下就行。可要是连顶上那行「电流 mA」也省掉，您过一会儿再回头看，光凭这条波形能想起来刚才切到了哪一路吗？

还有两个字我舍不得删，就是「暂停」。读数半天没动，到底是电流一直很稳，还是您上回按过空格？这俩字一去，连笔者自己也得再按一下才能确定。

所以最上面留一行，放通道、读数、时间窗和采样状态。最下面留一行，把按键提示缩短。中间六行全画图，三十个字符横着排开，最后得到一块 60 × 24 的点阵。均值和峰值这一回让了位置。要是您拿这个仪表专门查峰值，我倒建议您试着匀出一行来把它放回去，看看五行高的图够不够用。

## 什么时候该换一种摆法

在 GUI 里，随可用空间改变内容的排法，叫作**响应式布局**。刚才从 68 列挪到 67 列，画面换了一种排法，这个分界处就叫作**断点**。您在网页上也能碰见[按宽度和高度选择样式](https://web.dev/learn/design/media-queries)的做法。今天决定布局的是程序能用的终端行列数，同一台电脑，把两个终端并排放着就可能各画各的。

注意，68 列并不是盲文绘图的下限。让主图至少有 44 列，多留 24 列给边距和右侧那一栏，这是笔者给宽版选的尺寸。高度也得看，您试试把宽度调到 88 列，高度却只留 8 行。右侧那些小图还是放不下，照样得请它们让地方。

在 `~/my-tui` 里新建 `responsive.hpp`，跟 `monitor.hpp` 放在一起。画图、存取样本的那几份头文件照旧用，连原先的宽版也留着。下面这段只管决定在什么尺寸下画什么：

```cpp
#pragma once
#include "monitor.hpp"

struct Responsive : Monitor {
    tui::Canvas frame(tui::Size s) const {
        if (s.cols >= 68 && s.rows >= 15) return Monitor::frame(s);
        tui::Canvas c(s.cols, s.rows);
        if (s.cols < 30 || s.rows < 8) {
            c.put(0, 0, "Q 退出  请放大到 30x8");
            return c;
        }
        auto data = probes[channel].recent(windows[window]);
        c.put(0, 0,
              std::format("{} {}  {}s  {}", labels[channel], data.back(), windows[window],
                          paused ? "暂停" : "模拟"));
        tui::Dots dots(c, 0, 1, s.cols, s.rows - 2);
        tui::line(dots, data, 100);
        c.put(0, s.rows - 1, "↑↓通道 ←→时窗 空格暂停 Q退出");
        return c;
    }
};
```

上面两个条件一个用 `&&`，一个用 `||`。您可以把手指放在两行代码中间，代入 67 列、15 行，宽度不够，不能走宽版。可宽和高都够画窄版，第二个判断也越过去了。代入 88 列、7 行，头一关缺高度，走到第二个判断，还是因为高度不够，只好写下提示就返回。

您找一找这段代码里哪儿把 `channel` 清成了 0。没有吧？连 `window`、`paused` 和 `probes` 也都没改。程序只是在同一个 `Monitor` 的状态上换了个画法。假如每次缩窗都新建一个 `Monitor`，您才收到的那几笔读数可就白等了，构造函数又要从第 241 笔给您看起。

## 同名的两个 frame，究竟调用哪一个

请把 `main.cpp` 换成下面的内容：

```cpp
#include "responsive.hpp"

int main(int argc, char** argv) {
    Responsive monitor;
    return tui::run(monitor, argc, argv);
}
```

您把 `app/run.hpp` 翻出来，`run` 的第一个形参是 `View&`。这里交进去的 `monitor` 声明成了 `Responsive`，所以 [C++23 的模板实参推导](https://en.cppreference.com/w/cpp/language/template_argument_deduction.html)会让 `View` 取到 `Responsive`。`view.frame(size)` 先找到派生类里的同名函数。要画宽版时，笔者还得明写 `Monitor::frame(s)`，才能请原来的函数出来。

::: warning 换成基类引用会怎样？
`Monitor::frame` 没有声明成[虚函数](https://en.cppreference.com/w/cpp/language/virtual.html)。您要是临时写一句 `Monitor& base = monitor;`，再把入口里的调用换成 `tui::run(base, argc, argv)`，这回推导出来的 `View` 就是 `Monitor`。对象没换，30 列下的输出却会退回到「请放大到 68x15」。您可以用下面的命令比较两次输出，记得再把入口改回来。
:::

## 先别急着拖终端窗口

有 `--plain` 在，笔者想看多大的窗口，直接写两个数就行。尤其是只差一列的时候，用鼠标把窗口拖得那么准还挺费事。

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 88 26
```

宽版仍然交给原来的 `Monitor`。您可以拿[上篇那张终端截图](./49-monitor.md#把空格按下去-再把判断暂停的代码去掉)来对照，右侧的四条小图还在。接下来请您把画布缩到 30 列、8 行。

```bash
./build/tui --plain 30 8
```

![命令下面的八行窄版预览，电流仍是 77 mA，右边的缩略图已经收起来了](../images/terminal/narrow.png)

您数数看，明明说好留六行给图，紧挨着标题的那一行怎么是空的？这里纵轴上限仍是 100，眼前这段数据的峰值才 78。代回[折线的纵坐标公式](48-gaps.md)，最高点落在点阵行号 `22 × 23 / 100` 的整数部分，也就是 5。头一个字符行只管点阵行号 0 到 3，还真没一个点能落到里面。那行空白也是图的一部分。

下面两次只摘第一行。先把宽度收掉一列：

```bash
./build/tui --plain 29 8
```

```text
Q 退出  请放大到 30x8
```

现在您只给笔者一列呢？

```bash
./build/tui --plain 1 8
```

```text
Q
```

这就是笔者要把 `Q` 放在提示最前头的缘故。换成「请放大到 30x8，按 Q 退出」，第一个「请」就要占两列，画布在第一格已经放不下它，后面的 `Q` 更没机会露面。

## 窗口大了，程序怎么还在画窄版

您可以暂时注释掉 `Responsive::frame` 里返回 `Monitor::frame(s)` 的那一行。把程序重新构建出来，再给它足够大的地方：

```bash
cmake --build build --target tui
./build/tui --plain 88 26
```

摘录头尾两行，中间的图略去：

```text
电流 mA 77  12s  模拟

……
↑↓通道 ←→时窗 空格暂停 Q退出
```

曲线照样随窗口伸展，可右侧小图没回来，连均值和峰值都没回来。因为尺寸只影响了 `Dots` 能拿到多少个格子，选择宽版的那行代码已经让您拿掉了。把它恢复，再构建一次。

最后还是得拖一回窗口。刚才每次 `--plain` 都重新启动了程序，看不出来换版式时有没有把状态弄丢。请您不带参数运行 `./build/tui`，按空格暂停，选电压、24 秒，在宽版里记下编号。缩到 30 列、8 行，看看顶上还留下了什么。

![30 列 8 行的交互窗口里，电压曲线用青色绘制，标题保留 24 秒时间窗和暂停状态](../images/terminal/compact.png)

这张图还看得出咱们选了电压、24 秒，也确实停着，唯独编号没地方写了。把窗口缩到只剩提示，再拉宽，看看通道、时间窗和编号是不是还跟刚才一样。趁着提示还在的时候也可以按一下方向键，再拉宽看它听没听见。

如果您的终端允许缩到一列，就把窗口缩到只露出 `Q`，再按它退出。命令行回来了，您刚才留意光标重新出现了没有？要是以后每改一回代码都得亲眼看一回，笔者怕自己哪天就忘了。接下来请[伪终端替咱们检查退出时的屏幕和输入](../09-integration/51-restore.md)，被检查的还是这个 `Responsive`。

对照源码：[`main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/main.cpp)、[`responsive.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/responsive.hpp)。
