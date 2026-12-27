---
title: "同一批采样，为什么两幅图看起来不一样？"
chapter: 8
order: 44
description: "CppTUI 第 44 课：把同一批采样按 0..1000 和 200..400 两套刻度各画一幅单行柱状图，看波动幅度在图上差出多少，再让窗外那个 900 的高峰从图和统计里一起消失。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["每秒采十次，一秒的曲线上有几个点？"]
related: ["在一个盲文字符里画八个点"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 同一批采样，为什么两幅图看起来不一样？

上一课咱们在[每秒采十次，一秒的曲线上有几个点？](43-samples.md)里攒出一个能滚动采样的 `Probe`，咱们喊一声 `recent(1)`，最近一秒的十一个样本就递到手上。数有了，咱们这回把它画出来看。画的时候您会遇上一个挺有意思的现象：同一批数画出来，刻度给宽了波动看着温吞，刻度给窄了又显得惊心动魄。咱们把这回事做实，顺便看看时间窗外那个捣乱的高峰是怎么被挡在图和统计外面的。

## 画柱状的小函数住进 plot/

咱们在 `~/my-tui` 工程根目录底下建一个 `plot` 目录，就挨在 `main.cpp` 的旁边：

```console
$ mkdir -p plot
```

咱们把头文件保存成 `plot/bars.hpp`，完整的文件在下面。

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

这个函数有几处值得咱们停下来看。一个样本要落进八个高度级里的哪一级，咱们拿 `std::clamp` 把它夹进 `low` 到 `high` 这段范围，减掉下限就得到它的高度，而乘七除以跨度，得到的商落在零到七之间，正好当 `levels` 的下标。乘七除跨度用的是整数除法，余数直接被扔掉了，四百在零到一千的刻度上只能算出二的商，所以站到的是第三格，这个截断是咱们故意的，而八个字符也确实只有八级可站。`low >= high` 的时候直接还您一个空串，这一行拦住了除零，不然刻度写反了，程序就踩进未定义行为里了。参数的类型照旧是 `std::span<const int>`，函数只借数据看看而不拷贝。咱们在头文件里写上 `inline`，这个函数才能安心地住在头文件里，包含它的那几个源文件，链接的时候也不会打出重定义来。

## 让 main.cpp 换上两套刻度

咱们把 `main.cpp` 整个换掉，完整的文件在下面。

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

咱们在窗口前面塞了一个九百的峰，紧接着的十一个样本里只有第五个是四百，其余的十个全是二百。`recent(1)` 要的是最后十一个，十二次 `push` 里最老的那个九百正好被挤出去，被留在了时间窗外。均值按窗口里的数算，十个二百加一个四百的和是二千四百，咱们拿它除以十一，得到的就是约 218.182。峰值取的是 `std::ranges::max(window)`，它看的只是窗口这个范围，所以拿到的峰值是四百而不是九百。图和统计看的是同一个 `window`，这是咱们有意安排的：挡在窗外的东西要一起消失，不能弄成图上画着、统计里却没有的样子。

还有一句话值得咱们交代。您要是暂停了采样，再换一个时间窗的话，其实均值仍可能变。暂停只是不进新的样本，`recent(2)` 要的是二十一个样本，`history` 里拢共攒下的只有十二个，结果整段都进了统计，那个九百又被捞回来了，均值和峰值当场就换了数。所以这场变化出在取样的时间窗上，十二个数据本身其实一个都没动，被算进统计的样本却换了一批。

## 构建与实测

咱们在 WSL2 里的 Arch Linux 上做这轮实测，交互走的是 Linux 伪终端，咱们用的编译器是 GCC 16.2.1。配置阶段的完整输出贴在下面。

```console
$ cmake -S . -B build
-- The CXX compiler identification is GNU 16.2.1
-- Detecting CXX compiler ABI info
-- Detecting CXX compiler ABI info - done
-- Check for working CXX compiler: /usr/sbin/c++ - skipped
-- Detecting CXX compile features
-- Detecting CXX compile features - done
-- Configuring done (0.2s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/cppclass-44.x4f5b3b3/source/build
```

（末行的路径是笔者当时的实测目录，您那边编出来会落在您自己的工程目录里）

构建的完整输出咱们也贴在下面，能看出来 `tui` 这个目标拿 `main.cpp` 编了出来。咱们这回新添的只有 `plot` 目录，`main.cpp` 里的 `#include "plot/bars.hpp"` 按相对路径把它找了进来，所以 `CMakeLists.txt` 一个字都不用动。

```console
$ cmake --build build --parallel 2
[ 33%] Building CXX object CMakeFiles/status_test.dir/status_test.cpp.o
[ 33%] Building CXX object CMakeFiles/tui.dir/main.cpp.o
[ 50%] Linking CXX executable status_test
[ 50%] Built target status_test
[ 66%] Building CXX object CMakeFiles/text_test.dir/text_test.cpp.o
[ 83%] Linking CXX executable tui
[ 83%] Built target tui
[100%] Linking CXX executable text_test
[100%] Built target text_test
```

```console
$ ctest --test-dir build --output-on-failure
Test project /tmp/cppclass-44.x4f5b3b3/source/build
    Start 1: status.line
1/2 Test #1: status.line ......................   Passed    0.00 sec
    Start 2: text.width
2/2 Test #2: text.width .......................   Passed    0.00 sec

100% tests passed out of 2

Total Test time (real) =   0.00 sec
```

这课的程序不读命令行参数，咱们直接跑 `./build/tui`，输出的每一行都原样贴在下面。

```console
  0..1000 mA  ▂▂▂▂▂▃▂▂▂▂▂
200..400  mA  ▁▁▁▁▁█▁▁▁▁▁
mean=218.182 peak=400 mA
```

![根据两行方块字符重绘：同一组 11 个采样点在两种纵轴范围内看起来差别很大，峰值始终是 400 mA](../images/lesson44-scale.png)

咱们把两幅图摆在一起，一眼就看出差距了。宽刻度上四百那个峰只比邻居高了一级，曲线看着安安静静的。窄刻度把零到二百这段没用的空间裁掉了，四百顶到了满格，邻居沉到了最低，波动就被放大成一根孤零零的柱子。底下那行统计是两幅图共用的，统计里的 218.182 和 400 也没变，两幅图画的自始至终都是同一批数据，笔者换的只是纵轴的刻度。

## 改端点试试错位

刻度只管图而不管统计，咱们故意把它弄坏一回看清楚。您把第一个调用里的 `0, 1000` 改成 `0, 100`，重新构建好了再跑，所有的样本都被夹到了上限一百上，整行的方块全部顶格，底下的 `mean` 和 `peak` 纹丝不动。图这时候已经跟数据对不上了，可统计还在老老实实地报真话，错位就是这么看出来的。看到这一整行黑块的时候，您就把端点改回 `0, 1000`，重新构建好了，两幅图就原样回来了。

想再往前走的话，课外还有一道可选关卡 CP23 给您当补练，主线其实不依赖它，跳过去也不影响下一课的学习。下一课咱们不满足于一行八级的高度，要在一个盲文字符里画出两列四行的点阵，画图这件事就会正式从主程序里分出去了。

咱们把本课的源码放在这里：<https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/44>
