---
title: "用 Tab 和回车操作 TinyCounter"
chapter: 6
order: 30
description: "CppTUI 第 30 课：给 TinyCounter 接上 Tab 前进、Shift+Tab 反向绕回与回车触发，按下时点击顺便挪焦点"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["在加一上按下，在清零上松手"]
related: ["多加一个按钮，剩余的宽度怎么分？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 用 Tab 和回车操作 TinyCounter

[上一节咱们在加一上按下、在清零上松手](29-capture.md)之后，咱们给工程接上了鼠标捕获，按下去做命中、松手了才触发，可键盘上只剩 a、z 这俩各管各的快捷键。桌面程序里其实还有另一套习惯，靠的是焦点移动。Tab 的作用是沿控件把焦点往前挪，而 Shift+Tab 反着走，回车触发当前停着的那个。咱们就在同一个 `~/my-tui` 工程里把它补上。有个绕不开的现状得摆在明处：咱们的按钮行只有加一和清零两枚，所以前进和后退都得落到这两枚上，等下您会看到画面上分不出来，这也是结尾练习的题目。

## 新建 tiny_counter.hpp

上一课的 `click_counter.hpp` 与 `ui/` 目录一个字不动，咱们在工程里新建 `tiny_counter.hpp`，全文给您贴在下面：

```cpp
#pragma once
#include "click_counter.hpp"

struct TinyCounter : ClickCounter {
    std::size_t focus = 0;

    bool update(const tui::Event& e, tui::Size s) {
        auto n = row.children.size();
        if (e.text == "\t") focus = (focus + 1) % n;
        if (e.text == "\x1b[Z") focus = (focus + n - 1) % n;
        if (e.text == "\r") row.children[focus]->action();
        if (e.kind == tui::Event::pointer && e.mouse.action == tui::Pointer::down) {
            for (std::size_t i = 0; i < n; ++i) {
                if (row.children[i]->box.contains(e.mouse.x, e.mouse.y)) focus = i;
            }
        }
        return ClickCounter::update(e, s);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = Counter::frame(s);
        auto r = row.children[focus]->box;
        c.put(r.x, r.y - 1, "▼", 36, r.w);
        c.put(1, 6, "Tab 选择   Enter 确认");
        return c;
    }
};
```

三个按键的字节值得咱们逐个认一遍。Tab 在事件里就是单个的 `"\t"` 字节，Shift+Tab 却是 `"\x1b[Z"` 这样的三个字节，它是 Esc 开头、后接 `[Z` 的一串功能键序列，终端把整串当作一次按键送了上来。这还是上一课反复提过的那件事：控制字节是不能当普通文本往画面里摆的，所以它们只拿来跟 `e.text` 比对。回车在多数终端里送来的是 `"\r"`，收到就把焦点所在的按钮回调一次。反向绕回的那行多减一、多加 n 再取模，目的就是让结果落回 0 到 n-1 的范围，这样的写法在 focus 已经是 0 时也能正确绕回末尾。

焦点本身是 `TinyCounter` 自己的一个下标，咱们不把它存进 Button。代价也随之而来，咱们得保证这个下标永远指着一枚真实存在的按钮。这样的保证靠按钮行非空撑着，Row 从咱们把它摆进工程那天起就一直带着加一和清零，按钮行的 n 至少是 1，所以取模的时候不会除零。哪天您写了运行中清空按钮行的逻辑，就得重新有人来守这个不变量了。

鼠标这边其实跟焦点打通了半条路：咱们按下时顺手把焦点挪到按中的按钮上，▼ 的标记跟着画过去，咱们按回车也能接着触发它。可触发这件事依旧全权归上一课的松手逻辑管，按下的时候只挪焦点、并不回调，按住拖走再松手的话照旧两边都不触发。两套输入共用的是同一个焦点下标，谁也不劫谁的活，这正是把 focus 放在容器这一层、不塞进按钮里的好处。

画面上的焦点得看得见。咱们让 `frame` 从 `Counter::frame` 拿到底稿之后，取出焦点按钮的 `box`，在按钮上沿的左端画一枚青色的 ▼，底行也顺带添了一句提示。▼ 占用的是按钮上方的空行，咱们数一下就知道按钮行上方还空着一行，所以挤不挤别的元素，跑一把您就知道了。

## 替换 main.cpp

咱们把入口里的 `ClickCounter` 换成 `TinyCounter`，整份文件替换成下面的几行就行：

```cpp
#include "tiny_counter.hpp"

int main(int argc, char** argv) {
    TinyCounter counter;
    return tui::run(counter, argc, argv);
}
```

## 编译跑一把

咱们在 `~/my-tui` 里照旧跑三步：

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 52 8
```

咱们看到的输出如下（`--plain` 之下那些移动光标、设颜色的控制字节不会以普通文本出现，画面里只留下了字符本身）：

```text
 计数  0
 ▼
 [ 加一 ]   [ 清零 ]

 a 加一   z 清零   Q 退出
 Tab 选择   Enter 确认
```

咱们跑出来的画面里，▼ 正罩在加一的正上方，提示行出现在第 7 行的位置（代码里 `put` 的 6 是零基行号），原来的布局没被挤乱。咱们在构建目录里跑 `ctest --test-dir build --output-on-failure`，两条旧测试照常都通过了，说明这一课没碰它们盯着的通道与文本宽度。真正的正戏是交互跑 `./build/tui`：您按几下 Tab，咱们看 ▼ 在两枚按钮之间跳，按回车数字就跟着动了，用鼠标点一下清零的话，▼ 就立刻跟着挪了过去，再按回车就归零了。

到这里请您看着画面做个判断：光看 ▼ 的位置，按了 Tab 之后它是向前挪的还是向后绕的？只有两枚按钮的情况下，前进一格和后退一格其实落在同一处，画面是一模一样的，答案也就分不出来了。想把这俩方向分别看清楚的话，咱们就得凑够三枚按钮，这正是结尾练习请您动手的事。下一节咱们接着加一枚加十，顺带把固定的布局换成弹性分栏，剩余的宽度按份数分。

只有两个按钮时，往前走一步和往后走一步都会选中另一个。请您临时加上第三个按钮，把焦点放在第一个按钮上，按 Shift+Tab，检查焦点能不能绕回最后一个。再按 Tab，焦点应该回到第一个。

本课源码：[`examples/lesson30.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson30.cpp)、[`tiny_counter.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/tiny_counter.hpp)。
