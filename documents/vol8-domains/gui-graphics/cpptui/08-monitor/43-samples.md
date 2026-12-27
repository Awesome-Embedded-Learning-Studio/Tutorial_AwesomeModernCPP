---
title: "每秒采十次，一秒的曲线上有几个点？"
chapter: 8
order: 43
description: "CppTUI 第 43 课：亲手写一个采样器，弄明白一秒十赫兹为什么是十一个样本，再拿 span 借用窗口、用 erase 挪走最老的样本，把边界那道算术试坏一回验扎实。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["画了两次，等待动画该转几格？"]
related: ["同一批采样，为什么两幅图看起来不一样？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 每秒采十次，一秒的曲线上有几个点？

上一课咱们在[画了两次，等待动画该转几格？](42-tick.md)里让 Tick 消息每响一次就把动画推到下一帧，当时琢磨的是画面该不该跟着重画走。这回咱们往前迈一步：要画采样曲线，手里得有咱们要画的样本，所以得亲手写一个采样器。动笔之前有个算术问题值得您琢磨：每秒采十次，采满了一整秒，曲线上有几个点？脱口而出的答案是十，可咱们把两端都算了上，零秒的那一刻采一次，一秒整的那一刻再补一次，中间的每隔一百毫秒再采一个，数下来就是十一个了。样本数其实等于频率乘时长再加一，最容易丢的恰好是边界上的两个点。

## 把 main.cpp 换成离线采样实验

咱们想在 `~/my-tui` 工程里把采样器单拿出来验一验，所以暂时不碰界面。做法是把 `main.cpp` 换成一个离线的小实验，只是把塞进去的数据打印出来看，CMake 工程配置和 `spinner.hpp`、`app/` 这些原有的头文件都留在原地，后面想回到带界面的程序，随时想改回去也是能改的。咱们这就动手。

咱们把头文件放在工程根目录，跟已有的 `main.cpp` 挨着，把它保存成了 `probe.hpp`，咱们贴的全文如下。

```cpp
#pragma once
#include <algorithm>
#include <span>
#include <vector>

struct Probe {
    static constexpr int hz = 10;
    std::vector<int> history;
    unsigned sample = 0;
    void push(int value) {
        if (history.size() == 24 * hz + 1) history.erase(history.begin());
        history.push_back(value);
        ++sample;
    }
    std::span<const int> recent(int seconds) const {
        std::size_t wanted = std::clamp(seconds, 0, 24) * hz + 1;
        return std::span(history).last(std::min(wanted, history.size()));
    }
};
```

这一段有四处值得咱们停下来看。`hz` 写成的是 `static constexpr int`，它跟某个具体的采样器对象无关，是这个类型自己的属性，十赫兹这个节拍在编译期就定好了。`history` 是用 `std::vector<int>` 存的样本，容量是卡在 `24 * hz + 1` 的，算下来就是 241 个整数了，够存二十四秒的曲线还带两端。存满了怎么办？咱们用 `history.erase(history.begin())` 把最老的那个样本挪走，再放进新的。`std::vector` 是做不到两头进出都便宜的，队头的样本一删，后面的两百多个整数就得整体往前挪一格。环形队列倒是能让这个搬动消失，可它得自己维护头尾的下标，代码就得多写一截了，241 个整数搬一次的成本微不足道，笔者就选了省心的写法，图的是少维护一份头尾逻辑。

`recent(seconds)` 返回的是 `std::span<const int>`。span 自己是不存数据的，它只是借 `history` 的一段来看看，借用其实意味着不拷贝，调起来是便宜的，可原件一动它就跟着悬空了。让旧借用悬空的改动咱们得看清楚两处：`history` 攒满 241 个以后，每回 `push` 的动作都是删掉队头再追加，队头删掉了以后，后面的两百多个元素就得整体往前挪一格，之前借到的 span 也就跟着悬空了，删完的时候 size 落回 240，随后的 `push_back` 借的是 vector 已经握着的容量，所以它只是把 size 顶回 241 而不再扩容。还没攒到上限的时候，要是剩下的容量不够装了，追加的这一下才可能引发重新分配，旧的 span 也就保不住了，所以咱们的用法是取窗口读完就扔，咱们不把窗口留在 `push` 之后接着用。函数里的 `std::clamp` 把秒数夹在零到二十四之间，想要一秒对应的就是 `10 * 1 + 1` 等于十一个点，而换成两秒就是二十一个，所以十一这个数只在最近一秒的窗口里成立。

还有一处得交代清楚：咱们往 `Probe` 里推的数字其实是模拟的时间，单位设的也是毫秒，而并不真从系统钟上读，这样每个样本的时刻才能逐个对得上。`main.cpp` 咱们贴的全文如下，把它整个换掉就行了。

```cpp
#include "probe.hpp"
#include <iostream>

int main() {
    Probe p;
    for (int tick = 0; tick <= 10; ++tick) p.push(tick * 100);
    auto window = p.recent(1);
    std::cout << "samples=" << window.size() << '\n';
    for (int ms : window) std::cout << ms << " ms\n";
}
```

循环里的 `tick` 从零一直跑到十，所以 `push` 一共执行十一次，正好对应零毫秒到一千毫秒的两端加中间九格，这十一个样本数的是均匀取样而且两端都算进来的情形，中间哪一格漏了采，数出来的样本就得少一个。`recent(1)` 取最近一秒的窗口，咱们把 `size()` 打出来，要的就是 11。

## 构建与实测

咱们在 WSL2 里的 Arch Linux 上做这轮实测，交互走的是 Linux 伪终端，编译器是咱们机器上的 GCC 16.2.1。配置工程用的 cmake 命令，咱们截的输出摘录如下（删节）。

```console
$ cmake -S . -B build
-- The CXX compiler identification is GNU 16.2.1
-- Detecting CXX compiler ABI info - done
-- Configuring done (0.2s)
-- Generating done (0.0s)
-- Build files have been written to: /tmp/cppclass-43.apj1qof7/source/build
```

末行的路径是笔者实测时的目录，您那边会显示您自己的工程目录。

```console
$ cmake --build build --parallel 2
[ 33%] Building CXX object CMakeFiles/tui.dir/main.cpp.o
[ 50%] Linking CXX executable status_test
[ 50%] Built target status_test
[ 83%] Built target tui
[100%] Linking CXX executable text_test
```

上面的摘录有删节，留下的行能看到三份产物都编过了。三份产物里的另外两个测试是前面课程放进工程的，它们没被这回的改动弄坏，所以咱们顺手跑一下确认。

```console
$ ctest --test-dir build --output-on-failure
Test project /tmp/cppclass-43.apj1qof7/source/build
    Start 1: status.line
1/2 Test #1: status.line ......................   Passed    0.00 sec
    Start 2: text.width
2/2 Test #2: text.width .......................   Passed    0.00 sec

100% tests passed out of 2
```

这回的采样实验不读命令行参数，所以咱们直接跑 `./build/tui`，咱们截的输出逐字如下。

```console
$ ./build/tui
samples=11
0 ms
100 ms
200 ms
300 ms
400 ms
500 ms
600 ms
700 ms
800 ms
900 ms
1000 ms
```

咱们数了一遍，得到的正好是十一个样本，头一个的落点是零毫秒，末一个的落点是一千毫秒，所以验收要的首尾两端都在。

## 拿边界试一下坏

少一个点的事，光看跑通的输出验不出来，所以咱们故意把它弄坏一回。咱们把循环条件 `tick <= 10` 改成了 `tick < 10`，等于掐掉了一秒整那次采样，重新构建了以后再跑，窗口里其实只剩十个样本，末一个停在了九百毫秒，一秒整那个点没了。看到这个结果就把条件改回了 `tick <= 10`，再重新构建了一遍，十一个点就原样回来了。边界丢不丢这件事啊，这么试一回比背十遍公式记得牢。

想再往前走的话，课外有一道可选的关卡 CP22 可以当补练，主线其实并不依赖它，所以跳过去也不影响下一课。下一课咱们拿同一批样本按不同刻度各画一幅图，看看两幅图的波动幅度能差出多少，还要把时间窗外的高峰挡在统计外面。

本课的源码在[第 43 课示例代码](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/43)，笔者把它们编译运行过一遍，跟文里的输出对得上。
