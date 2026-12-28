---
title: "高亮移走了，为什么通道还关着？"
chapter: 5
order: 23
description: "CppTUI 第 23 课：用一个整数记焦点行，给四条通道各留一份开关，空格关掉当前这路波形，再把打开的通道数改成从开关数组里数出来。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["把一帧界面保存成纯文本"]
related: ["点击通道名还是分隔线？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 高亮移走了，为什么通道还关着？

[把一帧界面保存成纯文本](../04-events/22-preview.md)那一课咱们给程序加了 `--plain` 和 `--ansi`，咱们把一帧画面存成纯文本拿去对照，所以预览的路走通了。不过回到示波器本身，还有个别扭的地方：画波形那一课的界面铺着三路波形，可是没有各自的开关，MOSI 是写死关着的，您想单独停掉 MOSI 看剩下的，其实做不到。这一课笔者陪您把它做出来：咱们给界面留一个行号当焦点，您按 `↓` 就把焦点挪到下一路，按空格就关掉这一路的波形，而 `↑` 再把它挪回来，每一路开还是关都各自记了一份，所以它们互不打扰。标题里那个疑问就是给这个功能准备的，高亮移走了之后，刚关掉的开关还留在原地，所以 MOSI 依旧关着。

## 焦点和开关为什么要分开存

动键盘之前咱们把要记的东西想清楚。焦点回答的是现在操作哪一路，一个整数就够用了，您按 `↓` 它就加一、按 `↑` 它就减一，走到头了还得绕回开头，所以代码里写的是 `(focus + 1) % 4`，`%` 的意思是取余数，3 加 1 得的是 4，而 4 除以 4 余 0，焦点就这么绕回了 SCK。开关回答的是每一路现在开没开，四路是各自独立的，所以咱们用一个装四个 `bool` 的 `std::array<bool, 4>`，把它全部初始化成了 `true`，程序一启动四路就全是亮的。要是您把焦点和开关混在一起存，关掉 MOSI 的同时焦点也被抹掉，回来时高亮就不知道该落哪儿了，所以关哪路和停在哪就成了互不牵连的两件事。

## 新增 scope.hpp，替换 main.cpp

这一课咱们继续在 `~/my-tui` 原工程里写，画波形和通道名那一课写下的 `wave.hpp` 一个字不用改，`app/run.hpp` 的交互骨架也还在原地。这回咱们把视图整个换成示波器，笔者新建一个头文件，把主程序也换掉了。

新的 `scope.hpp` 全文如下，咱们逐段贴出来看：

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

咱们逐段看。数据部分四个成员各管一件事：`focus` 记的是焦点行号，`enabled` 记的是四份开关，`split` 定的是左边名称区和右边波形区的分界列，`colors` 是这一课新挑的四个颜色编号，咱们给每一路各配了一个色号。`update` 里那两串 `"\x1b[B"`、`"\x1b[A"` 是方向键 `↓` 和 `↑` 的转义写法，终端按一下方向键发的就是三个字节，所以写成十六进制转义比贴原始字符清楚。`↓` 走的是加一取余，而 `↑` 没有减法取余的写法可用，加 3 等于的就是减 1，所以绕回去的方向也对上了。空格那行把焦点所在的这一路开关取反，`!` 的意思是逻辑非，开了就变关、关了就变开。`interval()` 返回的是零毫秒，框架就不申请定时刷新了，所以画面只跟着按键走。

`frame` 画的就是整个画面。窗口小到 27 列 14 行都放不下的时候，咱们只留一句提示让您去放大。正常的情况下，`status` 那一行是这一课的关键改动：打开的通道数不再手填，`std::count` 从 `enabled` 的开头一直数到结尾，数出几个 `true` 就说明几路是开着的，第二个参数 `4` 是总的路数，对应的也正是 `tui::names` 里的四路。往下的循环里每路占三行，第 0 列画的是焦点箭头，选中的是 `>`，没选中的就画一个空格把旧箭头盖掉，第 1 列画的是开关框，开着的是 `[x]`、关着的是 `[ ]`，接着写的是通道名。分隔线上竖着画的是三个 `│`，正好把三行都拦住了。哪一路的开关开着，咱们就照常调 `tui::wave` 画波形，关着的就在原处写上 `通道已关闭`，画布不管别的，所以这一行就安静下来了。

主程序 `main.cpp` 咱们替换成这样：

```cpp
#include "scope.hpp"

int main(int argc, char** argv) {
    Scope scope;
    return tui::run(scope, argc, argv);
}
```

咱们把 `main` 换完之后，剩下的就是把视图交给 `tui::run` 这一件事，带了参数它就走纯文本那一套，而不带参数就进交互模式。

## 实测

咱们在 `~/my-tui` 目录下构建：

```bash
cmake -S . -B build
```

```bash
cmake --build build --parallel 2
```

接着咱们跑测试：

```bash
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

咱们再跑纯文本预览，看一眼四路全开的模样：

```bash
./build/tui --plain 48 14
```

![按 48 列 14 行的预览逐格重绘，四条通道均已打开，焦点在 SCK，分隔线右侧显示波形](../images/lesson23-scope.svg)

状态行的 `4/4` 就是从 `enabled` 里现数出来的。交互那半笔者在伪终端里回放按键验过：跑的是 `./build/tui`，按 `↓` 把焦点挪到了 MOSI，高亮 `>` 落在了第二路，接着笔者按了一次空格，`[x]` 变成了 `[ ]`，右边的波形换成一格 `通道已关闭`，状态行也就掉成了 `3/4`。接着笔者按 `↑`，高亮就回到了 SCK 那一行，这一段笔者又补了一次空格一起回放，状态行就掉成了 `2/4`，关掉的就是 SCK 自己，MOSI 那一行的 `[ ]` 还留在原来的位置，而波形也没有回来。所以要把 MOSI 重新打开，照代码推算的话，您得把焦点挪回它那一行再按空格，焦点和开关各记各的，所以谁也冲不掉谁。

## 动手试一把

咱们来做一个能亲眼看到后果的实验。把 `update` 里 `↓` 那一行的 `% 4` 改成 `% 3`，重新编译了再跑，您按 `↓` 一路挪，焦点走到 MISO 之后就跳回了 SCK，所以光靠 `↓` 永远够不到 CS。`↑` 那一行笔者照代码推算了一遍，那里写着的还是 `% 4`，所以在 SCK 上按 `↑` 的时候，加 3 除以 4 余的是 3，焦点反而落到 CS 上去。因为这个改动只是让 `↓` 的余数变小，两处的取模都还在，`focus` 是不会越界的，改回 `% 4` 就一切照旧了。而要是干脆把取模整个删掉，`focus` 会一路涨过 3 的上限，`std::array` 用方括号越界取值是没有定义的行为，程序画出来的就可能变成乱码，甚至直接退出了，所以这类改动您试完记得改回来，别拿删掉取模的版本去跑真的输入。

## 本课小结与下一步

这一课咱们用一个整数存焦点、一个布尔数组存四份开关，`↓`、空格、`↑` 各管各的，咱们关掉一路波形的时候，画布就在原处写下了 `通道已关闭`，状态行的打开数也改成 `std::count` 从开关数组里现数，也不再手填了。下一步该轮到鼠标了：现在您点界面上的任何地方，程序都不知道点的是哪一格。下一课咱们就用画通道名和分隔线时算出的那些区域做命中判断，点了通道名就切换这一路，也看看分隔线左右的各一列到底归谁管。

本课源码：[`examples/lesson23.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/examples/lesson23.cpp)、[`scope.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/scope.hpp)。
