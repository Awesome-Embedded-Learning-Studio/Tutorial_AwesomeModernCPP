---
title: "列表滚远了，选中的那一行还在吗？"
chapter: 7
order: 37
description: "滚轮挪窗口，点击与方向键管选中，列表的滚动和选中在这课分了家"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["选中一个汉字，该替换哪几个字节？"]
related: ["确认框外的按钮，为什么点不动？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 列表滚远了，选中的那一行还在吗？

上一课咱们给工程名装好了编辑框（见[选中一个汉字，该替换哪几个字节？](36-editing.md)），左边的目标芯片那一栏还是老样子：`chips` 里囤了五项芯片，屏幕上每次只显示咱们选中的那一项，剩下的四项您得拿方向键换着才能看见。这课笔者把列表滚起来，顺带把一个要是偷懒就会犯的毛病堵在源头：滚动要是也挤进 `chip` 一个变量里，滚轮一转选中的行就得跟着跳。

## 问题出在哪

咱们把现状摊在纸上看一看。`Form` 里所谓的“滚动”，其实是 `chip` 自己加一减一，画的时候也只画 `chips[chip]` 这一行。您想看到全部五项，窗口的位置就得能挪，可挪了窗口，又不想让选中的行跟着动，那就得把两件事的记录分开，各管各的。咱们这课的裁决定成三条：滚轮只改窗口的位置，点击和方向键改选中的行，方向键动完选中的行，咱们再把窗口拉回来，保证选中的行留在看得见的地方。

## 纸上把窗口推一遍

咱们在纸上把窗口推一遍也行，不过咱们直接用数字推。窗口的高度是 3 行，五项芯片的下标是 0 到 4。新成员 `top` 记窗口第一行画的是哪一项：`top` 为 0 的时候屏幕写下标 0..2，滚轮往下一格的时候 `top` 变成 1，写的是 1..3，滚到底的时候 `top` 是 2，写的是 2..4，这就已经到头了，再往下就越过了下标的边界。选中的 `chip` 独自走它自己的 0 到 4，咱们让两边互不打扰。

方向键按下的时候窗口要去追选中的行，咱们把规则写成 `std::clamp(top, chip - capacity + 1, chip)`：选中的行比窗口顶还高，`top` 就被压到选中的行。选中的行掉出窗口底，`top` 就被抬到 `chip - 2` 的位置。选中的行本来就在窗口里的时候，咱们一个都不挪。clamp 这一层咱们省不得，不过滚轮的 clamp 和方向键的 clamp 管的是两件事：滚轮的 clamp 守的是 `top` 自己的合法范围 0 到 2，少了它，滚轮到了底部再多滚一格，`top` 就成了 3，画的时候要访问 `chips[3]` 到 `chips[5]`，可五项芯片的合法下标是 0 到 4，下标 5 指的是并不存在的第六项，这样的越界读在 C++ 里是未定义行为，程序可能当场就崩了。方向键的 clamp 省了倒不会越界，只是选中的行可能掉出窗口，您就看不见它停在哪儿了。

## 拼出 list_form.hpp

咱们新建一个头文件，继承上一课的 `EditForm`，表单其余的部分原样接管：

```cpp
#pragma once
#include "edit_form.hpp"

struct ListForm : EditForm {
    static constexpr int capacity = 3;
    int top = 0;

    bool update(const tui::Event& e, tui::Size s) {
        using namespace tui;
        auto m = e.mouse;
        if (fits(s) && e.kind == Event::pointer && Rect{2, 8, 14, capacity}.contains(m.x, m.y)) {
            int step = (m.action == Pointer::wheel_down) - (m.action == Pointer::wheel_up);
            if (step != 0) {
                top = std::clamp(top + step, 0, int(chips.size()) - capacity);
                return true;
            }
            if (m.action == Pointer::down) {
                focus = device;
                chip = top + m.y - 8;
                return true;
            }
        }
        bool keep = EditForm::update(e, s);
        if (focus == device && (e.text == "\x1b[A" || e.text == "\x1b[B")) {
            top = std::clamp(top, chip - capacity + 1, chip);
        }
        return keep;
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = EditForm::frame(s);
        if (!fits(s)) return c;
        for (int i = 0; i < capacity; ++i) {
            auto label = (chip == top + i ? "> " : "  ") + chips[top + i];
            c.put(2, 8 + i, label, focus == device && chip == top + i ? 7 : 0);
        }
        c.put(2, 12, "已选 " + chips[chip]);
        return c;
    }
};
```

`update` 里的事件分三股走。滚轮那股把上滚下滚折算成 `step` 的加减一，`top` 被 clamp 在 0 到 2 的范围里，返回真就代表这股把事件吃掉了，而 `chip` 一个字节都不动。点击的那股把焦点拨到 `device`，行坐标减去列表顶上的第 8 行得到的是窗口里的行号，还得加上 `top` 才对到数组的下标，`chip = top + m.y - 8` 就把这两步并成了一步。比如您把窗口滚到底再点首行，减出来的行号是 0，加上 `top` 的 2，正好是 F407VE 的下标 2。剩下的事件全交给 `EditForm::update`，方向键落在里面改 `chip` 的值，回来之后咱们补一句 clamp，把 `top` 收进以选中行为准的窗口里。

`frame` 拿基类画好的画布，覆盖的是第 8 到 10 行：选中的行带 `>` 记号，焦点也在芯片上的时候那一行亮起来，底下第 12 行写的是一行 `已选`。`main.cpp` 咱们照上一课换类型：

```cpp
#include "list_form.hpp"

int main(int argc, char** argv) {
    ListForm form;
    return tui::run(form, argc, argv);
}
```

## 编译和跑起来

前面几课的 `CMakeLists.txt` 原样保留，`list_form.hpp` 和 `main.cpp` 都还在原来的顶层，`ui/` 目录咱们接着用。您在 `~/my-tui` 里执行：

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
```

咱们用 `--plain` 模式，它不碰真实的终端，画完一帧就退出了，跑出来的画面是这样的（为方便您对照，行尾的填充空格咱们略去了）：

```text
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

您能看到列表的三行露了脸，而 `>` 停在 F103C8 上。您去掉 `--plain` 敲 `./build/tui` 进交互。咱们用伪终端把滚轮和方向键这一路录下来，笔者逐帧对过每一屏的输出：回放从初始选中开始，滚轮在列表上往下送了两次，动的只有窗口里那三行文字，咱们看着它们换成 F407VE、F407ZG、F411CE，到这里已经到了底，底下的 `已选 F103C8` 纹丝不动，这正是分家要的效果。这时候按一下向下的方向键，选中的行从窗口外的 F103C8 走到 F103RB，咱们看着 `top` 从 2 收回到 1，窗口自己滚了回来，把它送回了视野。

点击是第二场独立的回放，您从初始选择把滚轮甩两下，咱们看着 `top` 从 0 走到 2，再用鼠标点窗口里的 F407VE，`>` 就跳过去了，`已选` 也换了字。接着您再按向下的方向键，选中的行走到 F407ZG，窗口却停在原地不动，因为它本来就在看得见的地方。想退的话，`Ctrl+C` 随时能帮您退出去。

笔者这轮在 WSL2 Arch Linux 的伪终端里回放键鼠、编译实测，用的编译器是 GCC 16.2.1。测试就是您 `~/my-tui` 工程里从前面课沿用下来的老 CTest，也就是从第 6 课沿用的 `status.line` 在第 7 课换成了独立的 `status_test`，和第 10 课注册的 `text.width`，您跑 `ctest --test-dir build --output-on-failure` 能看到 2/2 全部通过。Windows 终端的组合咱们没跑过，鼠标滚轮上报的转义序列各家终端略有出入，实际效果以您的终端为准。

## 动手验一验

咱们从刚启动的画面试起。您在列表上往下滚两次，眼前的三行就换成了 F407VE、F407ZG、F411CE。选中的 F103C8 已经滚出了视野，所以这会儿看不见它左边的 `>`，可底下写的还是 `已选 F103C8`。您再点一下第一行的 F407VE，`>` 才出现在它的左边，底下也跟着换成了 `已选 F407VE`。

## 学有余力的话，去做 CP18

练习库里还给本课配了一道选做题 CP18，练的就是让键盘选中的车次留在视野内，它住在[实验工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/README.md)（参考工程）的练习关里，您照 README 的导出说明用 `cmake -DSTEP=18 -DOUT="$HOME/cpptui-cp18" -P checkpoints/export.cmake` 就能把它单独导出来。练习的起点是您按 End 选中了末班车，画面却还停在原来的顶部。要改的是导出目录里 `cp18-table/practice/libs/ui/src/table.cpp` 的 `Table::reveal`，您要做的就照本课方向键那股的 clamp，按容量和当前下标算出首行允许的范围，把窗口尽量少地挪回去，让您看得见选中的那趟车次，而滚轮翻看别处不许动选中的车次。

## 这课的边界

窗口的高度写死在 `capacity` 里，固定的是 3 行，跟终端的大小无关，五项里多出来的部分全靠滚。滚轮的步长是一格一行，也没有惯性和平滑滚动之类的效果，终端报几格咱们就挪几格。

本课改动的源码住在参考仓库的 course/37 目录，它装的是这一课新增的 `list_form.hpp` 和 `main.cpp` 两个文件，咱们放在这里：[本课源码 course/37 目录](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/37)。
