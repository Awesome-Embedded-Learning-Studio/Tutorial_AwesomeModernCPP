---
title: "24 · 高亮移走了，为什么通道还关着？"
chapter: 5
order: 24
description: "在 TinyScope 里关掉 MOSI，再把焦点移回 SCK。看看程序得记住什么，哪些信息画到屏幕上时再算就行。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["23 · 把一帧界面保存成纯文本"]
related: ["25 · 点击通道名还是分隔线？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 24 · 高亮移走了，为什么通道还关着？

上回[画四路波形](../03-canvas/17-signals.md)的时候，笔者请您把 MOSI 打开看一眼。为了开这么一路，您改了几处代码？

画波形的地方得改一处，原来在那里写着「通道已关闭」。还有一处在屏幕最上头，得把 `status(3, 4)` 改成 `status(4, 4)`。第二处要是忘了改，倒也不耽误看波形，就是您明明数出了四条线，程序坚持说只有三条。

这回咱们给这个小逻辑分析仪起个名字，叫 TinyScope。劳驾您在下面的演示里，趁着四路全开、高亮还在 SCK 上，依次按一下 ↓、空格、↑。先别碰别的键。

<CppTuiScope />

高亮又回到了 SCK。您现在再按一次空格，会把刚才关掉的 MOSI 打开吗？要是刚才只顾看波形，没留意左边发生了什么，您也可以把这几下操作录下来，再回放一遍。

## 一次只能指着一行，可我想关掉好几行呀

您看，这一回关掉的是 SCK，MOSI 可没跟着开。咱们要记住哪些通道关着，还得单独记住下一次空格会送给谁。后面这个接收键盘操作的位置，在图形界面里叫**键盘焦点**。这里把它画成行首的 `>`，所以即使有四个 `[x]`，也只会有一个 `>`。

笔者很喜欢拿这个小例子讲界面里的**状态**。您把窗口盖住一会儿，回头再请程序画一遍，它得记得您刚才对哪几路动过手。至于上一帧究竟在哪一列画了几个横杠，重画的时候再问 `wave` 就好了。

那顶上显示的通道数呢？也给它留个变量，空格每按一次就加一或者减一？

要是这样写，等鼠标也能关通道了，处理鼠标的地方还得记得改这个数。万一再加个「全部打开」，又多了一处。笔者宁愿每回画图的时候把那四个开关数一遍。这样的数叫**派生值**，手里的状态一确定，它的值也就定了。您去看 React 文档里[为什么不单独存一份全名](https://zh-hans.react.dev/learn/choosing-the-state-structure#avoid-redundant-state)，姓和名一拼就能得到的东西，跟咱们数开关是一样的道理。

## 让状态行自己数一数

请您回到 `~/my-tui`。咱们沿用[预览一帧画面](../04-events/23-preview.md)时写的 `app/run.hpp`，也留着 `wave.hpp`。在工程根目录新建 `scope.hpp`，下面是完整的文件。您读到 `update` 末尾时不妨找一找，哪一行负责把 4 改成 3？

```cpp
#pragma once
#include "app/run.hpp"
#include "wave.hpp"

struct Scope {
    int focus = 0;
    std::array<bool, 4> enabled{true, true, true, true};
    int split = 17;
    std::array<int, 4> colors{36, 33, 35, 34};

    std::chrono::milliseconds interval() const { return {}; }
    bool update(const tui::Event& e, tui::Size) {
        if (e.text == "\x1b[B") focus = (focus + 1) % 4;
        if (e.text == "\x1b[A") focus = (focus + 3) % 4;
        if (e.text == " ") enabled[focus] = !enabled[focus];
        return e.text != "q" && e.text != "Q";
    }

    int divider(tui::Size s) const { return std::clamp(split, 9, std::max(9, s.cols - 18)); }
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        if (s.cols < 27 || s.rows < 14) {
            c.put(0, 0, "Q 退出  请放大到 27x14");
            return c;
        }
        int edge = divider(s);
        c.put(0, 0, status(std::count(enabled.begin(), enabled.end(), true), 4));
        for (int i = 0; i < 4; ++i) {
            int y = 1 + i * 3;
            c.put(0, y, i == focus ? ">" : " ");
            c.put(1, y, enabled[i] ? "[x]" : "[ ]");
            c.put(5, y, tui::names[i], colors[i], edge - 5);
            for (int r = 0; r < 3; ++r) c.put(edge, y + r, "│");
            if (enabled[i]) tui::wave(c, edge + 2, y, i, colors[i]);
            else c.put(edge + 2, y, "通道已关闭");
        }
        c.put(0, 13, "↑↓ 选择  空格开关  Q 退出");
        return c;
    }
};
```

您在 `update` 里还真找不着。接到空格，程序只翻转 `enabled[focus]`。到了 `frame`，C++23 里的 [`std::count`](https://en.cppreference.com/w/cpp/algorithm/count.html) 才数出数组里有几个 `true`，把结果交给咱们最早写的 `status`。下面的勾和右面的波形也都读这个数组。于是您关掉一路，画面上有三处跟着变，处理空格的地方却只改了一处。

`focus` 从 0 数到 3，正好对应 `tui::names` 里的 SCK、MOSI、MISO 和 CS。这里认的是前面解码器交来的两串方向键字节。收到 `"\x1b[B"` 就往下走，到了 3 再走一步，`(3 + 1) % 4` 又回到 0。向上走的 `"\x1b[A"` 怎么反倒加了 3？您从 SCK 开始往下数三次，落脚的地方恰好就是向上绕回去的 CS。

再留意一下 `y = 1 + i * 3`。波形有高低两个电平，画两行，下面再空一行。即使关了 MOSI，MISO 也还在原处。笔者想让您来回开关一路信号，眼睛还能留在原来比较电平的位置。哪天您希望关掉四路中的三路，把剩下的一路放大，那就得让布局也参与进来了。

## 看着原来的那行 3/4 再按一次空格

现在把 `main.cpp` 换成下面的内容。`Scope` 在进入事件循环前就建好了，往后再画多少帧，用的都是这一个对象。

```cpp
#include "scope.hpp"

int main(int argc, char** argv) {
    Scope scope;
    return tui::run(scope, argc, argv);
}
```

在 `~/my-tui` 里构建，顺便把状态行和文本宽度的老测试跑一遍：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

那两项测试还没给这个逻辑分析仪按过键。咱们自己来，先拿一张初始画面作对照。

```bash
./build/tui --plain 48 14
```

再把终端调成 48 列、14 行，不带参数运行 `./build/tui`。您看，除了刚才那些字，现在还能按颜色把通道名和波形配起来了。

![TinyScope 刚启动时四路全开，箭头在 SCK 左边，右侧有四条波形](../images/terminal/scope.png)

把开头那串按键在终端里再按一遍。下面这张是按完 ↓、空格、↑ 以后截的。`>` 已经回到了 SCK，MOSI 旁边仍然是 `[ ]`，顶上写着 `通道  3/4`。

![焦点回到 SCK，MOSI 的勾已去掉，右侧那一路波形换成了「通道已关闭」](../images/terminal/scope-off.png)

再按空格，两路都关了，顶上变成 `通道  2/4`。想只把 MOSI 打开，您可以再按 ↓ 和空格，看看同样写着 `3/4` 的两幅画面，究竟哪儿不同。按 Q 退出。

::: warning 如果 CS 只能从上面绕过去
您可以暂时只把向下走那行的 `% 4` 改成 `% 3`，重新构建。一路按 ↓，刚到 MISO 就会跳回 SCK，偏偏这时按 ↑ 又能到 CS。两条路径对通道数的认识不一致了。试完请恢复 `% 4`，保留取余这一步，因为空格要拿 `focus` 当四个开关的下标。
:::

您可以对照参考工程的[通道视图](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/scope.hpp)和[程序入口](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/examples/lesson23.cpp)检查刚写的代码。

网页上的通道已经可以点，您刚写的程序还只认键盘。现在要把鼠标也接进来，笔者有点拿不准，MOSI 下面特意空出来的那一行，点在那里也算[点中了 MOSI 吗](./25-hit-test.md)？
