---
title: "把文字画在自己的区域里"
chapter: 6
order: 32
description: "CppTUI 第 32 课：新建 Painter 把文字按可用列数居中摆在按钮格子里，装不下的部分裁掉，绘图与点击共用同一份矩形"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["多加一个按钮，剩余的宽度怎么分？"]
related: ["用一个字符画出上下两盏灯"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 把文字画在自己的区域里

咱们在[多加一个按钮，剩余的宽度怎么分？](31-flex.md)里给三枚按钮分配了 1、2、1 的权重，加一和清零各占了 12 列，加十独拿了 24 列。您对着画面看，三块站牌全都顶在各自格子的左沿，加十右边空出了一大条空白，看着就像没排完似的。本课就给文字配上自己的小区域：站牌在自己的格子里居中摆，格子装不下的时候把多出来的部分裁掉。工程还是咱们一直在改的 `~/my-tui`，咱们在它上面接着改。

## 新建 ui/painter.hpp

上一课的 `flex_counter.hpp` 和 `ui/layout.hpp` 一个字不动，咱们在 `ui/` 目录下新建 `painter.hpp`，全文咱们贴在下面：

```cpp
#pragma once
#include "buttons.hpp"

namespace tui {
struct Painter {
    Canvas& canvas;
    Rect area;
    void centered(int line, std::string_view text, int ink = 0) {
        if (line < 0 || line >= area.h || area.w <= 0) return;
        auto used = width(text);
        int pad = used < static_cast<std::size_t>(area.w) ? (area.w - int(used)) / 2 : 0;
        canvas.put(area.x + pad, area.y + line, text, ink, area.w - pad);
    }
};
}  // namespace tui
```

咱们把一块矩形区域连同画布一起交给 `Painter` 这个类型保管，里面的坐标全按局部坐标算：`line` 0 是 `area` 顶上那一行，`pad` 从 `area` 的左沿量起，真正落到画布上的位置是 `area.x + pad`。上一课布局写进 `box` 的坐标是画布全局坐标，`x` 从画布左缘的边距 1 起算、`y` 固定是 3，所以上节的绘图和命中都直接拿 `box` 当画布坐标用。`Painter` 这回新立了另一套：坐标按递进来的矩形左上角算，所以画之前得加上 `area` 的原点才落回画布，落到的地方跟命中判断读的 `box` 是同一处。您把一块矩形递到它手里，画的人就只管框内的行号和空隙，就不用再惦记全局位置了。

居中那行算的就是 `(area.w - used) / 2`，左边留的空等于总宽减文字宽再折半。末尾那个预算参数才是裁剪的机关：`put` 的预算按列数算，中文字占的是 2 列，预算之内画得下的才写，超出的部分停在框边上，一格都是越不过去的。装不下的时候 `pad` 干脆取 0，文字就从框的左沿顶起，超出框宽的字不画，右边到框边上就停住了，伸不到隔壁按钮的格子里。开头的范围检查遇着越界的请求就直接 return，咱们也就不用到处补判断，它连一个字都不给咱们画，也不给咱们报错。咱们拿上面的例子对照坐标就能查到它的脾气：您拿两种试法去探它，一种是怎么越行号，您把 `line` 给到 `area.h` 或者比它还大，另一种是怎么越宽度，您把 `area.w` 给成 0 或者负数，两种都走不到画的那一行，您在画面上看到的就是那一行空着。

## 新建 centered_counter.hpp

咱们在工程根目录新建 `centered_counter.hpp`，全文咱们贴在下面：

```cpp
#pragma once
#include "flex_counter.hpp"
#include "ui/painter.hpp"

struct CenteredCounter : FlexCounter {
    tui::Canvas frame(tui::Size s) {
        auto c = FlexCounter::frame(s);
        for (auto& b : row.children) {
            auto r = b->box;
            c.put(r.x, r.y, std::string(r.w, ' '));
            tui::Painter{c, r}.centered(0, "[ " + b->label + " ]", b->pressed ? 7 : 0);
        }
        return c;
    }
};
```

咱们是站在上一课的肩膀上画的：`FlexCounter::frame` 已经把左对齐的站牌、计数和提示行全画好了，`CenteredCounter` 拿到它画好的画布之后，只对按钮的那一块动手改。每个按钮拿与自己等宽的 `r.w` 个空格把旧站牌盖掉，再让 `Painter` 用同一个矩形把居中的新站牌画回去。多写的就是这几格擦除用的空格，您数一数就看得出来，`FlexCounter` 的原布局一个字没改，加十、间隔、余数的分配规则都沿用上一课的。

要紧的一点别误会：点击的判断读的还是 `box` 这个矩形，您点站牌两边的空白照样算点这枚按钮，上一课的命中范围一格没缩。绘图和命中共用的就是同一个矩形，好处是它们说的永远是同一套话，画面上的格子在哪里，能点的地方就在哪里，不会出现画的一套、点的一套。

## 替换 main.cpp

咱们把入口里的 `FlexCounter` 换成 `CenteredCounter`，整个文件替换成下面的这几行：

```cpp
#include "centered_counter.hpp"

int main(int argc, char** argv) {
    CenteredCounter counter;
    return tui::run(counter, argc, argv);
}
```

## 编译跑一把

咱们在 `~/my-tui` 里照旧跑三步：

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 52 8
```

您数 `--plain 52 8` 输出的 8 行纯文本时，别漏了开头和结尾的空行。咱们只略去了行尾补齐宽度的空格：

```text

 计数  0
 ▼
   [ 加一 ]           [ 加十 ]           [ 清零 ]

 a 加一   z 清零   Q 退出
 Tab 选择   Enter 确认

```

咱们拿纸上的计算核一核：加一分到了 12 列，站牌占了 8 列居中摆着，两边各空出了 2 列，所以左沿多出 2 个空格。加十分到的是 24 列，两边各空出了 8 列。清零跟加一的一样。三块的左沿都比格子的左沿缩进去了，左边空出的格数跟纸上算的一样。咱们回到 `~/my-tui` 工程根目录里跑 `ctest --test-dir build --output-on-failure`，通道与文本宽度的旧测试照常通过，这一课没碰它们验的东西。

咱们在 52 列 8 行的伪终端里跑 `./build/tui`，特意点了第 4 行第 16 列。您对着上面的画面数一数，那里正好是加十站牌左边的空白。您按下鼠标时，只有第 23 到 30 列的 `[ 加十 ]` 反了色，咱们点的空白处颜色没变。可您一松手，计数就变成了 10。整个按钮格子您都能点，反色的却只有站牌。

咱们接着敲 `z`，计数就清回了 0。咱们退出程序，终端也就恢复到了原样。Tab、回车这几样咱们也过一遍，基类画的东西被咱们擦了重画，行为是不该有变化的，有变化就是改坏了。

请您运行 `./build/tui --plain 20 8`，算一算每个按钮还能给文字留几列。再换一个比按钮更宽的标题，检查它是否从局部第 0 列开始画，右边的按钮有没有被盖住。标题放得下时，您可以比较两侧的空格数，看看它们相差几列。

本课源码：[`centered_counter.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/centered_counter.hpp)、[`examples/lesson32.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/examples/lesson32.cpp)、[`ui/painter.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch06-widgets/ui/painter.hpp)。
