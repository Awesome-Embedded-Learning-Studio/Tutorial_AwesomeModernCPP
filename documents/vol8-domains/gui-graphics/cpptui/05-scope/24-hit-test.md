---
title: "点击通道名还是分隔线？"
chapter: 5
order: 24
description: "CppTUI 第 24 课：继承 Scope 重写 update，把鼠标按下换算成通道行号做命中判断，名称区点了能切换开关，分隔线那一列和波形区都不算。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["高亮移走了，为什么通道还关着？"]
related: ["拖到一半按 Esc，分隔线回到哪儿？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 点击通道名还是分隔线？

[高亮移走了，为什么通道还关着？](23-channels.md)那一课咱们给示波器装好了焦点和开关，按 `↓` 的时候高亮就挪下来了，按空格能关掉当前这一路的开关。不过键盘是唯一入口这点别扭：鼠标就摆在咱们手边，咱们想关掉 MOSI，还得数它排在第几行、而后再按几下方向键才行。这一课笔者陪您把鼠标接上，用画通道名和分隔线时算好的那片区域做命中判断，点通道名的时候，这一路的开关就跟着翻一次，咱们顺手也看看分隔线那一列本身归谁管。

## 屏幕坐标从哪来，画布怎么分格

终端报告鼠标位置用的是 SGR 转义序列，框架解码之后交给咱们的坐标已经是零基的，`x` 的范围是 0 到列数减一，`y` 的范围是 0 到行数减一，跟 `Canvas::put` 画格子用的是同一套数法，所以中间不用再加减一。咱们拿它对着上一课 `frame` 里画的格子数一遍，区域就清楚了：第 0 行是顶部的状态行，四路通道占了第 1 行到第 12 行，每路占了三行，第 13 行是底部的帮助行。左半边写的是第 0 列到分隔线前一列，放的是焦点箭头、开关框和通道名，分隔线那一竖列画的是三个 `│`，再往右就全是波形了。咱们能点的那片就是名称区，别的格子各有各的用途。

## 新建 click.hpp，替换 main.cpp

这一课咱们还在 `~/my-tui` 原工程里写。上一课的 `scope.hpp` 一个字不改接着用，键盘的那套逻辑全靠它，所以咱们新建一个头文件把鼠标包在外面，再把主程序换成新的视图。

`click.hpp` 的全文咱们放在下面，您可以整个复制过去：

```cpp
#pragma once
#include "scope.hpp"

struct ClickScope : Scope {
    bool update(const tui::Event& e, tui::Size size) {
        const auto& m = e.mouse;
        if (e.kind == tui::Event::pointer && m.action == tui::Pointer::down && size.cols >= 27 &&
            size.rows >= 14 && m.x < divider(size) && m.y >= 1 && m.y < 13) {
            focus = (m.y - 1) / 3;
            enabled[focus] = !enabled[focus];
            return true;
        }
        return Scope::update(e, size);
    }
};
```

咱们把 `main.cpp` 换成这样：

```cpp
#include "click.hpp"

int main(int argc, char** argv) {
    ClickScope scope;
    return tui::run(scope, argc, argv);
}
```

咱们逐段看。`ClickScope : Scope` 是公开的继承，基类的成员和 `frame` 原样带了过来，子类只重写 `update` 一个函数就够了。开头那句 `e.kind == tui::Event::pointer` 守的是事件的种类，事件分成了键盘和鼠标两类，上一课的键盘分支靠 `e.text` 认方向键和字母，而鼠标事件的 `text` 是空的，要是咱们不分种类直接往下走，一串鼠标字节就会掉进键盘分支里被当成按键处理了。守卫拦下了事件种类之后，还要求按下的是 `m.action == tui::Pointer::down` 这个动作，也就是说咱们只在按下去那一下动手，松开和拖动的途中都不算，所以点一下正好切换一次。剩下的条件就都在圈范围了：窗口比 27 列 14 行还小的时候，画布上就只剩一句放大提示了，就没通道可点了。`m.x < divider(size)` 把命中区限在了名称区，`divider` 就是上一课画的分隔线列号，点在那一列本身是不算数的，而它左边那一列就还在名称区的范围里，右边的波形区就更不算了。`m.y >= 1 && m.y < 13` 排掉了顶部状态行和底部帮助行，中间剩下的正好是四路通道的 12 行。

真正干活的就两句。`(m.y - 1) / 3` 做的是整数除法，余数直接丢掉了，12 行按每路 3 行压回 0 到 3 的范围，点的是哪一路，`focus` 就落到哪一路上了，接着咱们取反这路的开关。往下的 `return true` 告诉框架画面变了该重画。条件不齐的事件呢，咱们原样交回 `Scope::update`，所以 `↓`、空格、`Q` 这些键盘操作也就跟上一课一模一样了。

## 实测

咱们回到 `~/my-tui` 目录下构建：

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

然后咱们再跑纯文本预览，确认界面没被咱们动过：

```bash
./build/tui --plain 48 14
```

![按 48 列 14 行的预览逐格重绘，四条通道均已打开，焦点在 SCK，分隔线右侧显示波形](../images/lesson23-scope.svg)

鼠标那半笔者在伪终端里回放按下事件验过了。第一段回放笔者拿方向键和空格把 MOSI 关掉，而后再点 MOSI 名称区，`[ ]` 就在笔者眼前变回 `[x]`，状态行也跟着回到了 `4/4`。第二段回放笔者点了一下 SCK 名称区，这一下 `[x]` 就变成了 `[ ]`，状态行跟着掉成了 `3/4`，高亮箭头也跟着落到这一路上了。另有一段回放笔者在 SCK 名称区紧挨分隔线的那一列连点两次，它暗了又亮回来了。分隔线那一竖列笔者也点了，界面倒是没一点动静，点了波形区同样没动静，可见命中区确实就只有名称区这一片了。

## 动手试一把

咱们来做个能亲眼看到后果的实验。把条件里的 `m.x < divider(size)` 改成 `m.x <= divider(size)`，咱们重新编译再跑一遍，这回咱们点分隔线那一竖列，通道也跟着开关了。多出来的等号把分隔线列划进了命中区，可那一列画的是 `│`，您看着是条线，程序却把它当通道名处理了，点一下线就把波形关掉了，界面立刻就说不清哪片归谁了。改回 `<` 以后就一切照旧了，这个改动只动了一个符号，您试完了记得还回去。

## 本课小结与下一步

这一课咱们继承了上一课的视图，只在 `update` 里加了一个鼠标分支，用画图时算好的分隔列号和三行一路的格子，把按下的坐标换算成了通道号，点了名称区就能切换这一路，分隔线列和波形区都留在了外面。下一步该让分隔线动起来了：按下时咱们记下是谁在接收这次拖动，移动的时候只有它跟着走，松手的时候核对位置，下一课咱们再把按 Esc 撤销回原位的这一步补全。

本课的源码咱们放在 GitHub 上，想对照的话可以去看：

本课源码：[`click.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/click.hpp)、[`examples/lesson24.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/examples/lesson24.cpp)。
