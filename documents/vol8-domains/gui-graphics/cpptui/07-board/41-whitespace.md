---
title: "表单上哪些框线可以去掉？"
chapter: 7
order: 41
description: "CppTUI 第 41 课：Ctrl+L 在粗框、细线与纯空白三种版式间切换，输入一点不受影响，表单上多余的框线一条条撤掉。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["进度条还在走，工程名已经改了"]
related: ["画了两次，等待动画该转几格？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 表单上哪些框线可以去掉？

上一课咱们在 [进度条还在走，工程名已经改了](40-snapshot.md) 里把应用做成了带进度的过程，`~/my-tui` 还是咱们熟悉的那个工程目录。开工之前笔者给自己布置了两个任务：找到勾选框里的 USART，把采样频率的数值改一次。结果两个任务都挺费眼的，上一课的画面上一条分组线都没有，标签和字段都挤在一块了，咱们得来回扫好几遍才敢确定看的是哪一组。所以这一课还是不添功能，咱们拿同一套内容比较三版分组，看看表单上的哪些线值得留。

## 同一个任务，三种版式

对照试验咱们这么设计：做的是控制变量，咱们一个字都不改内容，动的只有线。上一课的画面还没画用来分组的框线，所以起点那版是咱们这一课给表单铺上去的粗框，由 `study.hpp` 的版式 0 画出两道横线和一道竖线，用意是帮咱们分组，可横竖线把每个标签都框成了候选项，反而分散咱们的注意，您看到采样频率那一行的时候也容易愣一下，咱们得停下来确认它到底属于哪一组。

版式咱们准备了三版：起点是刚说的粗框，第二版把粗框换成了细线，第三版再把咱们的两道横线和竖线一起去掉，分组全靠的是空白，三版的内容一个字不动。咱们跑起来按几下 Ctrl+L，把三版分别截了图摆在一起，差别其实很直白。细线版的分组还在，只是看着没那么扎眼了。纯空白的那一版呢，标签靠上下留白还是分得清的。这么一比咱们就能看出，竖线和组间空白扛的是分组，组内的线扛得更多的是干扰。倒是有一处容易看混，采样频率底下的滑轨虚线三版里都在，位置又紧贴着字段的底边，扫快了就像一道分组线，其实它是 `TinyBoard` 自己画的滑轨控件，跟咱们的版式线不相干，咱们看图的时候别把它数进去。

## study.hpp：三种版式一个按键

![从三帧纯文本输出中截取同一片表单区域，比较粗线、细线与只靠留白的分组方式](../images/lesson41-frames.png)

按这么比出来的结果落代码，咱们新建 `study.hpp`，继承上一课的 `TinyBoard`，加一个 `style` 成员来记当前的版式。

```cpp
// study.hpp
#pragma once
#include "board.hpp"

struct BoardStudy : TinyBoard {
    int style = 0;
    bool update(const tui::Event& e, tui::Size s) {
        if (e.text == "\x0c" && layer == none) {
            style = (style + 1) % 3;
            return true;
        }
        return TinyBoard::update(e, s);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = TinyBoard::frame(s);
        if (!fits(s) || layer != none) return c;
        c.put(2, 21, "Ctrl+L 换版式");
        if (style == 2) return c;
        auto vertical = style == 0 ? "┃" : "│";
        auto horizontal = style == 0 ? "━" : "─";
        for (int y = 2; y <= 15; ++y) c.put(s.cols / 2 - 1, y, vertical);
        for (int x = 1; x < s.cols - 1; ++x) {
            c.put(x, 2, horizontal);
            c.put(x, 15, horizontal);
        }
        return c;
    }
};
```

这段代码咱们分两段看。按键这一段是这么写的：Ctrl+L 的控制字符是 `"\x0c"`，咱们收到就给 `style` 加一取模，三种版式也就轮着来了。条件里的 `layer == none` 是说，确认框、记录窗这些弹层开着的时候，按键就穿透给了 `TinyBoard`，版式还是不动的，省得您关弹窗的时候画面还换了模样。其余的事件咱们原样交给基类，输入行为也就一点没变了。

画这一段是接着底稿来的：`TinyBoard::frame` 画完底稿，空屏的时候咱们在底部补一行 `Ctrl+L 换版式` 的提示。`style == 2` 的时候就直接交还底稿，咱们加的横线竖线一条不画，分组就全交给空白了，标题、滑轨和进度条照旧是由 `TinyBoard` 自己画的，本来就是控件的一部分。`style` 等于 0 和 1 的时候画同样的位置，只是粗细不一样：0 用的是 `┃` 和 `━`，1 用的则是 `│` 和 `─`，所以把粗框换成细线只动字符，逻辑是不动的。

## 编译与运行

咱们在 `main.cpp` 里把 `#include "board.hpp"` 换成 `#include "study.hpp"`，再把 `board` 的类型从 `TinyBoard` 改成 `BoardStudy`。`CMakeLists.txt` 和 `board.hpp` 等文件咱们沿用上一课的版本，编译的目标也不变。

```cpp
// main.cpp
#include "study.hpp"

int main(int argc, char** argv) {
    BoardStudy board;
    return tui::run(board, argc, argv);
}
```

咱们回到工程目录编译，按 0 号版式跑了一遍看看。画面是按字符对齐的，行尾本来垫了一串空格，为方便您对照，填充空格咱们略去了，行数和行首的位置都没动：

```console
$ cmake -S . -B build
$ cmake --build build --parallel 2
$ ./build/tui --plain 68 24
                        TinyBoard  模拟配置

 ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━
  工程名                         ┃   ▄█▄▄█▄
  温度记录仪                     ┃  ██▀██▀██
                                 ┃   ▀█▀▀█▀
                                 ┃
  目标芯片                       ┃
  > F103C8                       ┃  [x] USART
    F103RB                       ┃  [ ] SPI
    F407VE                       ┃
                                 ┃
  已选 F103C8                    ┃  采样频率  21 Hz
                                 ┃  -----#----------------------
                                 ┃
 ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

  [预览]        [记录]

  [--------------------] 0%

  Ctrl+L 换版式
  Tab 切换   空格勾选   方向键调整   Q 退出

```

您在终端里运行 `./build/tui`，把光标移到工程名的编辑框里，随手打一个可辨认的字进去，名字也就成了 `温度记录仪2`。您连按几次 `Ctrl+L`，看看粗线、细线和留白轮换的时候，刚才打的字还在不在。打开确认框再按同样的键，咱们就看不到版式变化了。试完了用 `Ctrl+C` 退出。

咱们在自己的 `~/my-tui` 工程里沿用了 `status.line` 和 `text.width`，下面只摘录测试结果的汇总行：

```console
$ ctest --test-dir build --output-on-failure
100% tests passed out of 2
```

切到只用留白的版本，您再找一次 `USART` 和采样频率。咱们把频率读数放在了滑轨的正上方，去掉分组线后还能看出它们的关系吗？您可以把读数往上挪一行再比较，看看留白多在了哪里。

本课源码：[`main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/main.cpp)、[`study.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/study.hpp)。
