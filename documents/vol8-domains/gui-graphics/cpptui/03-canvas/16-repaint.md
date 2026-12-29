---
title: "16 · 改颜色、换宽字和缩放后的重画"
chapter: 3
order: 16
description: "同样长的一串指令能把字画成两种颜色。直接查找设色、补空格和清屏的指令，辨认画布内容与终端画面的差别。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["15 · 画面没变，还要再发一遍吗？"]
related: ["17 · 在终端画出四路模拟波形"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 16 · 改颜色、换宽字和缩放后的重画

请您把「时钟」的「时」画成黄色，笔者来检查。您把[上回算出来的长度](./15-delta.md)给我看，18 个字节。再让我看一眼 `plain()`，写的也是「时钟」。没问题了吧？

还真不行。您把黄色的 33 偷偷换成红色的 31，指令一样长，打印出来的字也一样。笔者得看看您给终端的那串东西里到底写了个什么数。

## 有一格空白，反倒得专程去画

动手前，您不妨回到[前面那张四列画布](./15-delta.md)，把宽字换成一个窄字。注意这回 `A` 写到「时」的**左边**，和[最初那次覆盖](./13-cells.md)正好差了一列。您觉得只给终端写一个 `A` 够了吗？

要是只看新画面，`A` 和「钟」之间什么都没有，好像可以略过。可旧画面里这个位置是「时」的续格。如今要它显示一个独立的空格，新画布上存的是 `" "`，宽度为 1，已经不能按续格跳过去了。笔者不想指望各家终端在覆盖宽字时碰巧都帮我把右半边处理好。既然画布说这里是空格，就把这个空格也写出去。

桌面上挪一扇窗也有类似的麻烦。假如您只重画窗户挪过去的地方，原来挡住的桌面谁来补？GUI 里常说的**失效区域**，就是原来的画面已经不能接着用、得请程序重画的那一片。比如 [Qt 的绘图事件](https://doc.qt.io/qt-6/qpaintevent.html)会带上请求重画的区域。这里咱们用两张完整的画布比较，才发现这个空格也在要更新的范围里。

## 直接在指令里找一找

请保留 `~/my-tui/base/paint.hpp` 里比较整个 `Cell` 的写法，只换 `main.cpp`。第一回 `draw` 的返回值故意没接，您想想，要是连这次调用也去掉，后面查到黄色还能说明渲染器认得颜色的变化吗？

```cpp
#include "base/paint.hpp"
#include <iostream>

int main() {
    tui::Canvas c(4, 1);
    tui::Renderer renderer;
    c.put(0, 0, "时钟", 36);
    renderer.draw(c);
    c.put(0, 0, "时", 33);
    auto tint = renderer.draw(c);
    c.put(0, 0, "A");
    auto narrow = renderer.draw(c);
    auto resize = renderer.draw(tui::Canvas(3, 1));
    if (!tint.contains("\x1b[33m") || !narrow.contains("\x1b[1;2H\x1b[0m ")) return 1;
    if (c.plain() != "A 钟\n" || !resize.starts_with("\x1b[2J")) return 1;
    std::cout << c.plain() << "color, blank, resize ok\n";
}
```

删掉第一回 `draw`，黄色的「时」就是渲染器第一次见到的画面。它会清屏全画，哪怕您把新旧两格的比较改成只认文字，这个检查也能通过。头一次画青色，正是为了让第二次只剩下颜色不同。

再看 `narrow.contains` 的参数，右引号前面有个很不起眼的空格。`\x1b[1;2H` 要求光标到终端第 1 行第 2 列，`\x1b[0m` 复位显示属性，到这里还一个字都没写。末尾的空格才是咱们要找的字。`c.plain()` 另外查了一次 `A 钟\n`，免得指令里找到了空格，画布上的「钟」却挪了地方。

## 窗口窄了一列，哪儿还能沿用？

这里笔者偷了点懒。`resize` 直接交给渲染器一张三列宽的空画布，并没有真的去拖动终端窗口。原来第 2、3 列合起来有个「钟」，现在第 3 列已经不在了。即便左边几个坐标还能对上，也不能凭新画布里的内容推断终端把旧行折到了哪儿。于是只要宽或高有变化，就把整块显示区当成失效区域，清屏重画。`starts_with` 查的正是开头那条清屏指令。

至于打印出来为什么还有「钟」，请您看清 `renderer.draw(tui::Canvas(3, 1))` 和 `c.plain()` 用的是哪两张画布。接下来在 `~/my-tui` 里运行：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

<details>
<summary>主程序编译结果和原有的状态行、文字宽度测试</summary>

```text
[ 83%] Built target tui
```

```text
100% tests passed out of 2
```

</details>

下面这条命令才会执行新写的四个判断：

```bash
./build/tui
```

![A 和钟之间留有一格空白，第二行打印 color, blank, resize ok](../images/terminal/erase.png)

现在把 `c.put(0, 0, "时", 33)` 中的 33 换成 31，下面检查 `\x1b[33m` 的地方别动。重新构建，运行 `./build/tui`，您会发现连 `A 钟` 也没了。这时请紧接着敲 `echo $?`，退出码是 1。程序在检查 `tint` 的地方就返回了，还没走到打印那一行。把 31 改回 33，重新编译运行，确认两行输出都回来了。

::: warning 找到了指令，还没检查终端怎样执行它
这个程序只把纯文本和检查结果写到了标准输出。它既没把那几串控制序列交给终端，也没检查实际的光标位置。将来若把相邻的字合起来一次写，画面可能依旧正确，查找整段定位指令的测试却需要跟着改。
:::

如果您想连终端一起试，可以另做一个实验，轮流把「时」和 `A` 画上去，共画六十帧。每帧把 `draw` 的返回值写出去并刷新输出，帧与帧之间稍停一会儿，给自己留点时间观察。再手动改变传给 `Canvas` 的尺寸试试。单拉伸终端还不够，现在的程序根本没去问窗口有多大。

这时您还可以留意光标。它跟着最后写的字走，末尾的 `\x1b[0m` 没有挪动它。将来要是想让光标停在输入框里，就得等这一帧画完，另外再发一条定位指令。

参考工程的 [`examples/lesson15.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/examples/lesson15.cpp) 留的是上面那组指令检查。两个汉字用了这么久，也该让「时钟」真的动一动了。接下来咱们把它[画成 SPI 总线上的时钟信号](./17-signals.md)。
