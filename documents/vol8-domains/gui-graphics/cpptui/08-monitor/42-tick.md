---
title: "画了两次，等待动画该转几格？"
chapter: 8
order: 42
description: "CppTUI 第 42 课：亲手写一个只听 Tick 钟声的等待动画，画面随时都可以重画，只有收到 Tick 才转到下一帧，再用快慢两档转速验收它。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["表单上哪些框线可以去掉？"]
related: ["每秒采十次，一秒的曲线上有几个点？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 画了两次，等待动画该转几格？

上一课咱们在[表单上哪些框线可以去掉？](../07-board/41-whitespace.md)里把表单上多余的框线撤掉了，这回咱们接着做等待动画。动笔之前有个问题咱们得想清楚，就是画面每重画一次的时候，动画是不是就该跟着转一格？听着倒是挺自然，可您顺着推一步就会发觉不对。重画多半是按键引起的，谁的键盘敲得勤，谁的动画就转得快，没人碰的时候它就一直僵在原地。所以咱们不让重画顺手去推动画，画面本身怎么重画都行，而帧序号只有收到一条叫 Tick 的消息才加一，咱们看到的动画也就只在这时候转到下一帧。

## Tick 是谁敲的钟

Tick 是框架按固定间隔发给您的一次提醒。咱们把 `~/my-tui` 里那套框架循环翻开看一圈，它住在前面课程已经放进工程的 `app/run.hpp` 和它引来的头文件里。循环里有个叫脏标记的东西：哪个按键让画面内容变了，它就把脏标记点亮了，于是下一圈循环照着重画了一遍。动画的帧序号在这套循环里没人替您动，框架只管每隔 `interval()` 这么长的时间发一条 Tick，您在处理 Tick 的地方把帧序号加一，咱们看到的画面才往前走。所以重画和推进从此就分开了，您把画面画得再勤，钟没响的时候，画面上那根转动的表针就一格都不转。

## 代码：一个只听钟声的 Spinner

咱们把头文件放在工程根目录，就挨在 `main.cpp` 的旁边，文件名咱们定为 `spinner.hpp`，全文咱们摆在下面。

```cpp
#pragma once
#include "app/run.hpp"

struct Spinner {
    int phase = 0;
    int delay = 200;
    std::chrono::milliseconds interval() const { return std::chrono::milliseconds(delay); }
    bool update(const tui::Event& e, tui::Size) {
        if (e.kind == tui::Event::tick) phase = (phase + 1) % 4;
        if (e.text == " ") delay = delay == 200 ? 600 : 200;
        return e.text != "q" && e.text != "Q";
    }
    tui::Canvas frame(tui::Size s) const {
        tui::Canvas c(s.cols, s.rows);
        c.put(0, 0, std::format("{} 等待采样  {} ms", "|/-\\"[phase], delay));
        c.put(0, 2, "空格换速度  Q 退出");
        return c;
    }
};
```

`phase` 是四帧表针 `"|/-\\"` 的下角标，咱们每回加一之后对 4 取余，转满一圈的时候又回到竖线。`interval()` 是框架向视图问节拍的接口，咱们把 `delay` 包成毫秒数递上去，您一按空格，`delay` 就在 200 和 600 的两档之间换挡。还有个细节值得您知道：框架发现 `interval()` 变了，会把下一次 Tick 的闹钟从当下重新起算，所以换挡之后表针要安静等满一个新间隔才会动，这是框架自己的行为，不代表它卡了。

`main.cpp` 咱们只换视图的类型，改完的全文摆在下面。

```cpp
#include "spinner.hpp"

int main(int argc, char** argv) {
    Spinner spinner;
    return tui::run(spinner, argc, argv);
}
```

## 构建与实测

工程配置沿用前面的，笔者没动它，所以直接配置一遍再构建，两条命令的输出咱们分开摆。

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
-- Build files have been written to: /tmp/cppclass-42.qyg0rhsz/source/build
```

（以上是笔者原样抄下来的输出，末行是笔者实测目录，您那边的路径会是您自己的工程目录）

```console
$ cmake --build build --parallel 2
[ 33%] Building CXX object CMakeFiles/tui.dir/main.cpp.o
[ 33%] Building CXX object CMakeFiles/status_test.dir/status_test.cpp.o
[ 50%] Linking CXX executable status_test
[ 50%] Built target status_test
[ 66%] Building CXX object CMakeFiles/text_test.dir/text_test.cpp.o
[ 83%] Linking CXX executable text_test
[100%] Linking CXX executable tui
[100%] Built target text_test
[100%] Built target tui
```

（两个测试目标的编译行咱们也一并抄了，输出咱们原样搬过来的）

带参数跑的时候只出一张静态画，笔者用 `./build/tui --plain 32 4` 得到的画面如下（行尾补齐到三十二列的空格咱们略去了，属于笔者摘录的删节）：

```text
| 等待采样  200 ms

空格换速度  Q 退出
```

静态模式下咱们看不见动画，想看表针转起来的话，您得不带参数直接跑 `./build/tui`，进了交互模式等上一阵子，应该就能看到那根表针从竖线换成斜杠的了。快慢对照就是本课的验收：默认的间隔是 200 毫秒一格，您按一下空格就切到 600，转速慢成原来的三分之一，再按一下又切回来了。

## 一个能试坏的实验

把 `update` 里推进 `phase` 的那一行从 `tick` 分支挪出去，咱们让它对每个事件都执行，然后咱们重新构建再跑。照循环的写法推下去的话，您按任意键的那一下，画面就重画了一回，表针其实也跟着跳一格，动画速度从此绑在您敲键盘的手速上，标题问的毛病就摆在眼前了。看完之后咱们把那一行放回 `tick` 分支，转速重新只听钟的，两档的对比也照旧生效。

## 补练与源码

现成关卡 CP19 留给学有余力的您当补练，题面咱们这里就不复述了。本课的源码在仓库里整份可查，入口咱们放在这里：[课程 42 的完整源码](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/42)。下一课咱们来写采样器，咱们按每秒十次采满一秒，采出来的就是十一个点，边界怎么不丢，到时候算给您看。
