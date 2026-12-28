---
title: "让配置器借用仪表盘的画法"
chapter: 9
order: 52
description: "CppTUI 第 52 课：在 ~/my-tui 里让配置器继承 TinyBoard，借用 plot 的 bars 画出最近 16 次已应用的采样频率，并配一个独立的 history_test.cpp 做快照验证"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["把一次操作变成能反复运行的测试"]
related: ["用自己的框架做一个构建任务查看器"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 让配置器借用仪表盘的画法

[把一次操作变成能反复运行的测试](51-replay.md)那一课，咱们把模拟按键直接喂给了界面，又拿纯文本快照当了比对的对象，`~/my-tui` 里 CTest 的六项测试全都通过了。那课的结尾笔者留了下一课的话头，说咱们要试着让配置器调用 `plot/bars.hpp` 里的 `tui::bars`，把最近几次的采样频率画成一条小图，咱们这一课就来接这个话头，而动笔之前，笔者琢磨起一个更省事的问题。仪表盘单元第 44 课写过的 [`plot/bars.hpp`](../08-monitor/44-scale.md)，能不能直接搬过来用呢？毕竟两边画面上要的东西看着差不太多，都是一排浓淡不同的小方块，表示数值的高低。

## bars 认什么，不认什么

咱们翻开 `plot/bars.hpp` 看它的签名，`tui::bars` 收的是三样东西，也就是一串整数加下限和上限的三个参数，返回的是一串字符，里面的每个字符按数值的高低，取 ▁ 到 █ 八档里的其中一档。参数里没有通道的名字，没有电流的单位，也没有采样间隔这些仪表盘的概念。所以答案是能直接用的，配置器把采样频率当一串普通的整数递过去就行。这里的设计值得停一下说清，画法本身并不知道数字的意思是什么，含义就留在了应用层，仪表盘那边给模拟值标上电流的单位，配置器这边标上的是采样频率。假如 bars 的接口把电流单位也写死了，这一课就得另写一份带频率语义的函数，两个程序就没法共用同一份绘图代码了。

## HistoryBoard 怎么接上去

配置器这边由笔者新增一份 `history_board.hpp`，整个文件的内容就下面这些，您整份写进 `~/my-tui` 就行：

```cpp
#pragma once
#include "board.hpp"
#include "plot/bars.hpp"

struct HistoryBoard : TinyBoard {
    std::vector<int> rates;
    int chosen = 0;

    bool update(const tui::Event& e, tui::Size s) {
        bool was_busy = busy;
        bool keep = TinyBoard::update(e, s);
        if (!was_busy && busy) chosen = rate.value + 1;
        if (was_busy && !busy) {
            rates.push_back(chosen);
            if (rates.size() > 16) rates.erase(rates.begin());
        }
        return keep;
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = TinyBoard::frame(s);
        if (fits(s) && layer == none) {
            c.put(2, 20, "已应用的频率 1..101 Hz  " + tui::bars(rates, 1, 101));
        }
        return c;
    }
};
```

`HistoryBoard` 继承的是 `TinyBoard`，所以滑块、列表、进度条、保存流程，连同决定多少毫秒走一拍的 `interval`，全部原样复用了，咱们一行都没重写。新增的逻辑全在 `busy` 这个标志的变化点上：进 `update` 之前，笔者把旧值记到了 `was_busy`，调完了基类再比一遍，`busy` 从假变真了，就说明应用是刚启动的，那一刻咱们把滑块的值加一记了进去，进度里不管您怎么拨滑块，都影响不了这个数。`busy` 从真变假就说明进度走完了，这才把 `chosen` 推进了 `rates`，超过 16 个就删掉最老的记录，画面上永远只留最近的这 16 次。画图的那一半也照着基类画进度条的写法来，`fits` 判的是窗口够不够大，咱们得给它至少 68 列 24 行，宽而矮的窗口也不画，`layer` 判的是弹窗有没有开着，两个条件都满足了，才会在第 20 行的地方补一条小图，正好落在进度条的下面，也不跟弹窗抢地方。

主程序的写法跟着换成下面几行，咱们把 `main.cpp` 整份改成这样：

```cpp
#include "history_board.hpp"

int main(int argc, char** argv) {
    HistoryBoard board;
    return tui::run(board, argc, argv);
}
```

咱们从上一课的工程接着做，`~/my-tui` 的目录还是原样，把两份新文件直接放进目录里就行了，暂时不用改 `CMakeLists.txt`。上一课咱们走完了配置、编译、再跑 CTest 这三步，build 目录那时已经配置好了，所以这回只重新编译：

```bash
cmake --build build --parallel 2
```

跑起来看看效果吧，`./build/tui` 进界面的时候，焦点一开始落在目标芯片的列表上，咱们连按三次 Tab 把焦点挪到采样频率的滑块，拿左右方向键把频率调到想要的值，再按一次 Tab 焦点就到了预览按钮，回车按两下应用就启动了，您等进度条走完，它的下面就会多出一条小图来。

不想开界面的话，咱们也有不用伪终端的办法，就把 `./build/tui --plain 68 24` 跑了一遍，它打印出来的是一帧纯文本，连键鼠回放都省了，跑完了画面就印在终端里。不过它停在刚进界面的画面上，因为咱们一回应用都还没按下去过，频率小图紧跟在进度条的下面，咱们这里只摘进度条和频率这两行，其余的行和行尾的填充空格都略去了，上面那行进度条是 TinyBoard 本来就画着的，笔者新添的只有频率那一行：

```text
  [--------------------] 0%
  已应用的频率 1..101 Hz
```

您会看到标签后面没有柱子，因为 `rates` 还是空的，而这个空着的样子，本身就是核对的一部分。

## 单独跑的 history_test

测试也跟着上一课的写法来，不过这次咱们没把它登记进 CTest，而是单独一个文件单独编，`history_test.cpp` 的完整内容在下面，您整份写进去就好：

```cpp
#include "history_board.hpp"

int main() {
    HistoryBoard board;
    tui::Size size{68, 24};
    for (int v : {0, 50, 100}) {
        board.rate.value = v;
        board.focus = Form::preview;
        board.update({tui::Event::key, "\r"}, size);
        board.update({tui::Event::key, "\r"}, size);
        board.rate.value = 9;
        for (int i = 0; i < 20; ++i) board.update({tui::Event::tick}, size);
    }
    auto text = board.frame(size).plain();
    std::cout << tui::bars(board.rates, 1, 101) << '\n';
    return text.contains("▁▄█") ? 0 : 1;
}
```

咱们让循环跑三次，把滑块分别拨到 0、50、100 的位置，把焦点挪到了预览区，回车按了两下，应用就启动了，随后又故意把滑块改到了 9，再空转了 20 拍让进度走完。保存下来的三个读数是 1、51、101 Hz，正好比滑块的位置大一，因为范围取的是 1 到 101。要是启动的那一刻没把读数记下来，进度里那一下改到 9 的话，就会把第三个读数搅成了 10，测试就露馅了，所以咱们这段顺手把只在启动那一刻记一次读数的行为也验了。

请在自己工程的 `CMakeLists.txt` 末尾加上这两行：

```cmake
add_executable(history_test history_test.cpp)
target_link_libraries(history_test PRIVATE base)
```

回到 `~/my-tui`，构建并运行测试：

```bash
cmake -S . -B build
cmake --build build --target history_test
./build/history_test
```

笔者跑了一遍，完整的输出就一行：

```text
▁▄█
```

打印出来的 `▁▄█` 就是三条读数换算出来的柱子，1 最低的时候取 ▁，101 顶满的时候取 █，51 落在中间的那档 ▄，快照里找得到 ▁、▄、█ 三个字符的话，程序就返回了 0。`history_test` 没进 CTest 的名单，所以 `ctest --test-dir build` 数出来还是六项，想全查的话，咱们就把它和那六项各跑一遍。

## 一个能试错又改回的小实验

想亲眼看看柱子跟读数怎么联动的话，笔者把循环里的 `50` 改成了 `60`，重新编译又跑了一遍，读数就变成了 61，中间的格子从 ▄ 涨到了 ▅，输出也就成了 `▁▅█`，不过断言里找的还是 `▁▄█`，所以这一版如实返回了 1，这恰好说明改动真的起作用了。看完以后笔者把 `60` 改回了 `50` 再编再跑，三根柱子就原样回来了，咱们再跑一遍就能看到它重新返回 0。上限里的 `16` 笔者没有单独改过，只能给您推演一下，这个循环其实只存下三个读数，把 `16` 改成 `3` 一时是挤不出东西的，得凑满四次应用了，最早的记录才会被顶出去，您有兴趣就自己试一试，试完了记得改回来就行。

## 哪些验过，哪些还没

咱们用 `--plain 68 24` 看的是刚启动的空图。跑 `./build/history_test` 时咱们没接伪终端。您看 `history_test.cpp` 里的循环，咱们直接调 `update` 送进按键和时钟事件，等进度走完了再调 `frame` 看画面里有没有 `▁▄█`。

笔者另外在 68 列 24 行的伪终端里跑了一遍 `./build/tui`。咱们连按三次 Tab，按一次右方向键把频率从 21 Hz 调到了 22 Hz。再按一次 Tab 就到了预览按钮，咱们连按两次回车，等进度走完了，频率标签后面就多了一根柱子 `▂`。咱们按 `q` 退出，程序返回了 0，终端设置也恢复了原样。

下一节是留给您的题：做一个构建任务查看器，数据全用模拟的，事件循环拿库里现成的，您按向下键得能把选中项从编译切到链接，窗口缩窄之后仍要显示选中的链接和它的 60%，其余布局由您自己定，模拟事件加快照的自动测试得过才算合格，仓库里没有现成的答案。

## 本课源码

- [`history_board.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/history_board.hpp)、[`history_test.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/history_test.cpp)、[`main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/main.cpp)。
