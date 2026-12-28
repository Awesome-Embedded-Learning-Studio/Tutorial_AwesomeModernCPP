---
title: "关掉颜色、放下鼠标，再操作一次逻辑分析仪"
chapter: 5
order: 27
description: "CppTUI 第 27 课：用方向键、空格和 T 走完 TinyScope，再写 keyboard_test 验证颜色缺席时焦点与通道开关仍然分得清"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["给 TinyScope 换一套配色"]
related: ["按钮归谁管，计数又归谁管？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 关掉颜色、放下鼠标，再操作一次逻辑分析仪

[上一课咱们给 TinyScope 换配色](26-themes.md)，装了三套配色，按一次 T 就换一套新的，第三套把四个通道的颜色编号全部归零，界面就回到了无色。等颜色退了场，焦点落在了哪一行、哪个通道还开着，界面还答得上来吗？咱们这一回放下鼠标，光靠键盘把整个程序走了一遍，再写一个独立的小测试，把每个键的落点核实到字符上。

## 每个鼠标动作都有一条键

状态栏那行提示其实早就把答案写好了。笔者对着前几节的鼠标动作逐条看，提示里写的上下键选行、空格开关、左右键调宽、T 换色，每一条都配得到对应的键。

| 鼠标动作 | 对应按键 | 落在哪个成员上 |
|---|---|---|
| 在某一行上按下 | ↑ 或 ↓ | `focus` 加一或减一，在四个通道里循环 |
| 点击某行的开关 | 空格 | `enabled[focus]` 取反 |
| 按住分隔线拖动 | ← 或 → | `split` 靠着 `divider()` 移动一格 |
| 无 | T | `theme` 在三套配色里轮换 |

`focus`、`enabled`、`split` 都是咱们[高亮移走了，为什么通道还关着？](23-channels.md)那一课见过的老熟人，键盘事件改的和鼠标事件改的是同一份数据，所以两条输入路径天然等价。

## 您可以拿键盘走一遍

咱们回到 `~/my-tui` 照旧编译启动。

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui
```

咱们按这个顺序按键：↓、空格、↑、←、Q。MOSI 那行的勾变成了空括号，波形区换成了通道已关闭，焦点标记回到了 SCK 行，分隔线朝左挪了一格，您对着画面就能逐条核出来。想退出的时候按 Q 或者 Ctrl+C。想省事的话，跑 `./build/tui --plain 48 14` 就能直接拿到无色的一帧画面。

## 把这套按键直接喂给 Scope

手工按键靠眼睛验收总归是慢的，咱们换个更硬的办法。咱们不改 `main.cpp`，在工程目录新建的 `keyboard_test.cpp` 直接把按键序列喂给 `TinyScope` 这个类，让它替咱们报告对错。全文给您贴在下面：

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

几个值得停一停的地方。`"\x1b[B"` 这样的字符串是方向键下键的转义序列，您在终端里按下 ↓，终端发出来的就是这几个字节，测试只是替您按了一次。`{tui::Event::key, key}` 造出了一个按键事件，`update` 收到以后走的全是上面表格里那几条路径。断言分了三层。`scope.focus` 的值应该是 0，因为 ↓ 之后再 ↑ 焦点回了原地。`scope.enabled[1]` 的值应该是 false，空格把 MOSI 关了。`scope.split` 的值应该是 16，从默认的 17 被 ← 挪了一格。最后那行查的是画布本身，`at` 的两个参数都按零基计数，`c.at(0, 1)` 取的是第一列第二行，落在了 SCK 那一行，所以它必须是 `>`。`c.at(5, 1)` 查的还是同一行，取到的是 SCK 这个名字开头的一格，它的 `ink` 存着颜色编号，按了两次 T 之后主题落在全零那套，它的编号必须是 0，也就是不带任何颜色的。

咱们让按键测试沿用主程序的头文件路径和编译设置。请在自己工程的 `CMakeLists.txt` 末尾加上这两行：

```cmake
add_executable(keyboard_test keyboard_test.cpp)
target_link_libraries(keyboard_test PRIVATE base)
```

回到 `~/my-tui`，构建并运行测试：

```bash
cmake -S . -B build
cmake --build build --target keyboard_test
./build/keyboard_test
```

![按键测试的纯文本输出重绘图，MOSI 所在的波形区提示通道已关闭](../images/lesson27-plain.svg)

笔者这边跑完，程序安静地返回 0，说明三层数字断言和两处画面断言全过了。

## 无色的时候，符号在说话

![只看两帧的通道列表，操作前后焦点都在 SCK，MOSI 的勾选和左上角的可见数发生了变化](../images/lesson27-focus.png)

咱们盯着上面这帧输出读一圈。`>` 记的是焦点在这一行，`[x]` 记的是通道开着，`[ ]` 记的是通道关着，三种信息各有各的记号。上一节归零的那套配色本来就打算让颜色退居辅助，真正的信息一直写在符号里，所以颜色一走，咱们照样把画面读得懂。

这里有个实验值得您亲手做坏一次：打开 `scope.hpp`，找到画通道列表的那一行，

```cpp
c.put(0, y, i == focus ? ">" : " ");
```

咱们把它改成

```cpp
c.put(0, y, " ");
```

咱们重新编译运行 `keyboard_test`，测试是会失败的，因为第一行第一格的字符不再是 `>`。更直观的是肉眼验收，无色主题下四行的行首都成了空格，通道名和 `[x]`、`[ ]` 还留在原地，您照样分得清哪条通道开着、哪条关着，不过焦点停在哪一行就认不出来了。改回原来的写法就还原了。咱们坏一次再修回来，正好把少掉的标志点清楚了，删的是 `>`，丢的就是焦点在哪一行，通道名和开关记号各管各的，您就算再按一次 T 切回彩色主题，也补不回您要的焦点标记。

## 借一眼网页的规范

网页无障碍规范 [WCAG 2.2 的 Use of Color 条款](https://www.w3.org/WAI/WCAG22/Understanding/use-of-color.html)对网页提的要求是，颜色不得作为传达信息的唯一手段，链接、状态、警示都得有颜色之外的形状或文字可依。咱们这个不到两百行的终端程序走的是同一个思路，颜色按角色分配好了，负责的是好看，`>` 与 `[x]`、`[ ]` 负责的是把焦点和开关讲清楚。终端这边没有现成的检测工具，对比度得靠您自己的眼睛按要找的信息逐项查，您想找焦点在哪，您就去行首找到 `>`，通道开没开怎么确认，您就去看 `[x]` 和 `[ ]`，操作办法记不清的时候，状态栏那行 ↑↓ 空格 Q 已经写着了。咱们再换浅色和深色背景各读一遍，这些符号您都还读得清，咱们的配色才算站得住。配色课只定了颜色按通道角色分，对比度怎么查，上面这几眼就是最简的办法。

## 本节小结

咱们用 ↓、空格、↑、← 加两次 T 把 TinyScope 全程走完，确认键盘与鼠标改的是同一份 `focus`、`enabled`、`split`，还给 `keyboard_test.cpp` 加了单独的构建目标，把每个键的落点核到具体字符。下一节咱们把两个按钮放进同一个容器，讨论的是控件归谁拥有、谁只是借用。

本课源码：[`keyboard_test.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/keyboard_test.cpp)。
