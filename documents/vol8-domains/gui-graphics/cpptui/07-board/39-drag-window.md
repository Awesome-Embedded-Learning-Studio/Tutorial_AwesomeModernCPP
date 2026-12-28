---
title: "移动和缩放窗口时，谁处理 Esc？"
chapter: 7
order: 39
description: "记录窗的标题栏能拖着走，右下角的加号能拽着改大小，拖着时按 Esc 窗弹回原位还开着，再按一下才关窗。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["确认框外的按钮，为什么点不动？"]
related: ["进度条还在走，工程名已经改了"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 移动和缩放窗口时，谁处理 Esc？

上一课 [确认框外的按钮，为什么点不动？](38-modal.md) 咱们把模态和事件分发展开了，`~/my-tui` 里的记录窗能开能关。不过的话，它开在了哪儿，就一直在哪儿待着不动了，咱们动不了它，标题栏看着是标题栏的样子，您真伸手去摸，是摸不到什么手感的，右下角那个 `+` 也只是画出来的一个角标。这一课咱们给记录窗装上拖动和缩放，顺手把 Esc 的处理次序排清楚，因为拖着的时候按一下，和空着的时候按一下，在咱们手里本来就是两回事，不然您想后悔都找不着地方。

## 拖动从按下那一刻开始登记状态

咱们在 `Windows` 里放一个 `Drag` 结构，记四样东西：按下时窗口的矩形 `before`、按下点的坐标 `x` 和 `y`，还有一个用来区分挪窗和拽角的 `resize` 标记。咱们把它装在 `std::optional` 里，空着就说明咱们现在没在拖。鼠标按下的时候咱们查两处位置：点落在标题行 `p.y == y` 上，就开一次挪动的登记。点落在右下角的 `x + w - 1, y + h - 1` 上，就开一次缩放的登记。别的位置点了只算普通点击，所以照旧交给上一课的 `Dialogs::update` 处理。这一步咱们只登记不动窗，窗要到鼠标移动的判断里才跟着走。

## 挪和缩，都靠差值加范围钳制

登记开好了之后，每个鼠标事件进来的时候，咱们就拿当前坐标减掉按下时的坐标，得到的偏移记作 `dx` 和 `dy`。挪窗就是把 `before` 的左上角加上这组偏移，缩窗就是把 `before` 的宽高加上它。加完了不能直接写回去，咱们用 `std::clamp` 把结果按在终端里头：宽最少 24 列、高最少 6 行，再大也越不过右边界和下边界的范围，挪窗也是同样的道理，所以窗口整个都得留在屏幕内。鼠标松开的时候，`Pointer::up` 就把登记清掉了，这次拖动就算结束了。咱们看 `Windows::update` 里直接返回 `true` 的地方，一处是处理拖动的鼠标事件，另一处是按 Esc 撤销拖动的时候。您要是在拖动时按了 Tab，这个键还是交给上一课的 `Dialogs::update` 处理。

画的部分一行都不用加。上一课 `frame` 里画出的标题行和右下角的 `+`，这一课正好成了两处现成的落点，咱们把事件接上去，画布自然就对得上了。

## Esc 排在两层，次序就是行为

`update` 的开头有一句 `if (drag && e.text == "\x1b")`：手里还有登记的时候按 Esc，咱们就把窗口恢复成 `before` 记下的原位，顺手把登记清掉了，事件也就到此为止了。窗其实还开着，只是这一下拖动作废了。等登记空了，再按 Esc 才落到 `Dialogs::update` 的老路上，也就是去关窗了。同一个键呀，就靠判断的次序分出了两个意思，头一下是您的后悔，第二下才是真正的关闭。这个次序值得您当习惯养起来，因为撤销排在了关闭的前头，等于给您留了一条后悔路。

终端尺寸的变化是另一路。`Event::resize` 一到咱们手里，咱们就把窗口放回 `{18, 5, 36, 8}` 这个初始位置，手里的登记也一并清掉，免得咱们拿一组对不上新屏幕的偏移接着拖。

## 动手做个实验

您可以做个实验，把 `if (p.action == Pointer::up) drag.reset();` 这一行注释掉了再编译。松开了鼠标之后，拖动的登记并不会清掉，状态就那么悬着。鼠标松了手，终端通常就不上报普通移动了，所以您多半看不到窗跟着光标走，看得见的症状是 Esc 变了性子：您第一下按下去，落进的是拖动的恢复分支，窗弹回您按下时的位置，咱们手里的登记这才清掉，您再按一下，窗才算是真的关了。把这个判断装回去了再重新编译，松了手就停，Esc 回到两段式的本职。这么一来，您对拖动状态为什么必须收尾，就有体感了。

## 编译与运行

咱们沿用前面的 `CMakeLists.txt`，所以不添新的目标。请您新建头文件 `windows.hpp`，再用下面的第二段代码替换原来的 `main.cpp`，`dialogs.hpp` 和更早的头文件都不用动。

```cpp
// windows.hpp
#pragma once
#include "dialogs.hpp"

struct Windows : Dialogs {
    struct Drag {
        tui::Rect before;
        int x, y;
        bool resize;
    };
    std::optional<Drag> drag;

    bool update(const tui::Event& e, tui::Size s) {
        using namespace tui;
        accepted = false;
        if (e.kind == Event::resize) {
            window = {18, 5, 36, 8};
            drag.reset();
        }
        if (drag && e.text == "\x1b") {
            window = drag->before;
            drag.reset();
            return true;
        }
        if (layer == history && e.kind == Event::pointer && fits(s)) {
            auto p = e.mouse;
            auto [x, y, w, h] = window;
            if (p.action == Pointer::down && window.contains(p.x, p.y)) {
                bool corner = p.x == x + w - 1 && p.y == y + h - 1;
                if (corner || p.y == y) drag = Drag{window, p.x, p.y, corner};
            }
            if (drag) {
                auto b = drag->before;
                int dx = p.x - drag->x, dy = p.y - drag->y;
                if (drag->resize) {
                    window.w = std::clamp(b.w + dx, 24, s.cols - b.x);
                    window.h = std::clamp(b.h + dy, 6, s.rows - b.y);
                } else {
                    window.x = std::clamp(b.x + dx, 0, s.cols - b.w);
                    window.y = std::clamp(b.y + dy, 0, s.rows - b.h);
                }
                if (p.action == Pointer::up) drag.reset();
                return true;
            }
        }
        return Dialogs::update(e, s);
    }
};
```

```cpp
// main.cpp
#include "windows.hpp"

int main(int argc, char** argv) {
    Windows form;
    return tui::run(form, argc, argv);
}
```

咱们回到工程目录编译：

```console
$ cmake -S . -B build
$ cmake --build build --parallel 2
$ ./build/tui --plain 68 24
                        TinyBoard  模拟配置

  工程名                             ▄█▄▄█▄
  温度记录仪                        ██▀██▀██
                                     ▀█▀▀█▀

  目标芯片
  > F103C8                          [x] USART
    F103RB                          [ ] SPI
    F407VE

  已选 F103C8                       采样频率  21 Hz
                                    -----#----------------------

  [预览]        [记录]

  Tab 切换   空格勾选   方向键调整   Q 退出

```

加了 `--plain` 是给无终端环境用的直绘，命令摆在画面的上头，画面的行尾填充空格咱们略去了，方便咱们对照。拖动这些交互得在真实的终端里做，去掉参数的话，咱们直接拿 `./build/tui` 把程序跑起来，试完了 Ctrl+C 退出。您点 `[记录]` 开窗，再按住它的标题栏拖，窗就跟着您的手走，也出不了屏幕。揪住右下角的 `+` 往右下拉，窗也就变宽变高了，往回缩到 24 列 6 行就缩不动了。拖着的时候按 Esc，窗弹回按下前的位置还开着，您再按一下才收得了窗。您工程里从前面课就登记好的 `status.line` 和 `text.width` 两条 CTest 测试这回也没受影响，`ctest` 跑下来照样是全部通过的：

```console
$ ctest --test-dir build --output-on-failure
100% tests passed out of 2
```

下一课咱们处理一个隐蔽的问题，打开预览的时候把配置存个副本，趁着进度条还在走的工夫，咱们把工程名改掉，等记录翻开了，里面该是预览时的旧名字。窗口能挪能缩了之后，该把哪一个时刻的状态存下来，咱们就得讲究了。

本课源码：[`examples/lesson39.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/examples/lesson39.cpp)、[`windows.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/windows.hpp)。
