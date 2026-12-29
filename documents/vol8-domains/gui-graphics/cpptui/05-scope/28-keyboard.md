---
title: "28 · 关掉颜色、放下鼠标，再操作一次逻辑分析仪"
chapter: 5
order: 28
description: "用键盘关掉 MOSI，检查无彩色提示时哪一路会收到空格。再故意擦掉焦点箭头，看看只检查程序里的数字会漏掉什么。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["27 · 给 TinyScope 换一套配色"]
related: ["29 · 每次都重新画，为什么还得留着按钮？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 28 · 关掉颜色、放下鼠标，再操作一次逻辑分析仪

笔者给您两张图。您不用管右边画了什么波形，就看左边的开关。请问哪一路刚刚关掉了？要是您现在按一下空格，动的又是哪一路？

![只看两帧的通道列表，操作前后焦点都在 SCK，MOSI 的勾选和左上角的可见数发生了变化](../images/lesson27-focus.png)

前一个问题得看 MOSI 旁边少了的那个 `x`，后一个问题得找 SCK 左边那个小小的 `>`。要是笔者嫌它占地方，把 `>` 拿掉呢？空格照样能用，程序知道它该关掉 SCK。可您怎么知道？

## 把手从鼠标上拿开

回到 `~/my-tui`，沿用[刚加上换色功能的 TinyScope](./27-themes.md)。请把终端开到 48 列、14 行或更大，运行下面几行：

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui
```

先按两次 T，让四路信号都用终端默认样式。接下来请按 ↓，空格，↑，停一下。这时应该和上图右半边一样，刚才的两个问题，您都能从画面上找到答案。再按一次 ←，分隔线往左挪一格。看清楚以后按 Q 退出，Ctrl+C 也能退出。

咱们以前用鼠标点一下 MOSI，焦点就到了 MOSI，那一路也关了。键盘要先按 ↓，再按空格。要是您只是想往下看一眼，按了 ↓ 就可以停，MOSI 还开着呢。这里键盘反倒多给了您一个选择。

| 想做的事 | 用鼠标 | 用键盘 |
| --- | --- | --- |
| 把焦点放到另一路，保留所有开关 | 这一版点名称会同时切换开关 | 按 ↑ 或 ↓ |
| 打开或关掉某一路 | 在左侧名称区按下 | 移到那一路，按空格 |
| 给波形多腾出一列 | 把分隔线向左拖一列再松手 | 按一次 ←，要挪回去就按 → |
| 换一套颜色 | 没有对应的按钮 | 按 T 或 t |

做界面的时候，笔者更愿意拿着用户想做的事情去试。要是写成「单击等于空格」，这张表第一行的区别就给咱们漏掉了。

## 不用人按键，能不能把刚才那张图拿回来

[预览画面](../04-events/23-preview.md)时用过 `./build/tui --plain 48 14`。您现在敲一遍，咦，MOSI 怎么又开了？这条命令新建了一个 `TinyScope`，一上来就让它画第一帧。上个进程里按过的键，谁也没记下来。

好在 `update` 只要求咱们给它一条事件和一个窗口尺寸。您在 `~/my-tui` 里新建 [`keyboard_test.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/keyboard_test.cpp)，让这个小程序把刚才那几次操作重做一遍。这回咱们把换色放到最后，顺便看看换了颜色会不会把刚选好的通道也给改了。原来的 `main.cpp` 留着。

```cpp
#include "tiny_scope.hpp"

int main() {
    TinyScope scope;
    tui::Size size{48, 14};
    for (auto key : {"\x1b[B", " ", "\x1b[A", "\x1b[D", "T", "T"}) {
        scope.update({tui::Event::key, key}, size);
    }
    auto c = scope.frame(size);
    std::cout << c.plain();
    if (scope.focus != 0 || scope.enabled[1] || scope.split != 16) return 1;
    if (!c.plain().contains("通道  3/4") || !c.plain().contains("[ ] MOSI")) return 1;
    return c.at(0, 1).text == ">" && c.at(5, 1).ink == 0 ? 0 : 1;
}
```

