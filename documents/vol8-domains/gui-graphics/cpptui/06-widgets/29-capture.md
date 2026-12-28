---
title: "在加一上按下，在清零上松手"
chapter: 6
order: 29
description: "CppTUI 第 29 课：按下时做命中，把移动与松手交给被按中的按钮，按住加一拖到清零松手两边都不触发"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["按钮归谁管，计数又归谁管？"]
related: ["用 Tab 和回车操作 TinyCounter"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 在加一上按下，在清零上松手

上一课的[按钮归谁管，计数又归谁管？](28-ownership.md)里咱们把按钮收进了 Row 容器，理清了谁拥有谁，可触发靠的还是键盘。现在咱们还在同一个 `~/my-tui` 工程里动手，这回要接上的是鼠标，要回答的还是第 28 课结尾提的那一下：您在加一上按下，再拖到清零的位置上松手，这一下该算谁的？桌面程序给的答案是捕获：按下的一刻就做一次命中，找出被按中的控件，之后的移动与松手都只交给它，其余控件咱们就不让它们参与了。咱们照这个思路写，结尾您会看到那一下两边都不触发。

## 新建 ui/press.hpp

`counter.hpp` 与 `ui/buttons.hpp` 咱们一个字都不动，要在工程里新建的是 `ui/press.hpp`，全文给您贴在下面：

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

`Press` 咱们数下来只有一个成员 `owner_`，它的类型是 `Button*`，它借用的是按钮，并不拥有按钮的所有权，所有权 Row 上一课已经用 `unique_ptr` 收走了。指针事件进来的时候，`send` 咱们给它分两头处理：`down` 到来时咱们调用 `cancel` 抹掉旧的状态，随后咱们遍历 `row.children` 做命中，`box.contains` 返回真的那个成为新主人，找到了咱们就 `break`。移动与松手不再查别的按钮，一律只改 `owner_` 的状态。松手的那几行才是触发判据：`pressed` 为真的时候才说明指针还在框里，此时咱们才回调，否则就什么都发生不了，`cancel` 负责把按压的标记抹干净。

坐标系咱们沿用画按钮的那一套。窗口开到 52×8 的时候，加一的 `box` 是 `{1, 3, 10, 1}`，占的是第 1 到第 10 列，清零占的是第 12 到第 21 列，中间的第 11 列是空的。`contains` 写的是 `x <= col && col < x + w`，所以左边的边算在内，右边的边不算，指针停在恰好压住按钮右边缘外一列的位置就不算按中，哪个按钮都亮不了。您可以拿这些坐标亲手试，您把指针停在第 11 列按下，看是不是哪个按钮都亮不了。每个指针事件都会重写一遍 `owner_->pressed` 的值，按这样的逻辑，您把加一按住再移出框，高亮就跟着灭掉了，指针移回来它就又亮了，画面反馈与触发判据用的其实是同一个 `contains`。

## ClickCounter 与入口替换

接下来咱们在工程里新建 `click_counter.hpp`，让上一课的 `Counter` 原样当基类，全文给您贴在下面：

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

咱们把 `main.cpp` 里的 `Counter` 换成 `ClickCounter`，其余的地方都不变：

```cpp
#include "click_counter.hpp"

int main(int argc, char** argv) {
    ClickCounter counter;
    return tui::run(counter, argc, argv);
}
```

`update` 里除了转发指针事件，咱们还认了两种该撤的时机：按 Esc（`Event::text` 收到 `"\x1b"`）是其中的一种，窗口尺寸的变化是另一种，咱们都调 `press.cancel()`。代价咱们得说清：`owner_` 是借来的，捕获进行期间按钮是不能销毁的，否则这个指针就悬空了。眼下的工程里 Row 与 Counter 同寿，按钮的寿命跟着容器走，咱们不用额外操心。可要是哪天写了运行中增删按钮的逻辑，就得记得捕获没结束之前咱们不能碰 `children`。Esc 的处理正是给按住不放的人留的退路，没有它的话，按压的高亮会一直卡在屏上。

## 编译跑一把

咱们在 `~/my-tui` 里照旧跑三步：

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 52 8
```

咱们看到的输出是：

```text
 计数  0

 [ 加一 ]   [ 清零 ]

 a 加一   z 清零   Q 退出
```

终端里那些移动光标、反色的控制字节不会以普通文本出现，`--plain` 咱们用它把画面降成纯字符，方便咱们对照，位置跟上一课的完全一致，说明咱们加捕获没有动绘制。咱们在构建目录里跑 `ctest --test-dir build --output-on-failure`，两条测试照常通过了。交互式的玩法要跑 `./build/tui` 才是正戏：您在加一上按下别松手，拖着走过清零的位置再抬起来，两边都触发不了，数字是纹丝不动的。您回到加一的正上方松手，这时才真的加一。您想再往深里试，就把 `contains` 里的 `col < x + w` 改成 `col <= x + w`，看看右边缘的行为会变成什么样，改完了记得换回来。

捕获的取舍一句话收住：按住的时候指针被一个控件独占，换来的是拖拽语义干净，其余控件在捕获的这段时间里对指针全盲，咱们眼下只有两个按钮，所以无所谓，控件多了就得另想别的路子。下一节咱们还是围着加一和清零转，让 Tab 沿控件的序列前进、Shift+Tab 反向绕回，回车的按压也能触发。

本课源码：[`click_counter.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/click_counter.hpp)、[`examples/lesson29.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson29.cpp)、[`ui/press.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/ui/press.hpp)。
