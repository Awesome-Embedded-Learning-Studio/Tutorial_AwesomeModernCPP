---
title: "27 · 给 TinyScope 换一套配色"
chapter: 5
order: 27
description: "让通道名和波形一起换色，比较终端的默认前景色和调色板里的白色，再看看只改颜色时渲染器能不能发现。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["26 · 拖到一半按 Esc，分隔线回到哪儿？"]
related: ["28 · 关掉颜色、放下鼠标，再操作一次逻辑分析仪"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 27 · 给 TinyScope 换一套配色

终端里的白字，和终端里的白字，有什么区别？

笔者没打错。您要是用着浅色背景的终端，下面这行命令可能比笔者解释半天都管用。先退出正在跑的 TinyScope，在 Bash 里试试：

```bash
printf '\033[0mSCK  默认样式\033[37m    SCK  白色\033[0m\n'
```

您那边两份 SCK 一样亮吗？哪怕这回看着一模一样，也请您换个底色相反的终端主题再试一次。

左边的 `0` 把字符样式复位，文字跟着终端的默认前景色走。右边的 `37` 指定用调色板里叫作「白色」的那一项。浅底的终端完全可以把默认前景设成深色，却仍然把那一项白色配得很浅。要是程序好心替您把所有字都刷成了白色，您可能还得眯起眼睛去找它们。

## 让那个画时钟的人少操点心

请您打开 `scope.hpp`，在 `frame` 里找一下 `colors[i]`。头一处在 `c.put` 里，给通道名上色。第二处隔了两行，传给画波形的 `wave`。这两个地方要是各写一份颜色，哪天您只记得改一个，左边名字是青的，右边却得去找一条绿线。

笔者更愿意让画波形的函数只管电平高低。咱们把颜色按用途取个名字，譬如「时钟线用的颜色」，至于这套主题里时钟该画成青色还是亮绿，去同一张表里问。图形界面给这种用途起了个名字叫**颜色角色**。您翻翻 [Qt 的 QPalette](https://doc.qt.io/qt-6.8/zh/qpalette.html)，会看到 `Button` 和 `ButtonText` 分别指按钮底色和按钮上的文字。程序可以换整套调色板，画字的人还照样问它要 `ButtonText`。

咱们用不到这么多角色。TinyScope 里四路信号的顺序恰好固定，就借用 `tui::names` 的下标。拿第一路 SCK 来说，查每套表的第一个数就行。这里用的是终端选择字符样式的 SGR 编号，您可以在 [xterm 的控制序列说明](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)里查 `Character Attributes`。

| 通道 | 初始配色 | 按一次 T | 按两次 T（默认样式） |
| --- | --- | --- | --- |
| SCK 时钟 | 36 青 | 92 亮绿 | 0 |
| MOSI 发送 | 33 黄 | 96 亮青 | 0 |
| MISO 接收 | 35 品红 | 93 亮黄 | 0 |
| CS 片选 | 34 蓝 | 95 亮品红 | 0 |

您看，第二套连色相也换了。要是把第一套的青色记成「这肯定是 SCK」，换完您就会找到 MOSI 上去。通道名可得留着。

## 改完了配色，按三次 T 怎么又变了

接着[能拖动分隔线的版本](./26-splitter.md)，在 `~/my-tui` 新建 `tiny_scope.hpp`：

```cpp
#pragma once
#include "ui/splitter.hpp"

struct TinyScope : DragScope {
    int theme = 0;
    bool update(const tui::Event& e, tui::Size size) {
        if (e.text == "T" || e.text == "t") {
            constexpr std::array<int, 4> styles[] = {
                {36, 33, 35, 34}, {92, 96, 93, 95}, {0, 0, 0, 0}};
            theme = (theme + 1) % 3;
            colors = styles[theme];
            return true;
        }
        return DragScope::update(e, size);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = Scope::frame(s);
        if (s.cols >= 46 && s.rows >= 14) c.put(27, 13, "←→ 调宽  T 换色");
        return c;
    }
};
```

收到 `T` 或 `t`，`theme` 从 0 走到 1，把 `styles[1]` 交给 `Scope` 里的 `colors`。再按两下，先取 2，再回到 0。其余输入仍交给 `DragScope::update`，您也不用为了换颜色把分隔线挪回去。

您可能想问，刚刚才在[写通道开关](./24-channels.md)的时候说过，能算出来的数尽量别存两份，现在有了 `theme`，怎么还存一份 `colors`？

因为咱们拿来接着用的 `Scope::frame` 已经在读 `colors` 了。笔者想少动一点旧代码，就得接受一个麻烦。您改了 `styles[0]`，忘记改 `Scope` 里 `colors` 的初值，刚启动和按完三次 T 明明都是主题 0，看到的颜色却可能不一样。您可以把 `styles[0]` 里的 36 暂时换成 31 试一试。等以后允许用户自己改主题，笔者会把表和当前主题放在一处，让画图的人按主题号取颜色。

`Scope::frame` 还是会重新画出各路波形，拿的仍是 `wave.hpp` 里的那几个模拟数据。笔者给底栏多留了一点空白，窗口至少有 46 列、14 行时才加上换色提示。您把窗口缩到 45 列，提示就没了，T 还是能用的。要是您没读过这篇文章，在窄窗口里能发现这个快捷键吗？以后按键再多一点，恐怕得做一份能随时调出来的帮助了。

## 字没变，差量渲染器能发现吗

把 `main.cpp` 换成这个版本：

```cpp
#include "tiny_scope.hpp"

int main(int argc, char** argv) {
    TinyScope scope;
    return tui::run(scope, argc, argv);
}
```

在工程根目录里执行：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

用 `./build/tui --plain 48 14` 看底下多出来的一句提示。

您要是想把三套主题各存一份纯文本来比较，恐怕还真找不出区别。`plain()` 只拼每格的 `text`。而[差量渲染器](../03-canvas/15-delta.md)比较的是整个 `Cell`，只要 `ink` 变了，哪怕画的还是同一个 `─`，那一格也要重新发给终端。

![交互模式下按一次 T，SCK 变成亮绿，MOSI 变成亮青，通道名和波形一起换色](../images/terminal/theme.png)

请直接运行 `./build/tui`。用上面未经改动的代码，笔者在伪终端里连按三次 T，第一次换到亮色，第二次四路都用默认样式，第三次回到最初的配色。您可以先用空格关掉 SCK 再换色，看看左边的 SCK 三个字母还换不换颜色。右边的「通道已关闭」可没传 `colors[i]`，它会一直用默认样式。关掉的那一路还占着原来的三行，想给波形多腾点横向空间，您可以按 ← 或者把线往左拖。

::: warning 看不出区别不等于程序没换色
按 Q 退出，临时把第三套改成 `{37, 37, 37, 37}`，重新构建后再按两次 T，和开头的命令对照。屏幕上的两种颜色可以很接近。反过来，`ink` 里填了两个不同编号，也不能保证实际的字和背景分得清。试完请恢复 `{0, 0, 0, 0}` 和改过的初始配色，再重新构建。
:::

留下第三套还有个用处。四路看起来全是同一种颜色，您手上又只有键盘，能不能一眼看出来按下空格会关掉谁？咱们[拿这幅画面写个测试](./28-keyboard.md)。

对照源码：[`tiny_scope.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/tiny_scope.hpp)、[`main.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/main.cpp)。
