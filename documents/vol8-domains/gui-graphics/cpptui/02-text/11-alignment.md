---
title: "数字变长了，怎么让单位留在原位？"
chapter: 2
order: 11
description: "CppTUI 第 11 课：给 base 加一个不截断的 field，用空白和对齐让读数表立起来，等宽字格不等于字节。"
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["拿自己的终端核对列宽"]
related: ["往“时”字的右半格写一个 A"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 数字变长了，怎么让单位留在原位？

上节课咱们在自己的终端里数清了列宽，“A中B”里的“中”占两格是您亲眼数出来的，“时钟”两个字占的是四格，则是第 8 课的程序量给咱们看的。咱们今天接着在 `~/my-tui` 里干活，问题也就换成了更像真软件的场面：咱们想让状态栏摆出几行读数，读数里的数字会变长，而单位得留在原来的列上。

## 问题出在哪

咱们回到 `main.cpp`，把文件里的内容整个换成下面的程序。程序里咱们写了两个循环，第一个循环就是没排版的版本，它输出的三行读数全都顶着左边写，第二个循环用上了咱们马上要写的 `field`，排出来的样子等编译跑起来您就能见到：

```cpp
#include "base/align.hpp"
#include <iostream>

int main() {
    struct Reading {
        const char* label;
        const char* value;
    };
    Reading rows[] = {{"SCK", "9.5"}, {"时钟", "19.5"}, {"备用", "100.0"}};
    for (const auto& row : rows) {
        std::cout << row.label << ' ' << row.value << " Hz\n";
    }
    std::cout << '\n';
    for (const auto& row : rows) {
        std::cout << tui::field(row.label, 8, false) << tui::field(row.value, 6, true) << " Hz\n";
    }
}
```

然后咱们新建一个文件 `base/align.hpp`，内容给您列在下面：

```cpp
#pragma once
#include "text.hpp"

namespace tui {
inline std::string field(std::string_view text, std::size_t space, bool right) {
    auto used = width(text);
    std::string pad(space > used ? space - used : 0, ' ');
    return right ? pad + std::string(text) : std::string(text) + pad;
}
}  // namespace tui
```

咱们把 `align.hpp` 放进 `base` 目录，让它和上节课的 `text.hpp` 挨着，头文件里已经写了 `#include "text.hpp"`，所以 `CMakeLists.txt` 不用动，`base` 这个接口库本来就把整个目录开放给了 `tui`。

## field 在做什么

`field` 收三个参数：一段文字、给它留的格数、靠左还是靠右。它自己用上节课的 `tui::width` 数文字占几格，差的格数补成空格。头一种坏法是余量算成了负数，`space - used` 是无符号数的减法，一旦您的 `space` 比 `used` 小，结果就会绕回一个巨大的数，空格能补到天荒地老，所以代码里用 `space > used` 拦了一下，不够排时余量就记成零了，余量算成负数的坏法咱们就在源头挡住了。截断它就管不了了，文字比留的格子宽时一个字都不削，整段就原样伸出去了，挤到旁边的列是调用者的责任，这层防护咱们没有写，数值传小了屏幕就会乱。

咱们在等宽字体里看到“时钟”两个汉字占了四格，而字符数其实只有两个，所以补空格得按 `width` 数出来的格数算，按 `text.size()` 数字节就补错了。格数和字节是对不上的，所以排法一变，您读起来的省力程度就差得远，本课的对照实验比的就是排法之间的差别。

## 编译和测试

咱们还是在 `~/my-tui` 目录里照旧走四步：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

咱们跑 `cmake` 那步时它会输出一串配置信息，最后停下来的位置就是 `Build files have been written`，剩下的检测行笔者就从略了。`ctest` 这次报出来的是两个测试：

```text
100% tests passed out of 2

Total Test time (real) =   0.00 sec
```

咱们看到 `status.line` 和 `text.width` 都绿了，说明上节课的列宽没被咱们碰坏。咱们跑 `./build/tui`，跑出来的是两段：

```text
SCK 9.5 Hz
时钟 19.5 Hz
备用 100.0 Hz

SCK        9.5 Hz
时钟      19.5 Hz
备用     100.0 Hz
```

代码块里的对齐要在等宽字体下看才成立，笔者在这里提醒您一句，就不套进代码了。各家终端的字体不同，汉字实占两格的前提下，第二段的读数应该竖着看齐，要是您的终端把汉字排得不满两格，上节课观察表里记下的字体差异又会冒出来。

笔者还给读者留了一个可调的旋钮：您把标签的格数从 `8` 改成 `10`，或者把数值的格数改成 `8`，缝的宽窄马上就不同，排出来的松紧感值得各跑一遍感受。实验做坏了也不用慌，格数不过是个参数，改回 `8` 和 `6` 就复原了，咱们本课全部的改动只有两个文件。

## 三版对照，挑一版

![根据两段输出标出小数点的位置，固定标签列宽后右侧的三个小数点排在同一列](../images/lesson11-alignment.png)

您刚跑出来的两段输出就是本课的验收题，您逐行扫到行尾就能比出大小。第一段是顶着左边的一版，数字一变长的时候，`Hz` 的位置就跟着变了。第二段是咱们用 `field` 排的，标签留在左边的八格里，而数值靠右补到六格，`9.5`、`19.5`、`100.0` 都写成了一位小数，靠右对齐之后小数点竖成了同一列，`Hz` 也落回了同一列，一列小数点替您省掉了逐行找位数的那步。笔者挑的是第二版，挑它的理由在人眼上，数字的尾巴齐了，扫一眼顺序和大小就都有了。

第三版中间留白是选做的：感兴趣的话，您在 `align.hpp` 里照着 `field` 的样子写一个 `center`，左边补余量的一半，右边补剩下的，再把您的三行读数居中排出来，您把它们跟第二版摆在一起比一比，看哪版您读着省力。

还有一层区分值得咱们交代：`field` 管的只是占几格，数字本身的格式是另一件事。上面说的小数点同列，前提是三行的数值都写成一位小数，哪天有一行写成了 `9.50`，小数点就错开了，格子保证不了位数。您想锁住位数，就得在格式化里统一成固定的位数，两条路常常是搭配着用的，咱们本课只搭好格子这一层。

想看 `field` 不截断的样子，咱们把格数改小试一回：您把 `main.cpp` 里的两个格数从 `8` 和 `6` 改成 `3` 和 `2`，重新编译了再跑一遍，标签挤在了一起，数值伸出留好的格子，`Hz` 全乱了，程序倒是照常跑到了最后一行，截断的脾气您就亲眼看到了。

下一节该回答为什么需要画布了，一格记什么、宽字的续格怎么记，答案都在那儿等着咱们。

## 源码

本课源码：[`base/align.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/base/align.hpp)、[`main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/main.cpp)。
