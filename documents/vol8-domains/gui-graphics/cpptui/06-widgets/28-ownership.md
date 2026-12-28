---
title: "按钮归谁管，计数又归谁管？"
chapter: 6
order: 28
description: "CppTUI 第 28 课：把两个按钮收进 Row 容器，理清控件与计数值各归谁拥有、为什么禁拷贝，以及捕获 this 到底捕获了什么"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["关掉颜色、放下鼠标，再操作一次逻辑分析仪"]
related: ["在加一上按下，在清零上松手"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 按钮归谁管，计数又归谁管？

咱们在[关掉颜色、放下鼠标，再操作一次逻辑分析仪](../05-scope/27-keyboard.md)里放下了鼠标，全程用键盘走完了 TinyScope。逻辑分析仪的任务告一段落，咱们还在同一个 `~/my-tui` 工程里干活，这一回咱们切到第二个应用，把两个按钮收进了同一个容器里。要回答的问题很具体：`加一` 按钮的回调要改计数值，计数值又是 Counter 手里的东西，所以谁拥有谁、谁只是借用，值得咱们画清楚。鼠标捕获留给[下一节的按下捕获](29-capture.md)，现在咱们拿 `a` 和 `z` 两个键把按钮触发起来，键盘走键盘的路，而鼠标留到后面再接。

## 容器收按钮

旧文件咱们一个都不动，`tiny_scope.hpp` 和 `app/` 下的东西全留着，咱们只换主入口。咱们在工程里新建 `ui/buttons.hpp`，全文咱们贴在这里：

```cpp
#pragma once
#include "../app/run.hpp"
#include <functional>
#include <memory>

namespace tui {
struct Rect {
    int x, y, w, h;
    bool contains(int col, int row) const {
        return x <= col && col < x + w && y <= row && row < y + h;
    }
};

struct Button {
    Rect box;
    std::string label;
    std::function<void()> action;
    bool pressed = false;
};

struct Row {
    std::vector<std::unique_ptr<Button>> children;
    void add(Rect box, std::string label, std::function<void()> action) {
        children.push_back(std::make_unique<Button>(box, std::move(label), std::move(action)));
    }
};
}  // namespace tui
```

`Button` 本身是个朴素的结构体，里面装了坐标、文字、回调、按压标记这四样东西。归属的问题出在 `Row` 这里：它存的是 `std::vector<std::unique_ptr<Button>>`，也就是说 `Row` 拥有的是每个按钮的指针，`Row` 析构的时候会连带销毁里面的每一个按钮。按钮的存亡跟着容器走，容器析构了，里面的按钮也就一个都不剩了。咱们为什么不让 `vector<Button>` 直接装值？代价出在回调上，按钮一旦排进了容器，地址就可能因为容器搬家而挪窝，谁要是记着旧地址去访问，读到的就是悬空的内存。按钮的地址靠 `unique_ptr` 稳在堆上一处不动，`Row` 只管活着的时候照看它们。`make_unique` 那一行还有个小知识点值得咱们说一下：咱们定义的 `Button` 是聚合体，而且没有写构造函数，而 C++20 起允许聚合体用圆括号按成员顺序初始化（提案 [P0960R3](https://wg21.link/P0960R3) 定下了这个写法），所以 `std::make_unique<Button>(box, std::move(label), std::move(action))` 这样写是合法的，圆括号里的实参挨个填进成员里。

## Counter 拥有一切，回调借用自己

主入口换成 `counter.hpp` 加一个三行的 `main.cpp`，`counter.hpp` 的全文咱们贴在这里：

```cpp
#pragma once
#include "ui/buttons.hpp"

struct Counter {
    unsigned value = 0;
    tui::Row row;

    Counter() {
        row.add({1, 3, 10, 1}, "加一", [this] { ++value; });
        row.add({12, 3, 10, 1}, "清零", [this] { value = 0; });
    }
    Counter(const Counter&) = delete;
    Counter& operator=(const Counter&) = delete;
    std::chrono::milliseconds interval() const { return {}; }
    bool update(const tui::Event& e, tui::Size) {
        if (e.text == "a") row.children[0]->action();
        if (e.text == "z") row.children[1]->action();
        return e.text != "q" && e.text != "Q";
    }
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        c.put(1, 1, std::format("计数  {}", value));
        for (auto& b : row.children) {
            auto r = b->box;
            c.put(r.x, r.y, "[ " + b->label + " ]", b->pressed ? 7 : 0, r.w);
        }
        c.put(1, 5, "a 加一   z 清零   Q 退出");
        return c;
    }
};
```

```cpp
#include "counter.hpp"

int main(int argc, char** argv) {
    Counter counter;
    return tui::run(counter, argc, argv);
}
```

`main.cpp` 干的事是把旧入口换掉，`counter.hpp` 是咱们新建的。咱们把归属画出来：Counter 拥有 `value` 和 `row`，而 `row` 又拥有两个按钮。回调写的是 `[this] { ++value; }`，`this` 的含义是最容易想岔的地方，捕获 `this` 抓走的只是 Counter 的地址，Counter 的生存期也不会因此被延长。而按钮借它找到 `value` 去改，借用的前提是 Counter 还活着。悬空的风险出在拷贝上：假如允许 `Counter` 拷贝，副本的按钮列表会跟着拷过去，列表里的回调还记着原来那个对象的地址，等原来的对象一走，咱们按一下按钮就踩到了悬空的 `this` 上。不过上面那段是咱们明确假设出来的场景，它能不能真的发生，咱们拿编译器验过一回：把 `= delete` 的两行注释掉，咱们再造一个副本去编译，拷贝的语句就写成 `Counter another = counter;`，结果编译器照样拦下，报错落在 `Row` 里那个装按钮的 `vector<unique_ptr<Button>>` 上，容器里的元素都是 `unique_ptr`，所以它们个个拷不动，隐式拷贝构造早就在那里被删掉了，假设的悬空场景根本到不了运行时。`= delete` 的两行因此算显式声明，把禁拷贝的意图写在明面上，编译失败的诊断也直接指向这里，代价是 Counter 没法按值传、也没法塞进要求可拷贝的容器，对单一应用的入口对象来说，这笔交易咱们觉得划算。

`update` 只认三个键：`a` 和 `z` 分别触发两个按钮的 `action()`，正好呼应 [第 21 课](../04-events/21-loop.md)定下的 `Event{kind, text, mouse}`。这一课咱们只用 `text`，鼠标那一头咱们留着不动，等下一节的捕获来接。画按钮时咱们拿 `b->pressed` 换颜色编号，按住高亮、松手还原的素材已经备好了，不过现在还没有人去改这个标记。

## 编译跑一把

编译咱们还是照旧在 `~/my-tui` 里跑三步：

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

交互直接跑 `./build/tui` 的话，咱们连按几次 `a`，第一行的数字就跟着涨，按一下 `z` 就归零了。咱们在讲 Counter 的时候说过删 `= delete` 的拷贝实验，您想亲手做一回的话，动手的地方就在编译这一步：把那两行注释掉，再造一个 `Counter` 的副本，报错会指向装按钮的 `vector<unique_ptr<Button>>`，和咱们前面看到的输出一样。下一节咱们做命中与捕获，到时候您按住加一移到清零上松手，两个按钮就都不触发了。

本课源码：[`counter.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/counter.hpp)、[`examples/lesson28.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson28.cpp)、[`ui/buttons.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/ui/buttons.hpp)。