第一串 `"\x1b[B"` 是这里用来表示 ↓ 的按键序列，后面依次是空格、↑、← 和两次 T。咱们直接造 `Event::key`，把解码器和终端都绕开了。要是您手上那个终端发来的方向键序列跟这份代码认的不同，这个测试发现不了，所以开头那回亲手操作还得留着。

请看 `scope.focus != 0` 那一行。↓ 再 ↑ 应当回到 SCK，`enabled[1]` 应当已经关了，分隔线也该从 17 挪到 16。到这里为止，哪怕笔者把整幅画面擦得干干净净，只要这几个成员值没变，检查还是能通过。

所以往下还要在 `plain()` 里找 `通道  3/4` 和 `[ ] MOSI`。至于图里的那枚箭头，光找一个 `>` 可不够，它要是画到 MISO 行首，您准得找错。咱们直接查 `c.at(0, 1)`，也就是 SCK 所在行的第一格。旁边 `c.at(5, 1)` 是 SCK 的 S，换到第三套主题后，这一格的 `ink` 应当是 0。颜色编号不会出现在纯文本里，只有回到画布才能查。

## 箭头不见了，哪一行会报错

工程的 `CMakeLists.txt` 末尾加上这两行，让新目标也能用上 `base` 的头文件路径和 C++23 设置：

```cmake
add_executable(keyboard_test keyboard_test.cpp)
target_link_libraries(keyboard_test PRIVATE base)
```

在 `~/my-tui` 里单独构建并运行它。最后一行要紧跟在测试后面，用来查看它的退出码。

```bash
cmake -S . -B build
cmake --build build --target keyboard_test
./build/keyboard_test
echo $?
```

![键盘回放程序的终端截图：MOSI 关闭，箭头回到 SCK，分隔线左移一格，echo 显示退出码 0](../images/terminal/keyboard.png)

笔者这里在这幅画面后面看到的是 0。接下来打开 `scope.hpp`，把画焦点的那一行

```cpp
c.put(0, y, i == focus ? ">" : " ");
```

临时换成

```cpp
c.put(0, y, " ");
```

这回不用重新配置 CMake。重新构建 `keyboard_test`，再运行它，紧接着敲 `echo $?`。请您把这次的输出和上图对照一下。通道数没变，MOSI 还关着，连波形都画得好好的。只有 `c.at(0, 1).text == ">"` 这一项过不去，退出码应当变成 1。把原来那行放回去，重新构建，确认退出码回到了 0。

::: warning 在自己写的工程里，光跑 ctest 还查不到那枚箭头
刚加的两行只让 CMake 知道怎么构建 `keyboard_test`。您还没用 `add_test` 把它登记到 CTest 里，原来那两项测试不会替您运行它。仓库里的参考工程已经登记了 `ui.keyboard`，两边的测试数会有差别。
:::

这里借用了网页无障碍指南里的两个问题。W3C 在讲颜色的时候要求别只靠颜色传达信息，在讲键盘操作的时候又单独讨论了焦点能不能看得见。<RefLink :id="1" preview="除了颜色，还要能从形状、文字等看出状态。" /><RefLink :id="2" preview="键盘用户需要看得见焦点，也需要把它和选中状态区分开。" /> 假如咱们把四个开关全画成 `[x]`，靠红绿区分开关，第三套主题一换就没法读了。反过来，开关还分得清，却不知道按空格会改哪一行，刚才您也亲眼看到了。

还有件事这份测试回答不了。即使 `>` 确实在第一个格子里，您用的字体和配色能不能让人看清它？不妨再换一个常用的终端主题，用眼睛找一遍。

TinyScope 每次重画都会新建一张 `Canvas`，根据 `focus` 再画一次 `>`。那咱们接下来要写两个按钮，[每次都重新画，为什么还得留着按钮？](../06-widgets/29-widget-state.md)

<ReferenceCard title="不用颜色，能不能看清焦点？">
  <ReferenceItem :id="1" author="W3C" title="Understanding SC 1.4.1: Use of Color" url="https://www.w3.org/WAI/WCAG22/Understanding/use-of-color.html" />
  <ReferenceItem :id="2" author="W3C" title="Developing a Keyboard Interface" chapter="Discernible and Predictable Keyboard Focus" url="https://www.w3.org/WAI/ARIA/apg/practices/keyboard-interface/" />
</ReferenceCard>
