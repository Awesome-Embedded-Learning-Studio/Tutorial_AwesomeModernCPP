---
title: "松手提交还是按 Esc 撤销？"
chapter: 6
order: 34
description: "CppTUI 第 34 课：新建 ui/slider.hpp，按下记下起点，松手提交当前值，Esc 撤销回起点，闭区间端点 0 与 100 都落得进去"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["用一个字符画出上下两盏灯"]
related: ["给 TinyBoard 排出一张配置表单"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 松手提交还是按 Esc 撤销？

[用一个字符画出上下两盏灯](33-half-block.md)咱们拿半块字符省了一半的行数，轮到控件了。现在咱们回到 `~/my-tui` 工程里，接着补常用的控件，这一课补的是滑块。它的按住拖动比点按钮难缠，难就难在松手的那一刻，咱们得说清两件事，当前的值算不算提交，半路想反悔了怎么办。咱们的答案是两条路分开走：拖动期间咱们让值跟着指针走，松手那一刻咱们按松手位置的坐标重算出当前的值，把算出来的这个数定下来提交，您就算拖到轨道外面才松手，提交的也是按松手位置算出的值。想反悔的话就按 Esc，值会退回按下那一刻的数。练习 CP14 练的正是把松手和撤销当成两件事分别处理。咱们的环境还是 Linux 加 GCC 16.2.1，环境从零搭起的步骤在[从空文件夹写出一行通道状态](../01-terminal/01-first-line.md)里，您刚把 WSL 跑起来的话接着练正好。

## 新建 ui/slider.hpp

咱们在 `ui/` 目录下新建 `slider.hpp`，全文是这样的：

```cpp
#pragma once
#include "buttons.hpp"

namespace tui {
struct Slider {
    int value = 20;
    std::optional<int> start;

    bool input(const Event& e, Rect box) {
        if (start && (e.text == "\x1b" || e.kind == Event::resize)) {
            value = *start;
            start.reset();
            return true;
        }
        if (e.text == "\x1b[D" || e.text == "\x1b[C") {
            value = std::clamp(value + (e.text == "\x1b[D" ? -1 : 1), 0, 100);
            return true;
        }
        if (e.kind != Event::pointer || box.w < 2) return false;
        auto p = e.mouse;
        if (p.action == Pointer::down && box.contains(p.x, p.y)) start = value;
        if (!start || p.action == Pointer::wheel_down || p.action == Pointer::wheel_up)
            return false;
        value = 100 * std::clamp(p.x - box.x, 0, box.w - 1) / (box.w - 1);
        if (p.action == Pointer::up) start.reset();
        return true;
    }
    void paint(Canvas& c, Rect box) const {
        if (box.w < 2) return;
        c.put(box.x, box.y, std::string(box.w, '-'));
        c.put(box.x + value * (box.w - 1) / 100, box.y, "#", 36);
    }
};
}  // namespace tui
```

`Rect`、`Event`、`Pointer` 都是 `ui/buttons.hpp` 里现成的，咱们只管用。状态就 `value` 和 `start` 两个成员：`value` 的初值给 20，`start` 是个装起点的 `std::optional<int>`，按住的时候咱们把按下那一刻的值记进去，它空着就说明咱们没在拖。撤销的分支单独放在最前头：`start` 在手的时候收到了 Esc 或者窗口尺寸变化，咱们就把 `value` 放回 `*start` 再把 `start` 清掉。咱们把 resize 也算进去，是因为拖到一半窗口变了，旧的坐标全不可信，退回起点才是最稳的。没在拖的时候收到了 Esc，这里的 `input` 返回假，返回假的意思只是告诉调用方，这个按键滑块是不管的，而本课的外层事件循环只在 `Q` 或者 Ctrl+C 的时候才退出，所以空闲按下的 Esc 落下去没有任何着落，画面也就不会有动静了。方向键的分支用 `std::clamp` 把范围定死在 0 到 100，闭区间就是两端都取得到的意思。您不碰鼠标也能调：方向键往左敲是减一，而往右敲是加一。

指针的后半段里有一个分界值得您留意：`box.w < 2` 时直接返回假。您把轨道宽度代成 1 试试，换算式里的分母 `box.w - 1` 就成了 0，所以这道检查提前返回了假，拿一格的绘制换掉一次除零。按下的时候，只有指针落在框里咱们才把 `start` 记上，这是沿用了第 29 课[在加一上按下，在清零上松手](29-capture.md)里按钮按下记捕获的那套办法，之后的移动和松手就都归这个滑块管。值的换算把 `p.x - box.x` 夹在 0 到 `box.w - 1` 之间再乘 100 除回去，指针拖到了轨道外也一样有数，夹在最左的就是 0，夹在最右的就是 100，端点的闭区间就在换算式里兑现。代价也是整数除法带来的，咱们把两边分开数。鼠标这一侧咱们只有 21 格可拖，您从最左拖到最右，咱们看到的值就按 5 从 0 一步步加到了 100。绘制那一侧反过来了，咱们是把 101 个整数映射到 21 格上，多数的格子挤着好几个值，精度换的是不用浮点。滚轮的动作直接返回假，这一课咱们不碰滚轮，省得拖拽的状态被滚轮搅乱。`paint` 画的是一条横线，再按同一个换算把 `#` 放在 `value` 该在的格子上，画和算共用的是同一份公式，屏上看到的和内部存的就是同一个数。

## 替换 main.cpp

咱们把工程根目录的 `main.cpp` 整份换成下面这几行：

```cpp
#include "ui/slider.hpp"

struct Demo {
    tui::Slider slider;
    tui::Rect box{1, 2, 21, 1};
    std::chrono::milliseconds interval() const { return {}; }
    bool update(const tui::Event& e, tui::Size) {
        slider.input(e, box);
        return e.text != "q" && e.text != "Q";
    }
    tui::Canvas frame(tui::Size size) const {
        tui::Canvas c(size.cols, size.rows);
        slider.paint(c, box);
        c.put(1, 0, std::format("{}%  Esc 撤销  Q 退出", slider.value));
        return c;
    }
};

int main(int argc, char** argv) {
    Demo demo;
    return tui::run(demo, argc, argv);
}
```

`update` 和 `frame` 这对接口还是事件循环 `tui::run` 定下的老样子，`main` 调的 `tui::run` 只是第 22 课那个入口，它解析完参数就转调 `interact` 去了，事件循环的实现住在第 21 课的 `app/loop.hpp` 里，工程里早就有了，咱们不用动它。轨道咱们摆在第 2 行第 1 列起，宽度给了 21 格，咱们在顶上一行用 `std::format` 把当前值印出来，Esc 和 Q 的提示也写在那儿，免得您拖到一半忘了怎么退。

## 编译跑一把

咱们在 `~/my-tui` 里照旧走三步：

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 32 5
```

咱们这边（GCC 16.2.1、Linux）configure 的检查输出略去，`--plain` 交出来的是这样（为方便您对照，行尾的填充空格咱们略去了）：

```text
 20%  Esc 撤销  Q 退出

 ----#----------------


```

终端里移动光标、上色的那些控制字节不会当普通文本出现，`--plain` 只是把画面降成纯字符方便咱们对照。真正的交互得跑 `./build/tui`，咱们建议您按下面的顺序亲手过一遍：在轨道上按下别松手，拖着往右越过轨道的末端再松手，顶上的数停在 100%，指针出了框值照样提交，是夹取公式把出界的部分折回了端点。再来一轮的话，您按下拖到半路再按 Esc，数退回按下前的那个值，撤销和提交两条路各走各的、互不掺和，Esc 退的只是您按下那一刻的数，想让值回到初始的 20，您点轨道的第 5 格也调得回去，重启一遍程序再从头演示只是可选的准备。请您连按几下左方向键，数从 20 一路减到了 0 还能接着敲，不会变成负的，闭区间把两头都堵住了。咱们在 `~/my-tui` 里跑 `ctest --test-dir build --output-on-failure`，`status.line` 管的是通道状态行，而 `text.width` 管的是文本宽度，两条旧测试也照常通过了，这一课没动它们验的东西。

咱们在伪终端里又试了一遍：在 20% 的位置按下鼠标，最后一次拖动只到了 50%，可咱们在轨道右侧的框外松了手，屏幕上显示的就成了 100%。您看 `input` 里判断 `Pointer::up` 的上一行，咱们还得按松手时的横坐标重算 `value`。`std::clamp` 把越过右端的坐标夹到了最右一格，算出 100 以后咱们才用 `start.reset()` 清掉起点。

要是您想改成松手才定数、拖动期间只画个预览，就得再添一个成员把拖动中的值和已提交的值分开存，改动的地方不少，值得您亲手试一遍，试过才知道这套设计省了什么。把宽 21 的轨道改成宽 101，再看整数除法的精度损失还剩多少。练习 CP14 在这儿等您：请您拿真实的顺序亲手过一遍拖动和撤销，比如您把音量从 20 拖过 50 一路到 70 然后松手，这一下其实已经提交了。下一次您拖到 90 再按 Esc，数退回的仍是 70，所以滑块只在手里攥着起点的那阵才消费撤销，您在框外松手也不算取消，您看到的还是当前值被提交下来。松手和撤销怎么分开写成两条路，写完跟咱们的 `slider.hpp` 对一对。下一节咱们进入 [TinyBoard 表单单元](../07-board/index.md)，给模拟开发板攒一份新的配置表单，芯片的型号要从列表里挑出一个，走的是单选，而外设的开关能同时勾上好几个，走的是复选，窗口小于 68×24 还得拦一下让您放大再进。

本课的源码咱们放在仓库的 `vol8-labs/cpptui/course/34` 目录里，您想对照整份文件就去这里：[本课滑块的完整源码](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/34)
