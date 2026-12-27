---
title: "仪表盘只剩三十列，保留什么？"
chapter: 8
order: 48
description: "CppTUI 第 48 课：窗口缩到三十列八行，继承 Monitor 并在子类写同名 frame，收起缩略图留下主图、读数和按键提示，再窄只剩一行放大提示，最窄一列也留着 Q 能退。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["暂停 TinyMonitor，为什么还能切换时间窗？"]
related: ["用伪终端检查退出后的屏幕和输入"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 仪表盘只剩三十列，保留什么？

上一课咱们把 TinyMonitor 组装完，而在[暂停 TinyMonitor，为什么还能切换时间窗？](47-monitor.md)里留了个门槛，窗口不到 68 列 15 行的尺寸就只给一行提示。这一课咱们把这个门槛往下压，咱们做一个窄屏实验，30 列 8 行的窗口也要能看曲线，再窄咱们才退到提示，而最窄到一列也得留着退出的路。

## 窄屏要保住什么

![按仪表盘输出重绘的三档布局，88 列时能看到右侧缩略图，30 列时保留主图，29 列时提示放大窗口](../images/lesson48-responsive.png)

咱们拿上一课 88 列 26 行的画面当底子往下砍。上一课咱们一共扣了 24 列，左边咱们留白占了 1 列，右边剩下的 23 列归四条缩略图，咱们觉得窄屏里它们是头一个该走的，砍掉以后主图能拿回整行的宽度。读数行咱们也压短：`#241` 这类编号咱们砍掉，均值和峰值这一行咱们也不要，咱们只留通道名、最新读数、时间窗和暂停状态。按键提示咱们得留着，因为它是咱们唯一的说明书，只是咱们把每个词压到最短。真正放不下的时候咱们就给一行放大提示，提示里照样带 Q 的退出字样，而退出这件事在任何尺寸都不能断。

## 继承 Monitor，子类写同名 frame

咱们在 `~/my-tui` 工程里往前做，这一课咱们新建一份 `responsive.hpp`，再把原有的 `main.cpp` 换成调它的入口，新的头文件跟 `main.cpp` 待在同一个目录里。

本课沿用的文件咱们点一遍名，主图用的 `plot/dots.hpp` 出自第 45 课，折线用的 `plot/line.hpp` 出自第 46 课，条形用的 `plot/bars.hpp` 出自第 44 课，而 `probe.hpp` 咱们是第 43 课拿回来的，`monitor.hpp` 咱们是第 47 课拿回来的，这些咱们都不用动，您要动的就是新建的 `responsive.hpp` 和换掉的 `main.cpp` 两份。

`responsive.hpp` 的全文咱们贴在下面。继承就是拿一个现成的类当底子造新类，而在子类里写一个同名的成员函数，就是把继承来的版本换成咱们自己的，这两件事在 C++ 里写出来就这么几行，咱们边看边说：

```cpp
#pragma once
#include "monitor.hpp"

struct Responsive : Monitor {
    tui::Canvas frame(tui::Size s) const {
        if (s.cols >= 68 && s.rows >= 15) return Monitor::frame(s);
        tui::Canvas c(s.cols, s.rows);
        if (s.cols < 30 || s.rows < 8) {
            c.put(0, 0, "Q 退出  请放大到 30x8");
            return c;
        }
        auto data = probes[channel].recent(windows[window]);
        c.put(0, 0,
              std::format("{} {}  {}s  {}", labels[channel], data.back(), windows[window],
                          paused ? "暂停" : "模拟"));
        tui::Dots dots(c, 0, 1, s.cols, s.rows - 2);
        tui::line(dots, data, 100);
        c.put(0, s.rows - 1, "↑↓通道 ←→时窗 空格暂停 Q退出");
        return c;
    }
};
```

头一行 `struct Responsive : Monitor` 就是继承的写法，咱们让 Responsive 把 Monitor 的采样、暂停和按键处理全部拿过来用，而咱们自己只写一个和基类同名的 frame，update() 咱们一行都没抄，所以空格暂停和方向键换窗在窄屏里照样能用，这就是继承给咱们省下的力气。frame 里咱们分了三档，大窗口咱们直接 `Monitor::frame(s)` 交回原版，30 列 8 行到门槛之间咱们画窄屏帧，再往下咱们就只给一行提示。窄屏帧里咱们让主图拿满 `s.cols` 列、`s.rows - 2` 行，上下咱们各留一行出来给读数和提示。

`main.cpp` 咱们只动两处，一处把 include 的头文件换成 `responsive.hpp`，另一处咱们把对象类型换成 Responsive，其余咱们照旧：

```cpp
#include "responsive.hpp"

int main(int argc, char** argv) {
    Responsive monitor;
    return tui::run(monitor, argc, argv);
}
```

交给 run 的是 Responsive 本身，而 run 是一个模板，它按对象手里的类型调用 frame，咱们这版同名函数走的是编译期的静态选择，而虚函数那一套在这里帮不上咱们，所以画出来的必然是咱们的新帧。这一点咱们不用猜，下面的实测输出自己会说话。

## 构建与实测

咱们这轮实测在 WSL2 里的 Arch Linux 上做，交互走的是 Linux 伪终端，而咱们用的编译器是 GCC 16.2.1。配置和构建的输出咱们摘了一段，长日志里咱们只留配置收尾和构建收尾，其余的咱们省去。

咱们配置工程，您照着敲下面的命令：

```bash
cmake -S . -B build
```

输出咱们只留了配置收尾这几行：

```text
-- The CXX compiler identification is GNU 16.2.1
-- Configuring done (0.2s)
-- Build files have been written to: /tmp/cppclass-48.zwwz9jqk/source/build
```

接着您构建：

```bash
cmake --build build --parallel 2
```

构建的输出咱们只留收尾：

```text
[ 66%] Building CXX object CMakeFiles/text_test.dir/text_test.cpp.o
[ 83%] Linking CXX executable text_test
[ 83%] Built target text_test
[100%] Linking CXX executable tui
[100%] Built target tui
```

输出里的路径是笔者实测的目录，您那边会是您自己的工程目录，摘录里的 `text_test` 是工程里早就有的测试目标（咱们省去的还有 `status_test`），所以您看到别的目标名也不用奇怪。

大窗口这一档的输出咱们看了一眼，跟上一课的输出几乎一样，所以 88 列 26 行的摘录咱们只贴标题行、均值峰值那一行和底部的按键提示行，中间的缩略图整块还有主图的盲文波形咱们整行省去，行尾的空格咱们也删了，行内截了一半的波形不展示，免得您以为画面里真有那样一条断线：

```bash
./build/tui --plain 88 26
```

```text
 电流 mA 77   12s   #241  模拟采样
 均值 46.5  峰值 78
 ↑↓ 通道   ←→ 时间窗   空格暂停或继续   Q 退出
```

咱们把窗口压到 30 列 8 行，下面的输出保留了原来的八行，只略去了行尾的填充空格：

```bash
./build/tui --plain 30 8
```

```text
电流 mA 77  12s  模拟

⡴⠒⠒⢦          ⡰⠒⠒⢦          ⡠⠒
⠁   ⠱⡀       ⡜⠁   ⠱⡀       ⡜⠁
     ⠙⡄    ⢀⠎      ⠘⣄    ⢀⠎
      ⠈⢦⡀ ⡠⠋        ⠈⢢⡀ ⡠⠊
        ⠉⠉            ⠈⠉
↑↓通道 ←→时窗 空格暂停 Q退出
```

咱们对着这一帧看，缩略图没了，主图拿满了整行，而读数和提示还在。这一帧出自咱们的 Responsive，而 Monitor 在这个尺寸只会给“请放大到 68x15”的那一行，所以咱们知道选中的是子类这版 frame。咱们再缩到 29 列 8 行，下面只贴有字的第一行，后面的七行空白就略去了：

```bash
./build/tui --plain 29 8
```

```text
Q 退出  请放大到 30x8
```

您再砍到一列宽：

```bash
./build/tui --plain 1 8
```

```text
Q
```

这一回咱们也只贴了第一行，后面的七行空白照旧略去。您看窗口窄到只剩一列，提示开头的 `Q` 还在。

## 缩窗再拉宽

`--plain` 只能给咱们看静态帧，您不带参数跑 `./build/tui` 进交互模式。您选好通道和时间窗，把窗口缩到出现放大提示的时候，再拉宽看看读数那一行的档位。咱们选的档位都存在 `Monitor` 里，改了尺寸也不会变。核对完了再把窗口缩到一列宽，您按 `Q` 看程序能不能照常退出。按了 `Q` 终端窗口还在，可您再启动程序就是另一次会话了，所以得在退出前比较缩窗前后的档位。

## 试坏再改回的实验

咱们拿大窗口那道分岔下手，咱们把 frame 里 `if (s.cols >= 68 && s.rows >= 15) return Monitor::frame(s);` 这一整行删掉，删完咱们单独编译了一份改动版，真的跑了一遍 88 列 26 行，咱们把命令和画面贴在下面：

```bash
g++ -std=c++23 -Wall -Wextra -Wpedantic main.cpp -o variant
./variant --plain 88 26
```

摘录咱们留了头尾，中间那一大截空行加盲文咱们省去，行尾的填充空格照旧略去：

```text
电流 mA 77  12s  模拟

……
↑↓通道 ←→时窗 空格暂停 Q退出
```

画面跟咱们从代码上推的一样，任何尺寸都落进了 Responsive 自己的帧：88 列 26 行里缩略图、均值峰值那一行和宽版的读数格式全都消失了，只剩一条窄图顶着大片的空。看完您把这一行放回去再构建，大窗口回到上一课的样子，而 30、29、1 三种测试宽度下咱们画出的窄屏帧照旧，实验咱们就收在这里。

下一课咱们换个检查方向，[用伪终端检查退出后的屏幕和输入](../09-integration/49-restore.md)要用程序模拟终端，被测的还是您手里这版 Responsive 仪表盘，咱们去核对 Q 和 Ctrl+C 退出以后，输出里有没有重新显示光标、关闭 SGR 鼠标编码和退出备用屏幕的指令。

本课的源码咱们放在这里，您想对照就点过去：<https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/48>
