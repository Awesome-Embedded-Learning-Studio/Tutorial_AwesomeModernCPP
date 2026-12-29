---
title: "31 · 在加一上按下，在清零上松手"
chapter: 6
order: 31
description: "两次都在清零上松手，屏幕也都显示 0。给回调加个计数，看看命中测试、鼠标捕获和按钮动作分别在什么时候发生。"
tags: [host, cpp-modern, intermediate, 回调机制]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["30 · 按钮归谁管，计数又归谁管？"]
related: ["32 · 用 Tab 和回车操作 TinyCounter"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 31 · 在加一上按下，在清零上松手

请您随便找个带按钮的桌面程序。哦，算了，万一您找了个「删除」按钮，笔者接下来的操作还真不大好交代。咱们就用下面这两个。

您在「加一」上按下鼠标左键，别松手。慢慢挪到隔壁的「清零」上，再松开。先看数字，两边的计数都还是 0。好，两个按钮都没点着。

等一下。刚才是多少来着？

也是 0。那笔者就算偷偷替您执行了一回清零，您从数字上看得出来吗？点一下「换成 7 再试」，看看同一次拖动会怎样。

<CppTuiCapture />

## 只给您松手的坐标，够吗？

把[上回画好的两个按钮](./30-ownership.md)放回 52 列、8 行的终端里。从 0 开始数，「加一」的矩形从 `(1, 3)` 开始，宽 10 格。「清零」从 `(12, 3)` 开始，一样宽。在第 11 列按下，正好落在两个按钮中间，谁也没按着。

假如终端刚刚告诉您，左键在 `(12, 3)` 松开了。请问，笔者是从「加一」挪过来的，还是在「清零」上老老实实点了一下？

您把 `contains` 写得再仔细也答不上来。那两次松手的位置可以分毫不差。要想分辨，咱们得在**按下**的时候就看一眼，记住按中的是哪一个。这个根据坐标找控件的过程，咱们在[给通道接鼠标](../05-scope/25-hit-test.md)的时候已经做过了，叫命中测试。上回按下就能改开关，这回笔者还想给您一次反悔的机会。

不妨按住「加一」再走一遍，挪出去，先别松手。您看，按钮亮起来的底色已经没了。那咱们现在能不能把记着的那个按钮也忘掉？

把鼠标挪回来试试。它又亮了。假如咱们在您挪出去的时候就把记录扔掉了，怎么知道这回该重新点亮它，还是有人恰好按着别的东西路过呢？

所以这里有两份寿命不一样的状态。`owner_` 记着这场操作从哪儿开始，一直到松手或取消都有效。而按钮的 `pressed` 管它眼下要不要画亮，您来回挪几次，它就能来回变几次。

## 鼠标到了隔壁，事件还给谁

咱们让最初按中的按钮继续处理后续的移动和松手。做 GUI 的朋友管这个办法叫**鼠标捕获**。您刚才试的网页里也有这么一行，笔者让按下的按钮调用了浏览器的 `setPointerCapture`。就算指针已经移到隔壁，浏览器仍会把这根指针后续的事件送给它。<RefLink :id="1" preview="捕获会改变后续指针事件的目标，直到释放捕获。" />

有意思的是，这样一来，再去问事件的目标是谁，问到的恰好是原来的按钮。为了在上面同时给您看「指针下方」和「捕获」，演示还得拿当前坐标另外查一次 `elementFromPoint`。<RefLink :id="2" preview="按相对视口的坐标，查找该点最上面的元素。" />

轮到咱们的程序，终端只上报鼠标动作和坐标。它哪里知道有个叫「加一」的按钮呀？所以这回由 `Press` 自己记。请在 `~/my-tui/ui/` 下新建 `press.hpp`，沿用原来 `buttons.hpp` 里的 `Row` 和 `Button`。

```cpp
#pragma once
#include "buttons.hpp"

namespace tui {
class Press {
    Button* owner_ = nullptr;

public:
    void cancel() {
        if (owner_) owner_->pressed = false;
        owner_ = nullptr;
    }
    void send(Row& row, Pointer p) {
        if (p.action == Pointer::down) {
            cancel();
            for (auto& b : row.children) {
                if (b->box.contains(p.x, p.y)) {
                    owner_ = b.get();
                    break;
                }
            }
        }
        if (!owner_) return;
        owner_->pressed = owner_->box.contains(p.x, p.y);
        if (p.action == Pointer::up) {
            Button* clicked = owner_->pressed ? owner_ : nullptr;
            cancel();
            if (clicked) clicked->action();
        }
    }
};
}  // namespace tui
```

您数数这里的 `contains`，出现了两回。头一回在循环里，只有按下时才去找按钮。第二回连循环都没有，拿刚才记下来的那一个矩形，问「我现在还在您里头吗」。在 `(1, 3)` 按下，在 `(12, 3)` 松手，第二回检查用的仍然是「加一」的矩形。结果是假，「加一」不执行。「清零」呢？它压根儿没收过这次按下。

还有个细节。假如终端没来得及报中间那一串移动，只给了按下和松手，这段代码还对不对？您沿着 `up` 走一遍，松手的坐标也会参加第二次检查，所以咱们不依赖最后一次移动恰好停在哪里。

::: warning 这里的 owner_ 不负责释放按钮
按钮仍由 `Row` 管理，`Press` 只是借用了一个地址。现在按钮都活到计数器退出。将来如果允许动态删除，销毁正在捕获的按钮之前得先取消捕获，等到销毁后再调 `cancel()` 就晚了，因为它自己还要去改 `pressed`。这里先把状态清好再调 `action()`，回调返回后也不再访问刚才那枚按钮。
:::

## 我已经按下去了，想取消呢？

有一种取消您刚才已经试过了，拖到按钮外面松手。还有一种是按 Esc。窗口大小变了，按钮也可能换地方，笔者宁愿请您重新点一次。请在工程根目录新建 `click_counter.hpp`：

```cpp
#pragma once
#include "counter.hpp"
#include "ui/press.hpp"

struct ClickCounter : Counter {
    tui::Press press;

    bool update(const tui::Event& e, tui::Size s) {
        if (e.kind == tui::Event::pointer) press.send(row, e.mouse);
        if (e.kind == tui::Event::resize || e.text == "\x1b") press.cancel();
        return Counter::update(e, s);
    }
};
```

`a` 和 `z` 还是交给 `Counter`。咱们在 `main.cpp` 里换一下入口：

```cpp
#include "click_counter.hpp"

int main(int argc, char** argv) {
    ClickCounter counter;
    return tui::run(counter, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 52 8
```

预览跟上回一模一样。咱们去掉参数运行 `./build/tui`，按七回 `a`。接着在「加一」上按下，先别松手。

![计数停在 7，加一已经反色，旁边的清零仍是深色底](../images/terminal/pressed.png)

您看，按钮已经亮了，数字可还没到 8。拖到「清零」上再松手，计数应该留在 7。再来一回，这次拖回来才松手，应该变成 8。最后按住「加一」敲 Esc，等按压的底色消失再松手，看看 8 还在不在。按 `Q` 退出。

## 让「清零」自己报个数

可笔者还惦记着开头那个 0。要是「清零」除了改数字，还要往文件里记一次操作，光是看见数字没变，咱们可不敢说文件也没动过。

所以在[单独的小实验](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/gesture.cpp)里，笔者给原来的清零动作外面多包了一层。每回进去，先给 `clears` 加一，再调用原来的动作。请在仓库的 `code/volumn_codes/vol8-labs/cpptui/ch06-widgets` 里运行下面两行。它还借用了后面要写的布局，您自己那份工程现在不用加这个文件。

```bash
g++ -std=c++23 -I. examples/gesture.cpp -o /tmp/tui-gesture
/tmp/tui-gesture
```

编译完，您在哪个目录里都能用 `/tmp/tui-gesture` 启动它。笔者这回是在仓库根目录里运行的，所以提示符里多了个分支名。请看输出的前四行。前两回都在清零上松手，头一回从加一拖来，第二回直接按在清零上。后两回从 7 开始，最后一回又拖回了加一。下面三行 `cols`，等[给按钮分宽度](./33-flex.md)的时候再看。

![同样是 0 变成 0，头一回清零调用数为 0，第二回为 1。后两回分别是 7 变成 7 和 7 变成 8](../images/terminal/gesture.png)

现在咱们能指着头两行说，哪一次真的执行过清零了。您要是把 `send(Pointer::move, 12)` 删掉再跑，松手时的判断还在，四行数字也应该原样留下。

接下来请把鼠标放到一边。您按 `a` 和 `z` 知道自己选的是谁，可要是键盘上只给您一个回车，程序该去找哪个按钮的 `action()`？咱们给它[加上键盘焦点](./32-counter.md)。

::: details 对照参考工程
[按压状态](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/ui/press.hpp)、[接入计数器](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/click_counter.hpp)、[程序入口](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson29.cpp)。
:::

<ReferenceCard title="在浏览器里重做一次实验">
  <ReferenceItem :id="1" author="MDN" title="Element: setPointerCapture()" url="https://developer.mozilla.org/en-US/docs/Web/API/Element/setPointerCapture" />
  <ReferenceItem :id="2" author="MDN" title="Document: elementFromPoint()" url="https://developer.mozilla.org/en-US/docs/Web/API/Document/elementFromPoint" />
</ReferenceCard>
