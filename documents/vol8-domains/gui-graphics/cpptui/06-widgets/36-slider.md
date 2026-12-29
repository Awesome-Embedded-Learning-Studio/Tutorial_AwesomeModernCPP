---
title: "36 · 松手提交还是按 Esc 撤销？"
chapter: 6
order: 36
description: "用 21 格的轨道表示 0 到 100，比较鼠标拖动和方向键微调，再看最后一次移动、松手和取消各自决定了什么。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["35 · 用一个字符画出上下两盏灯"]
related: ["37 · 给 TinyBoard 排出一张配置表单"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 36 · 松手提交还是按 Esc 撤销？

您有没有试过拖着播放器的进度条找一句没听清的话？笔者要是请您把鼠标指针从头到尾都放在那条细线上，偏出去一点，松手就从原来的地方接着播，估计用不了几回您就不想拖了。

可上回咱们写[按钮](./31-capture.md)时，偏偏费了不少心思，让您把鼠标拖出去以后松手，按钮就不再触发。换成滑块，笔者却想让指针离开轨道也能接着拖，甚至拖过头再松手也算数。真不想要刚才那个数，按 Esc 撤销。

同样是按住鼠标往外拖，怎么到了这儿就改主意了？

## 在轨道外面松手，横坐标还有用

「加一」按钮要回答的是您还想不想按它。滑块却要从指针的位置算出一个数。假设这是音量，您往右拖过了头，笔者还挺清楚您要什么，给到最大就好了。您把手稍微往下挪一点，横坐标还在，照样可以用来算音量。

那就只在按下的时候检查横竖两个坐标。您得先按中这条轨道，接下来的横坐标才归它管。跟 [TinyScope 的分隔线](../05-scope/26-splitter.md)一样，按下之前的值要保存一份。不过有个细节，音量刚好是 0 的时候，咱们也得能撤回到 0。

在 `~/my-tui` 里新建 `ui/slider.hpp`，用上按钮那会儿写的 `Rect`。您可以先顺着 `start` 这个成员看，什么时候给它填值，什么时候又清空它。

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

`start` 用的是 [`std::optional<int>`](https://en.cppreference.com/w/cpp/utility/optional/operator_bool.html)。在本工程的 C++23 下，`if (start)` 问的是里面有没有保存一个数。保存着 0 也算有值，和 `start.reset()` 以后的空状态很好分辨。要是拿 0 兼做「没在拖」的记号，您把音量拉到最小，下一次可能就拖不起来了。

您再看 `start = value` 后面，没有立刻返回。按下那一刻就会按新坐标改 `value`，所以您不用找准 `#` 再拖，直接点轨道中间也能跳到一半。往后每收到一次移动，就继续更新。松手的那条消息也算一次，算完才清空 `start`。滚轮不参与。

中途收到了 Esc 或窗口尺寸变化，开头那个分支会恢复原值，随即清掉 `start`。手还按着也没关系，等真正的松手消息到了，`!start` 会让它提前返回，不会把刚恢复的数又改回去。

## 21 格，为什么除以 20

请把指头放到一排 21 个格子的最左边。往右走一步是第二格，走多少步才到最后一格？20 步。程序里 `p.x - box.x` 数的正是走过的步数，所以最左边是 0，最右边是 `box.w - 1`。拿它乘 100，再除以 20，两端刚好是 0 和 100。如果您拿 21 作分母，拖到头也只有 95。

把这行倒过来看，画 `#` 时用的是 `value * 20 / 100`。那您把 20 调到 21，滑块动不动？20 对应 4，21 对应 4.2，格子里可没有 0.2 这么个位置。按 C++23 的[整数除法规则](https://en.cppreference.com/w/cpp/language/operator_arithmetic.html#Multiplicative_operators)，这里的非负结果去掉小数部分，还是 4。一直调到 25，`#` 才往右走一格。

鼠标在这条轨道上每挪一格，数值差 5。左右方向键走的是 `value` 加减 1 的分支，中间那几个数都能调到。为了让人知道刚才那一下按键到底有没有用，笔者打算把百分比也写出来。

::: warning 只有一格宽的轨道
宽度为 1，`box.w - 1` 就成了 0。`input` 在拿坐标做除法前会检查宽度，`paint` 也不画这么短的轨道。方向键分支在这道判断前面，所以即使不画轨道，键盘也能继续改数。您要是希望控件一隐藏就不再接收输入，还得让外面分发事件的人知道它已经隐藏了。
:::

## 按一下右方向键，看看哪儿先动

把刚才[画图标](./35-half-block.md)的 `main.cpp` 换成下面这个程序。轨道从 `(1, 2)` 开始，只有一行。`slider.input` 的返回值表示这个控件有没有处理输入，外层 `Demo::update` 的返回值却决定程序还要不要继续跑。您看，这里就不能直接把前者当作后者返回，否则敲一个滑块不认识的键，整个程序就退出了。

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

请在 `~/my-tui` 里运行：

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 32 5
```

初始值是 20%，`#` 左边有 4 个 `-`，所以它正好在轨道的第五格。运行 `./build/tui`，按一下 →，再数数看。

![按右方向键后数值已变成 21%，青色的滑块仍停在轨道第五格](../images/terminal/slider.png)

您现在用鼠标在 `#` 正中间点一下，猜猜百分比会不会变？这个格子从轨道左边数过来是第 5 格，鼠标把它换算回去就成了 20%。哪怕一点也没拖，键盘刚刚多调出来的那 1% 也没了。若想让按住滑块本身时不跳数，可以记下按下时的值，拖动时按走过的距离加减，只有点击空轨道才直接跳到指定位置。

您也可以按 ← 一直回到 0，再拖到中间，按住不放敲 Esc。松开鼠标，看看能不能留在 0。然后把音量拖到 70% 松手，第二回拖到 90% 再按 Esc。这回退到的是 70%，和启动时的 20% 已经没关系了。想回到 20%，点一下轨道的第五格就行。

## 最后一条移动消息明明只有 50%

笔者在伪终端里还试了一种不太容易用手做准的操作。从 20% 按下，最后一次移动只报到了 50%，松手时直接给了轨道右边框外的坐标。结果画面上是 100%。您回头看 `Pointer::up` 前面那一行，松手位置也拿去算了一遍，超出右端的部分由 [`std::clamp`](https://en.cppreference.com/w/cpp/algorithm/clamp.html) 限在了最后一格。要是看到 `up` 就清掉起点直接返回，这次就会错误地停在 50%。

按 Q 退出后，可以把 `box` 的宽度从 21 临时改成 101，重新构建，在至少 102 列的终端里再试一次。现在每个整数都有自己的位置了。试完恢复 21 列，重新构建。`ctest --test-dir build --output-on-failure` 里原来检查 `status.line` 和 `text.width` 的两项测试依然通过，拖动和撤销还要靠刚才那几次操作来查。

还有个地方笔者想跟您交代清楚。咱们这里说的「提交」，只是松开以后把原值忘掉，保留手上的 `value`。从按下开始，外面随时都能读到变化中的 `value`。拿它调音量，边拖边听正合适。要是拿来调一台仪器的采样频率，每挪一格就把新配置发给仪器，按 Esc 把屏幕上的数字改回来，仪器可不知道您反悔了。

您可以翻翻 [Qt 的 QAbstractSlider](https://doc.qt.io/qt-6.8/qabstractslider.html#tracking-prop)，它把拖动中的位置 `sliderPosition` 和数值 `value` 分开，允许关闭拖动期间的实时跟踪。咱们也可以在外面另存一份已经应用的值，让滑块只改屏幕上的预览，等用户确定后再把配置送出去。到了 [TinyBoard 的配置表单](../07-board/37-form.md)，除了调数字，还有芯片和外设要选。您希望每选一项就应用一次，还是看过整张表再一起决定呢？

对照源码：[`ui/slider.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/ui/slider.hpp)、[`main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/main.cpp)。
