---
title: "30 · 按钮归谁管，计数又归谁管？"
chapter: 6
order: 30
description: "让加一和清零操作同一个数。沿着控件树找出谁负责销毁按钮，再顺着回调里的 this 看它改的是哪个计数器。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["29 · 每次都重新画，为什么还得留着按钮？"]
related: ["31 · 在加一上按下，在清零上松手"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 30 · 按钮归谁管，计数又归谁管？

咱们写个计数器，您每按一次「加一」，上面的数字就涨一个。笔者要是请您给这个按钮写个结构体，您会不会顺手在里面放个 `unsigned value`？

好，那我再给您一枚「清零」。这回有点麻烦了。点「清零」的时候，是不是得先请它找到隔壁的「加一」，然后去人家的成员里把那个数改掉？

要是您说，哪用得着两个按钮互相找，把这个数放在外面的计数器里不就得了。对，笔者也想这么写。可这就有意思了，计数器管着两个按钮，按钮又得回头去找计数器。画下来，这几个对象的关系到底是棵树，还是个圈？

## 要是把这一行从窗口里拿走

在[每次重画后还留着按钮](./29-widget-state.md)的做法里，按钮有自己的生存期。咱们先问一句，假如把这行按钮整个拿走，哪些东西应该跟着消失？

「加一」和「清零」都该消失。至于计数，笔者还想留着。哪天把两个按钮换成快捷键，您刚才辛辛苦苦数到的 137 总不该就这么没了吧。

按这个想法，咱们只把负责保管对象的关系画出来：

```text
Counter
├── value   当前计数
└── row     一行按钮
    ├── Button  加一
    └── Button  清零
```

`row` 和下面的两个按钮，已经是棵很小的**控件树**了。容器把几个控件组织在一起，画的时候可以依次访问它们，整行不要了也可以一起销毁。您去看 Qt 的对象树，一个 `QObject` 可以有父对象，父对象销毁时会删除它的子对象。那篇文档还提醒了一件挺有意思的事，Qt Quick 里决定一个东西显示在哪儿的父项，和负责它生存期的父对象，可以是两个不同的对象。<RefLink :id="1" preview="Qt Quick 里的 visual parent 可以和 QObject 的 parent 不同。" /> 咱们眼下让同一个 `Row` 管这两个按钮，能省掉不少事。

请把 `~/my-tui` 里逻辑分析仪的文件留好，`keyboard_test.cpp` 还要用它们。给[分隔线](../05-scope/26-splitter.md)建的 `ui` 目录里，再添一个 `buttons.hpp`：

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

`Rect` 里前两个数是左上角的坐标，后两个数是宽和高。拿 `x = 1`、`w = 10` 来说，列号 1 到 10 都属于这个按钮，11 留给外面。`Button` 只知道自己占了这么大一块地方，上面写着什么字，眼下有没有按住。至于按了以后干什么，等外面把一个能调用的 `action` 交进来。等到某件事发生了再回过头来调用的这段代码，就叫**回调**。

## 为什么不干脆写个 vector 存按钮

完全可以。要是界面建好就不再增加按钮，或者您只拿下标去找按钮，`std::vector<Button>` 已经很好用了。笔者这里多花了一次间接访问，想换来的是另一件事。

下一回按住鼠标时，咱们要记下被按中的那个 `Button*`。假设这时候恰好往末尾加了个按钮，`vector` 容量不够了，得重新分配存储空间。要是直接把 `Button` 放在里面，原来指向元素的指针就不能接着用了。<RefLink :id="2" preview="C++23 下，push_back 引起重新分配时，原来指向元素的引用和迭代器会失效。" />

换成现在的写法，`vector` 里挪动的是 `std::unique_ptr<Button>`，它单独管理的 `Button` 还在原处。`Row` 销毁时，留在里面的每个 `unique_ptr` 都会负责销毁自己管理的按钮。<RefLink :id="3" preview="unique_ptr 独占自己管理的对象，可以转移所有权，不能复制。" /> 这样做要给每个按钮单独分配存储，也就不能指望这一排 `Button` 在内存里挨着放了。两个按钮的小程序里，笔者愿意用它换个方便。

您可能还在找 `Button` 的构造函数。咱们没写。这里的 [`std::make_unique`](https://en.cppreference.com/w/cpp/memory/unique_ptr/make_unique.html) 把三个实参转交给 `Button`，从 C++20 起，[聚合体可以用圆括号初始化](https://wg21.link/P0960R3)。工程用 C++23，前三项依次给 `box`、`label`、`action`，余下的 `pressed` 用成员初值 `false`。

## 回调里那个 this 指的是谁

回到工程根目录，新建 `counter.hpp`。请您读一下构造函数，特别是两次 `row.add` 最后一个参数。咱们要找的那个圈就在这里。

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

按一下小写的 `a`，`update` 找到 `children[0]`，调用它的 `action()`。这段 lambda 写在 `Counter` 的构造函数里，`[this]` 记住的是当时那个 `Counter` 的地址。您把 `++value` 读成 `++this->value`，就知道那个 137 到底放在哪儿了。回调后来存进了 `Button`，`this` 可没跟着变成按钮的地址。

从计数器能找到按钮，沿着按钮的回调又能回到计数器。要是把「能找到谁」也画上，确实绕回来了。可是按钮用这个地址改完数字就完了，它不负责销毁计数器。开头那棵管生存期的树依然成立。

::: warning 两个地址，各有各的有效期
往 `children` 末尾加元素时，已经分配好的按钮可以留在原地。可您要是直接删掉那个按钮，外面借来的 `Button*` 也就不能再用了。反过来，您要是把 `action` 复制到别处，等 `Counter` 销毁后再让它去改 `value`，也一样有问题。C++23 的 [lambda 捕获规则](https://en.cppreference.com/w/cpp/language/lambda.html#Dangling_references)里，捕获 `this` 不会延长它所指对象的生存期。
:::

现在请把 `main.cpp` 换成这样。在 `tui::run` 返回之前，这个 `counter` 一直在这里。

```cpp
#include "counter.hpp"

int main(int argc, char** argv) {
    Counter counter;
    return tui::run(counter, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 52 8
```

把终端也调成 52 列、8 行，接着去掉预览参数。这是笔者还没按键时的画面：

![计数器的初始画面，计数是 0，加一和清零都没亮，底下提示 a、z 和 Q](../images/terminal/counter.png)

运行 `./build/tui`，连按几次 `a`，再敲一次 `z`，看上面的计数回到 0。您要是现在伸手去点「加一」，它还没反应。连按下去的反色都已经写在 `frame` 里了，只是还没有人去改 `pressed`。

## 我再要一个一模一样的计数器呢

按 Q 退出。请您在 `Counter counter;` 下面临时加一句 `Counter another = counter;`，再运行 `cmake --build build --parallel 2`。您会找到咱们主动写下的那个 `= delete`。有意思的是，连同禁用拷贝的两行一起注释掉，再要求它复制，笔者这里依然编译不过。这回诊断一路找到了装着 `unique_ptr` 的 `vector`，复制整行时需要复制里面的元素，而 `unique_ptr` 不允许复制。

那干吗还要写这两行？一来，笔者希望您在看 `Counter` 的声明时就知道它不提供拷贝。二来，假如您打算自己写一份深拷贝，给每个按钮重新分配内存，再把原来的 `action` 复制过去，您猜按副本的按钮会改哪个 `value`？复制那段回调时，里面记着的仍然是原来的地址。想要两个独立计数器，眼下直接各构造一个最省事，两个构造函数各自把自己的 `this` 交给按钮。

请删掉临时加的那句，恢复两行 `= delete`，重新构建。接下来就该给 `pressed` 找个用处了。您在[加一上按下，拖到清零上松手](./31-capture.md)，到底应该调用哪个 `action`？

::: details 对照参考工程
[按钮和容器](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/ui/buttons.hpp)、[计数器](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/counter.hpp)、[程序入口](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson28.cpp)。
:::

<ReferenceCard title="从对象树到按钮的生存期">
  <ReferenceItem :id="1" author="Qt Project" title="Object Trees &amp; Ownership" url="https://doc.qt.io/qt-6.8/objecttrees.html" />
  <ReferenceItem :id="2" author="cppreference" title="std::vector::push_back" url="https://en.cppreference.com/w/cpp/container/vector/push_back.html" />
  <ReferenceItem :id="3" author="cppreference" title="std::unique_ptr" url="https://en.cppreference.com/w/cpp/memory/unique_ptr.html" />
</ReferenceCard>
