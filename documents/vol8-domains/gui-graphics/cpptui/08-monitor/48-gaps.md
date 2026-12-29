---
title: "48 · 少了一段采样，折线该在哪里断开？"
chapter: 8
order: 48
description: "拿七个采样位置画两段折线，从时间轴推导点阵坐标，再删掉一次 last.reset，看看程序给没测到的那段时间画了什么。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["47 · 在一个盲文字符里画八个点"]
related: ["49 · 暂停 TinyMonitor，为什么还能切换时间窗？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 48 · 少了一段采样，折线该在哪里断开？

请您帮笔者画一条线。电流表每隔 100 毫秒发一笔，依次是 1、8、5、没收到、7、9、2，单位都是毫安。

等一下，「没收到」算多少毫安？

要是填个 0，您回头翻图的时候，大概会以为这块板子在 300 毫秒的时候断过电。那干脆把这一笔删了，直接把 5 和 7 连起来呢？还记得咱们[怎么从点数推时间](45-samples.md)的吗？删完只剩六个位置了，原本隔着 200 毫秒的两个读数，挨得跟只隔了 100 毫秒一样近。

笔者想把那段时间留在图上，但是不在那儿画线。为此，您得让画图的程序同时知道「这里该有一笔」和「这一笔没拿到」。

## 画到一半把笔抬起来

要画一条折线，手里只消记着上一个点在哪儿。新的点来了，从上一个点画到它，再把它记下来。唯独在 300 毫秒这里，咱们得把上一个点忘掉。这样 400 毫秒那笔 7 到来的时候，就只能在它自己的位置点一下，等 9 来了才有线可连。

网页上用 D3 画图也有这么个操作，叫 [line.defined](https://d3js.org/d3-shape/line#line_defined)。画到一条数据时，您告诉它这笔没法画，当前那一段就到此为止。底下这个小函数用 `last` 记前一个点，您看看是在哪里把它忘掉的。

在 `~/my-tui/plot` 里，挨着[刚写好的 `dots.hpp`](47-braille.md) 新建 `line.hpp`：

```cpp
#pragma once
#include "dots.hpp"
#include <algorithm>
#include <cmath>
#include <optional>
#include <span>

namespace tui {
inline void line(Dots& dots, std::span<const int> data, int scale) {
    if (data.empty() || scale <= 0) return;
    struct Point {
        int x, y;
    };
    std::optional<Point> last;
    for (std::size_t i = 0; i < data.size(); ++i) {
        if (data[i] < 0) {
            last.reset();
            continue;
        }
        int x = data.size() == 1 ? 0 : int(i * (dots.width() - 1) / (data.size() - 1));
        int y = int((scale - std::min(scale, data[i])) * 1LL * (dots.height() - 1) / scale);
        if (last) {
            int dx = x - last->x, dy = y - last->y;
            int steps = std::max(std::abs(dx), std::abs(dy));
            for (int k = 1; k < steps; ++k) {
                dots.point(last->x + int(std::round(double(dx) * k / steps)),
                           last->y + int(std::round(double(dy) * k / steps)));
            }
        }
        dots.point(x, y);
        last = Point{x, y};
    }
}
}  // namespace tui
```

遇到负数，`last.reset()` 让 `last` 回到还没画过点的状态。后面的 `continue` 略过了这笔，循环变量 `i` 照常往前走。因此线断了，时间却没跟着少一格。要是连着丢了三笔，下一笔落下来的位置还会再远一些。

::: warning 电流也可能为负
这里假定读数只会落在非负范围里，所以拿 `-1` 表示没有读数，代码实际上对所有负数都作同样处理。您若要区分电池在充电还是放电，或者画零下的温度，就得把「有没有测到」单独存起来，比如把样本改成 `std::optional<int>`，纵轴也得能容纳负数。别忘了算均值时还要把缺失项从总和和计数里同时去掉。
:::

## 为什么横着要除以六

给上面七笔数据找块地方。笔者给了 17 列、4 行字符，换成盲文点阵，横着有 34 个点，竖着有 16 个。按咱们画布的习惯，左上角是 `(0, 0)`，右下角便是 `(33, 15)`。

您沿着最上面的一行，从第一个点走到最后一个点，能走 33 步。七笔采样连头带尾一共跨了六个时间间隔，于是下标为 `i` 的读数该走到 `i × 33 / 6` 的位置。保留整数部分，依次是 0、5、11、16、22、27、33。中间那个 16 正好就是这回空着的位置。只有一个读数时没有间隔可分，这里约定把它放在最左端。

竖着看，10 mA 是满量程，应该画在最上面，偏偏最上面那一行的坐标是 0。于是先用 10 减掉读数，再去分那 15 步。超过量程的值按 10 画，给的量程不大于零就不画。这跟[画柱子时的刻度](46-scale.md)是一个算法，只是这回纵坐标朝下长。式子里的 `1LL` 也跟画柱子时的类型转换一样，让后面乘点阵高度的运算用上 `long long`，免得量程一大，乘出来的数就放不进 32 位的 `int` 了。

拿前两笔算算，1 mA 落在 `(0, 13)`，8 mA 落在 `(5, 3)`。从左往右只走 5 步，却要往上走 10 步。如果每往右一列才落一个点，竖着就会隔一行漏一行。于是 `steps` 取两个方向上较大的步数，这里取 10。走到一半，横向位移是 2.5，纵向是 −5。按 C++23 里 [std::round](https://en.cppreference.com/w/cpp/numeric/math/round.html) 的取整办法，正好一半时往远离零的方向取，所以这一步落在 `(3, 8)`。

这就是这里的**插值**，用两个端点算出中间该点亮哪些点。端点各自已经画过了，循环只补中间。两个读数凑巧压在同一个点上，`steps` 就是 0，循环一次也不进。您看到中间补出来的点，可别拿它当成电流表多发来的一笔。

## 让程序自己查查图中间

把 `main.cpp` 换成下面的程序。咱们只查一列，不过请您留意传给 `at` 的是 8，怎么没写刚算出来的 16？

```cpp
#include "plot/line.hpp"
#include <iostream>

int main() {
    tui::Canvas c(17, 4);
    tui::Dots dots(c, 0, 0, 17, 4);
    int samples[] = {1, 8, 5, -1, 7, 9, 2};
    tui::line(dots, samples, 10);
    std::cout << c.plain();
    for (int y = 0; y < 4; ++y)
        if (c.at(8, y).text != " ") return 1;
}
```

`at` 查的是画布上的字符。点阵里的第 16、17 列按从零起算的列号，都在字符列 8 里。缺口左端最后一点是 11，右边第一点是 22，因而字符列 6 到 10 都该空着。检查正中间的第 8 列，足够发现一条横穿过去的线。

在工程根目录运行：

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui
```

![终端里画出的两段盲文折线，第三个读数和第五个读数之间明显断开](../images/terminal/gap.png)

您拿手指从左边这段线的末尾往右比划一下，中间确实有一截空白。紧接着运行 `echo $?`，原程序的退出码是 0。您还可以运行 `ctest --test-dir build --output-on-failure` 检查原来的两项测试，图中间这一列则是 `tui` 自己查的。

现在只注释掉 `last.reset()`，保留 `continue`。重新构建运行，缺的那笔仍然没人画，左边的 5 却一直留在 `last` 里，等到 7 就把中间连起来了。再看退出码，变成了 1。记得恢复那一行。

还有个容易漏的情况。把图压到只剩几列，缺口两侧有可能挤进同一个字符，甚至同一个点。程序确实没连线，您却未必看得出那里断过。若是拿它来排查设备掉线，笔者还会在图外写上漏了几笔，免得把一张小图放大了才发现问题。

接下来咱们把这张图放进 [TinyMonitor](49-monitor.md)。您会看到，同一段采样在屏幕上还得再画一次，这回留给它的只有一行十八个字符。

对照源码：[`examples/lesson46.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/examples/lesson46.cpp)、[`plot/line.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/plot/line.hpp)。
