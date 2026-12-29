---
title: "54 · 让配置器借用仪表盘的画法"
chapter: 9
order: 54
description: "让 TinyBoard 画出最近十六次应用的采样频率。进度还没走完就把滑块拨回去，小图里该记哪一个数？"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["53 · 把一次操作变成能反复运行的测试"]
related: ["55 · 用自己的框架做一个构建任务查看器"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 54 · 让配置器借用仪表盘的画法

咱们把[模拟配置器](../07-board/42-snapshot.md)请回来。您把采样频率调到 101 Hz，预览，回车确认。现在趁着进度条还在走，赶紧把滑块往左拉到头。等进度走完，您点开「记录」，里面该写多少？

101 Hz。您刚才答应应用的就是这个数，屏幕上现在的 1 Hz 得等下回再说。

那笔者想在进度条下面添一排小柱子，每应用完一份配置，就在右边多画一根。您看咱们明明要等进度走完才添柱子，可到了那个时候再去问滑块，头一根柱子就画矮了。

## 仪表盘上那排小方块，借过来用用

先不忙着改配置器。请您打开 `monitor.hpp`，在 `Monitor::frame` 快结束的地方找一下这句：

```cpp
c.put(s.cols - 21, i * 3 + 2, tui::bars(thin, 0, 100));
```

上面那个循环从一段采样里挑了 18 个数，放进 `thin`。把这一行单独拿出来，您认得出来它画的是电流还是温度吗？连单位都在前一行 `labels[i]` 里，`bars` 用不着管。

咱们[写这个函数](../08-monitor/46-scale.md)的时候，留给调用者的是一串整数、下限和上限。给它一串采样频率，把量程换成 1 到 101 就能用。不过横着看过去，仪表盘上相邻两格是从一段时间里取出来的两个样本，配置器上挨着的两格可就不好说了。您今天试一次，隔一个钟头再试一次，这两根柱子照样挨在一起。所以笔者把这行叫作「已应用的频率」，没给它标时间轴。

还有件事，您要不要拿目前历史记录里的最小值、最大值来定量程？假如前两回分别设了 20 Hz 和 21 Hz，您这么画，两根柱子一根最低，一根最高。等第三回来了个 101 Hz，前面那根最高的又突然矮下去了。笔者希望您看到的是这几回分别把滑块拨到了多高，所以这里就用滑块本身的量程。

## 该记下读数的时候，还不能画

请在 `~/my-tui` 新建 `history_board.hpp`。您可以先拿手挡住下面的 `frame`，看看上半段能不能回答开头的问题。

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

咱们在 `TinyBoard::update` 前后各看了一眼 `busy`。进来的时候还闲着，出去就忙了，说明刚刚确认了配置。滑块的位置从 0 数到 100，所以记进 `chosen` 的数还要加 1。这里能直接问滑块，是因为[确认框开着的时候](../07-board/40-modal.md)，底下的表单收不到您拨滑块的操作。按下确认那一刻，滑块上的数跟刚才预览的数还对得上。

等到某一回进来的时候在忙，出去却闲下来了，咱们才把 `chosen` 追加到 `rates` 末尾。超过 16 根就去掉最早那根。您要是按了 Esc 把预览关了，`busy` 从头到尾都没变过，历史里自然也没您这一次。

要是笔者去掉 `frame` 后面的 `const`，把追加记录的几行挪进去，等到 `percent == 100` 就加一根呢？您让进度走到头，然后慢慢按几下 Tab。焦点每换一回，界面就要重画，进度却还停在 100，您只应用一次配置，就能得到一排一模一样的柱子。GUI 框架随时有可能请您再画一遍，咱们可不能把重画当成又办完了一件事。

这里 `frame` 只取出原来的画布，等窗口至少有 68 列、24 行，又没有浮窗盖着表单，才在 `y = 20` 添上这一排。`y = 19` 那根进度条还是 `TinyBoard` 画的。您把 `main.cpp` 换成下面几行，就能把新界面接到原来的事件循环上。

```cpp
#include "history_board.hpp"

int main(int argc, char** argv) {
    HistoryBoard board;
    return tui::run(board, argc, argv);
}
```

```bash
cmake --build build --parallel 2
./build/tui --plain 68 24
```

您看进度条下面，`已应用的频率 1..101 Hz` 后面一根柱子都没有。表单虽然已经填了 21 Hz，可咱们还没答应把它应用到模拟器上呀。

跑 `./build/tui`。刚进去焦点在目标芯片上，按三次 Tab，经过 USART、SPI 到采样频率，按一次 `→` 把 21 Hz 改成 22 Hz。再按一次 Tab 到预览，按两次回车。笔者在 68 列、24 行的伪终端里这样试，等到进度走完，频率标签后面多了一根 `▂`。按 `q` 退出，程序返回了 0，终端设置也恢复了。

![TinyBoard 里采样频率为 22 Hz，进度条到达 100%，已应用的频率后面出现一根矮柱](../images/terminal/history.png)

## 画对了柱子，就记对了频率吗？

请您把下面这份 `history_test.cpp` 放在 `history_board.hpp` 旁边。开头笔者催您赶紧把滑块拉到头，这回咱们用[事件回放](./53-replay.md)来做，手慢一点也没关系。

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

三次预览分别用 1、51、101 Hz。确认完立刻把滑块拨到 9，也就是 10 Hz，接下来才把进度走完。咱们在 `CMakeLists.txt` 末尾给它加一个单独的目标：

```cmake
add_executable(history_test history_test.cpp)
target_link_libraries(history_test PRIVATE base)
```

```bash
cmake -S . -B build
cmake --build build --target history_test
./build/history_test
echo $?
```

其中程序自己打印的是这一行：

```text
▁▄█
```

它打印的是拿 `rates` 又画了一回的结果，返回值查的却是整幅画面里有没有这三个字符。您要是把 `c.put(2, 20, ...)` 那行注释掉，单独打印的小图还在，可画面上已经没有了，退出码应该变成 1。试完请把那行放回来。

再看中间那根。把循环里的 `50` 换成 `60`，实际频率就成了 61 Hz，重新构建运行，笔者看到的是 `▁▅█`，原来的检查返回了 1。可要是只换成 `51` 呢？

翻开 [bars.hpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/plot/bars.hpp)，从最低的 `▁` 到最高的 `█` 一共八档。51 Hz 对应的下标是 3，算式是 `50 × 7 ÷ 100`，52 Hz 的算式换成 `51 × 7 ÷ 100`，取整数部分还是 3。您刚才从 21 Hz 调到 22 Hz 也是一样，两边都画 `▂`。这叫**量化**，拿有限的几种高度表示更多种读数，当然会有不同的数画出来一样。<RefLink :id="1" preview="这里用的是 C++23 的整数除法，商的小数部分舍去。" />

所以笔者要是担心记录的读数差了 1 Hz，会先恢复 `{0, 50, 100}`，在 `auto text` 前面直接加一句：

```cpp
    if (board.rates != std::vector<int>{1, 51, 101}) return 2;
```

这次把中间的滑块位置改成 51，哪怕柱子没换样子，第二个读数 52 也对不上 51 了。试完请把位置改回 50。这里直接比较两份 `vector`，连记录数目和顺序也一并查了。<RefLink :id="2" preview="比较两个 vector 的内容是否相等时，长度和对应位置的元素都得相等。" />

您还可以暂时拿掉刚加的判断，连续应用十七次，给头两次安排不同的频率，看看历史里剩下的第一条是不是原来的第二条。只送三次的这个程序可查不出上限写没写对。

::: warning 接到设备上之前，得再问一句，刚才为什么不忙了？
眼下 `TinyBoard` 只有进度走到 100 才会把 `busy` 清掉。以后如果写设备会超时，或者允许中途取消，这几种情况都能使它闲下来。笔者会让写设备的那一端明确报告哪份配置成功了，历史图只收成功的记录。再靠猜 `busy` 的变化，可就要把没写进去的频率也画上去了。
:::

您可以对照 [history_board.hpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/history_board.hpp)、[main.cpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/main.cpp) 和 [history_test.cpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/history_test.cpp)。自己工程里刚加的是构建目标，没写 `add_test`，所以原来的六项 CTest 之外，您还得单独跑 `history_test`。仓库里的参考工程已经把它登记成了 `ui.history`。

到这里，画柱子的函数连配置器都能借去用，倒是 `HistoryBoard` 得知道 `TinyBoard` 什么时候改 `busy`，还得知道它把进度条画在哪一行。咱们索性换个完全不带表单的程序，[写个构建任务查看器](./55-task-viewer.md)，瞧瞧这次能从原来的工程里带走什么。

<ReferenceCard title="参考资料">
  <ReferenceItem :id="1" author="cppreference" title="Arithmetic operators · Multiplicative operators" url="https://en.cppreference.com/w/cpp/language/operator_arithmetic.html#Multiplicative_operators" />
  <ReferenceItem :id="2" author="cppreference" title="std::vector · Comparisons" url="https://en.cppreference.com/w/cpp/container/vector/operator_cmp.html" />
</ReferenceCard>
