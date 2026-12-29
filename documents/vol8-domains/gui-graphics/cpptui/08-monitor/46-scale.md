---
title: "46 · 同一批采样，为什么两幅图看起来不一样？"
chapter: 8
order: 46
description: "让一个 400 mA 的峰在两把刻度上各画一次，再把时间窗往前推，看看图形和统计各自什么时候该变。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["45 · 每秒采十次，一秒的曲线上有几个点？"]
related: ["47 · 在一个盲文字符里画八个点"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 46 · 同一批采样，为什么两幅图看起来不一样？

您先用手挡住下面这幅图左边的数字，只看中间那一根柱子。要是有人把这两张图发到群里，问您换了一块电源以后，电流的波动是不是小多了，您敢答吗？

![同一秒的电流，换了两种纵轴范围。上图的峰只比旁边高一级，下图却从最低一级跳到了满格](../images/lesson44-scale.png)

笔者没换电源，连数组都懒得换。十一个数里有十个是 200 mA，中间有一个 400 mA。把手拿开，您看下面那幅图的纵轴是从哪儿开始的？

## 那根最矮的柱子也有 200 mA

如果要回答「现在离电流表 1 A 的量程上限还有多远」，笔者会挑上面那幅。刻度从零起，400 mA 还没到一半。如果在调一段程序，偏想看清楚哪个时刻从 200 mA 跳到了 400 mA，下面那幅倒是更显眼。不过，您千万别拿下面两根柱子的高度去估计电流相差几倍。200 mA 已经落在了图的下边沿。

GUI 里的图表控件要做这么一次换算。您交给它的是毫安，它手里有的是一段可以画图的高度。拿读数减去下限，再除以上下限的差，就知道这个数落在这段高度的几成。要是熟悉网页绘图，您可以看看 D3 的[线性比例尺](https://d3js.org/d3-scale/linear)，那里把输入这一段叫作 `domain`，输出那一段叫作 `range`。

轮到终端就有点麻烦了。笔者想在仪表盘右边放上四条通道各自的简图，每张图只分到一行高，怎么画四成高的柱子呢？

翻翻 Unicode 里的[方块字符](https://www.unicode.org/charts/PDF/U2580.pdf)，从 `▁` 一直排到 `█`，现成的八种高度。要是给这八个字符编上号，第一个是 0，最后一个就是 7。所以咱们算完比例还要乘 7，把结果当下标用。**下标 0 也有一小截墨迹**，否则看见空白，您还以为这里少了个读数呢。

## 换个纵轴，用不着去改采样器

回到 `~/my-tui`，在 `main.cpp` 旁边建个目录：

```console
$ mkdir -p plot
```

把下面这个函数放进 `plot/bars.hpp`。它只向调用方要一段读数和两个端点，所以拿[上回写的采样器](45-samples.md)来画行，拿自己随手写的数组来也行。

```cpp
#pragma once
#include <algorithm>
#include <span>
#include <string>
#include <string_view>

namespace tui {
inline std::string bars(std::span<const int> data, int low, int high) {
    constexpr std::string_view levels[] = {"▁", "▂", "▃", "▄", "▅", "▆", "▇", "█"};
    std::string result;
    if (low >= high) return result;
    for (int v : data) {
        auto height = std::clamp(v, low, high) - static_cast<long long>(low);
        result += levels[height * 7 / (static_cast<long long>(high) - low)];
    }
    return result;
}
}  // namespace tui
```

您拿 400 代进去算算。`400 × 7 / 1000` 得 2.8，这里的除数和被除数都是整数，按 C++23 的[整数除法](https://en.cppreference.com/w/cpp/language/operator_arithmetic.html)取到的是 2，对应 `▃`。旁边的 200 算出来是 1，对应 `▂`。两个读数差了一倍，落到字符上只差了一级。把连续的高度分到有限的几档里，咱们叫它**量化**。您再往 200 上加 1 mA，数字变了，图未必动。

再看另一把刻度，`low` 是 200，`high` 是 400。原来那个 200 减去下限就剩 0，而 400 正好取到下标 7。开头那两幅图的差别就出在这里。

那两处 `static_cast<long long>` 也有讲究。假设您以后拿它画正负都有、跨度很大的读数，即使两端各自都能放进一个 32 位的 `int`，它们的差也未必放得下。所以在这里常用的 32 位 `int`、64 位 `long long` 的环境里，笔者在减法之前就把一端转宽了，后面乘 7 也有地方放。要是等减完才转，前面的减法就可能已经溢出了。

::: warning 超过量程的数怎么画
这里用 C++23，[std::clamp](https://en.cppreference.com/w/cpp/algorithm/clamp.html) 从 C++17 起就有。它把超出范围的值限制在相应的端点上，因而 900 和 400 在第二幅图上都会顶格。若您要靠仪表发现超限，笔者建议额外标出越界读数，单看满格分辨不出来。`low >= high` 时这里直接返回空串，既避开了上下限相同的除零，也不会把颠倒的范围交给 `clamp`。
:::

## 数组里明明有个 900，峰值怎么成了 400

给 `main.cpp` 换上下面这段。笔者特意在那十一个数前头又添了一笔 900 mA。您看它能不能把均值也带上去。

```cpp
#include "plot/bars.hpp"
#include "probe.hpp"
#include <iostream>
#include <numeric>

int main() {
    Probe p;
    p.push(900);
    for (int i = 0; i <= 10; ++i) p.push(i == 5 ? 400 : 200);
    auto window = p.recent(1);
    std::cout << "  0..1000 mA  " << tui::bars(window, 0, 1000) << '\n';
    std::cout << "200..400  mA  " << tui::bars(window, 200, 400) << '\n';
    std::cout << "mean=" << std::accumulate(window.begin(), window.end(), 0.0) / window.size()
              << " peak=" << std::ranges::max(window) << " mA\n";
}
```

在工程目录里跑一遍：

```bash
cmake -S . -B build
cmake --build build --parallel 2
```

```console
$ ctest --test-dir build --output-on-failure
    Start 1: status.line
1/2 Test #1: status.line ......................   Passed    0.00 sec
    Start 2: text.width
2/2 Test #2: text.width .......................   Passed    0.00 sec

100% tests passed out of 2

Total Test time (real) =   0.00 sec
```

上面的测试仍然只管状态行和文字宽度。您单独运行 `./build/tui`，终端打出来的是这三行：

![同一批采样在 0 到 1000 mA 和 200 到 400 mA 两种范围内画出的柱形图，均值 218.182 mA，峰值 400 mA](../images/terminal/scale.png)

您从 `p.push(900)` 开始数，一共有十二笔。`recent(1)` 只给了末尾十一笔，`i == 5` 的那一笔恰好排在这十一笔的正中间。十个 200 加上一个 400，一共 2400，除以 11 便是上面的均值。`std::accumulate` 和 `std::ranges::max` 看的都是同一个 `window`，谁也没见过那笔 900。

现在请您只改第一处 `bars` 的上限，把 1000 写成 100。重新构建，一整行柱子全满了，下面的峰值有没有动？把上限改回去，再把 `p.recent(1)` 换成 `p.recent(2)`，这次别动刻度。两秒原本能放 21 个点，手里只有 12 个，于是全进来了，900 这才算进峰值，均值也变成了 `(2400 + 900) / 12 = 275` 毫安。

这下即使您按了暂停，读数一个都不再进来，光是换时间窗，统计也有理由跟着变。等会儿写仪表盘时还要回来试这个。

不过拿 `▁` 到 `█` 画主图，笔者自己不大满意。一条从左下往右上走的细线，本来只想让那几个经过的地方亮起来，怎么下面全给填上了？咱们换一组[能单独点亮八个位置的字符](47-braille.md)试试。

对照源码：[`examples/lesson44.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/examples/lesson44.cpp)、[`plot/bars.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch08-monitor/plot/bars.hpp)。
