---
title: "少了一段采样，折线该在哪里断开？"
chapter: 8
order: 46
description: "CppTUI 第 46 课：新增 plot/line.hpp 把采样值摊到盲文点阵上再插值连成折线，用负数当缺失值让线在缺口处断开，讲端点映射、除零防护与插值步进的取舍。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["在一个盲文字符里画八个点"]
related: ["暂停 TinyMonitor，为什么还能切换时间窗？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 少了一段采样，折线该在哪里断开？

上一课咱们在[在一个盲文字符里画八个点](45-braille.md)里建好了 `plot` 库，两列四行的盲文字符已经能接住坐标了，可当时丢进去的点是散的。散点能看出的是位置，走势却得靠看图的人自己脑补，所以这一课咱们把点连成线，顺带处理一个躲不开的情况：采样中间缺了一段的话，线不能替没测到的数据编造，咱们就得让它在那里断开。验收是造一段中间缺值的序列，咱们要求图上正好空出一段，其余的地方都还连贯。

## 缺失值怎么表示

咱们在样本里写个 -1，描线遇到它的时候就把笔提起来，然后咱们再从下一段重新起笔。笔者得提醒一句，其实本课拿负数当哨兵就是为了图省事，要是哪天画的量本身能取负数，比如零下的温度，这个哨兵就误伤了，到时候咱们得换成别的记号，或者干脆传 `std::optional` 来表示缺失的量。哨兵要挑一个数据域里到不了的值，挑之前得想清楚它真的到不了。

## plot/line.hpp 全文

`plot` 目录就在 `main.cpp` 的旁边，咱们把新头文件保存成 `plot/line.hpp`，全文咱们放在下面。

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

咱们挑几处取舍说一说。横坐标的取法，咱们把第 i 个样本均匀摊到 0 到 `dots.width() - 1` 上，点阵的宽度就是它能摆下的点数，上一课就交代过这个了。要是咱们只拿到一个样本，分母就成了零，所以咱们单独给 x 一个 0，除零就堵在了源头。纵坐标的乘法咱们抬到 `1LL` 再除，样本量或者 scale 一大的时候，`int` 对着 `int` 相乘的结果就会悄悄溢出，而 `1LL` 把乘法表达式的类型抬成了 `long long`，类型给宽了一点，总比咱们事后查乱码要省心，不过它护住的只是乘法本身，别处的整数运算该防还是得另外防。相邻的两点之间，咱们按 dx 和 dy 里大的那个数走步，中间的落点用四舍五入取整，两点几乎重合的时候 steps 是 0，循环自然就不进去了，咱们也就不用再防一次除零。负数样本来了就把 `last` 清空，后面的点没了前驱，线就从那里断了，缺口咱们让它如实空着。

## main.cpp 全文与实测

这一课咱们把 `main.cpp` 整个换掉，换完之后的全文咱们放在下面。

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

咱们这组样本一共七个，`dots.width()` 给的是 34，按公式 x 取的是 i*33/6 的整数部分，所以左边三个摊完，末点 i=2 落在了 x=11，也就是零基第 5 格的位置，右边的首点 i=4 落在 x=22，也就是第 11 格的位置，中间第 6 到 10 格正好是空的。咱们打完整幅图以后就逐行查第 8 列，`c.at(8, y)` 数的是零基的第 8 个字符，盖的是 x=16 和 17，落在了缺口正中间，只要看到四个字符里有一点冒了出来就返回 1，空出一段来才算过了关。

咱们这轮实测在 WSL2 里的 Arch Linux 上做，交互走的是 Linux 伪终端，编译器用的是 GCC 16.2.1，配置阶段的命令输出摘录如下，笔者删掉了不相干的几行。

```console
$ cmake -S . -B build
-- The CXX compiler identification is GNU 16.2.1
-- Configuring done (0.2s)
-- Build files have been written to: /tmp/cppclass-46.5dn6lslq/source/build
```

咱们这回写的 `line.hpp` 是纯头文件，跟着 `main.cpp` 一起就编过了，所以咱们这一课不用动 CMakeLists。

```console
$ cmake --build build --parallel 2
[ 50%] Linking CXX executable status_test
[ 50%] Built target status_test
[ 83%] Linking CXX executable tui
[ 83%] Built target tui
[100%] Linking CXX executable text_test
[100%] Built target text_test
```

上面的构建输出笔者做了删节，列表里的 `status_test` 和 `text_test` 是工程里早就有的测试目标，跟这一课要画的东西没有关系。

```console
$ ./build/tui
  ⢀        ⢀⡠⠔⡄
 ⢀⠎⠉⠢⢄     ⠁  ⠘⡄
⢀⠎             ⠘⡄
⠊               ⠈
```

上面的画面咱们贴的时候保留了每行左侧和中间的点位，行尾垫的填充空格就略去了。左边三个样本连成一截上升又回落的线，右边三个连成了另一截，中间是整段的空白，缺口咱们就这样空着不补。退出码咱们也实测过，另跑了一遍 `./build/tui` 接上 `echo $?`，回显的是 0。咱们跑 `ctest --test-dir build --output-on-failure` 也报两例全过，输出笔者做了删节，咱们的验收过关。

## 试坏再改回的实验

缺口是 `last.reset()` 那一行守出来的，所以咱们就冲它下手，把 `last.reset();` 换成了一行注释，`continue;` 倒是留着不动，这样负数样本跳过的只是自己，前驱却不清了，然后咱们重新构建再跑。按插值的脾气，左边末点和右边首点之间会被中间的落点连起来，第 8 列该冒出点来了，退出码也跟着变成了 1，图上被悄悄接上的线就回来了。看完咱们把注释改回 `last.reset();` 再构建，空白回来了，退出码归了 0，断线的道理算是亲手过了一遍。

下一课的正题就在[暂停 TinyMonitor，为什么还能切换时间窗？](47-monitor.md)里：咱们把零件组装成 TinyMonitor，要解决的就是画面冻结之后键盘还得有反应这件事。

咱们把这一课的源码放在这里：<https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/46>
