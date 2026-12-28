---
title: "拖到一半按 Esc，分隔线回到哪儿？"
chapter: 5
order: 25
description: "CppTUI 第 25 课：继承 ClickScope 做分隔线拖动，按下时记住原位，移动只有分隔线跟随，松手核对位置，拖动途中按 Esc 或缩放窗口都能撤销回拖动前。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["点击通道名还是分隔线？"]
related: ["给 TinyScope 换一套配色"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 拖到一半按 Esc，分隔线回到哪儿？

[点击通道名还是分隔线？](24-hit-test.md)那一课咱们把鼠标接上了，您单击名称区就能开关这一路，而点分隔线那一列就没动静。这一课笔者陪您把分隔线盘活：您按住它拖到哪一列，波形区就让到您拖到的那一列，拖到一半反悔了按 Esc，线就回到按下前的位置。上一课留下的那道判断正好派上用场，所以按下点落在分隔线列上的归拖动管，落在名称区的归开关管，而且两件事互不打扰。

## 拖动为什么按下时记原位

鼠标拖动在事件流里其实是一串零散的消息：您按下去一次，之后每挪一格就来一条移动事件了，松手的时候再来一条。框架不会告诉咱们这串消息属于哪一次拖动，所以这个归属得视图自己记。笔者的办法是按下去那一下记下原位：只有按下点正好压在分隔线列上，才把当时的 `split` 存进一个 `start`，而从这一刻起，后续的移动事件就都由这次拖动接收了，别的部件靠边站，这就是常说的鼠标捕获。松手那一刻咱们核对一遍位置，咱们把 `start` 清掉，捕获也就结束了。

`start` 里存的是您上次拖出来的布局偏好，跟拖动途中被夹来夹去的临时坐标是两回事。这里头有个容易想偷懒的地方：有人会想着不存原位，拖动时拿个临时值夹一夹就算了。不过这么写当场看不出错，每条移动事件其实都会把 `split` 覆盖一次，您几格挪过去之后，原来停在哪儿的信息就被冲掉了，按 Esc 想回去也拿不回来了。另外 `split` 存的本来就可以是越界值，而画图的时候 `divider` 才把它夹进合法范围，所以窗口缩小时线会被夹到边上，放大后又回到您偏好的位置，这套行为靠的就是原始值一直在。所以原位要在按下的瞬间抄进 `start`，撤销的时候才有得退。

## 新建 splitter.hpp，替换 main.cpp

工程咱们还在 `~/my-tui` 里接着写，上一课的 `click.hpp` 和它背后的 `scope.hpp` 一个字不改，咱们新建 `ui/splitter.hpp` 把拖动包在里面，而主程序咱们也换成新视图。

`ui/splitter.hpp` 的全文如下，您照着敲一遍就行：

```cpp
#pragma once
#include "../click.hpp"

struct DragScope : ClickScope {
    std::optional<int> start;

    bool update(const tui::Event& e, tui::Size size) {
        if (e.kind == tui::Event::resize || e.text == "\x1b") {
            if (start) split = *start;
            start.reset();
            return true;
        }
        if (size.cols >= 27 && size.rows >= 14) {
            if (e.text == "\x1b[D" || e.text == "\x1b[C") {
                split = divider(size) + (e.text == "\x1b[D" ? -1 : 1);
                split = divider(size);
            }
            if (e.kind == tui::Event::pointer) {
                auto m = e.mouse;
                if (m.action == tui::Pointer::down && m.x == divider(size) && m.y >= 1 && m.y < 13)
                    start = split;
                if (start) {
                    split = std::clamp(m.x, 9, size.cols - 18);
                    if (m.action == tui::Pointer::up) start.reset();
                    return true;
                }
            }
        }
        return ClickScope::update(e, size);
    }
};
```

咱们把 `main.cpp` 替换成下面这几行：

```cpp
#include "ui/splitter.hpp"

int main(int argc, char** argv) {
    DragScope scope;
    return tui::run(scope, argc, argv);
}
```

咱们逐段看。`DragScope : ClickScope` 接的是上一课的子类，您单击名称区切换开关的那套判断原样继承，这一课只在 `update` 里往前插了两段。`start` 的类型是 `std::optional<int>`，空着的时候表示没在拖动，装了值表示捕获进行中，装的就是按下前的原位。

头一个分支管的是撤销。`e.kind == tui::Event::resize` 是窗口尺寸变了，线原打算停的位置可能已经被夹到边界外，这会儿咱们退回原位最稳妥。`e.text == "\x1b"` 是键盘上的 Esc，其实它在终端里就是一个字节，方向键虽然说也拿 `\x1b` 开头，可它们整串传过来是 `"\x1b[D"` 这样的完整序列，而做全串比较时就跟单字节对不上号，所以单独按 Esc 才落进这个分支。进了分支咱们就把 `split` 恢复成 `*start`，`optional` 解引用取的就是里面装的那个整数，咱们再把 `start` 清空，而返回真会让画面重画，线也就回到按下前的位置。没在拖动时 `start` 是空的，恢复那句就跳过去了，您按 Esc 也就等于什么都没发生。

中间一段给键盘留了条路。而 `"\x1b[D"` 和 `"\x1b[C"` 是左箭头和右箭头，第一句其实是把线从当前线位挪出一列，第二句再过一遍 `divider` 把它夹回 9 列到倒数 18 列的合法范围，两句合起来的效果就是，其实不用鼠标您也能把线一格一格蹭过去。

最后咱们来看拖动主体。按下的判断跟上一课圈名称区的思路一样，而条件要换成 `m.x == divider(size)`，咱们只认压在线上的那一下，行号还是限在四路通道的 12 行里。而捕获起来之后，只要 `start` 里还装着按下的那个值，每条指针事件其实都会进来：`std::clamp(m.x, 9, size.cols - 18)` 把鼠标的列夹进合法范围存进 `split`，线当场也就跟着挪了。事件的动作是松手的话就把 `start` 清掉，捕获也就收尾了，而夹完靠边并不影响那个还没动的原始偏好，`start` 里照旧躺着拖动前的位置，您按一下 Esc 就能退回去。

## 实测

咱们在 `~/my-tui` 目录下构建：

```bash
cmake -S . -B build
```

```bash
cmake --build build --parallel 2
```

咱们接着跑测试：

```bash
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

咱们用纯文本预览确认一下画面：

```bash
./build/tui --plain 48 14
```

![按 48 列 14 行的预览逐格重绘，四条通道均已打开，焦点在 SCK，分隔线右侧显示波形](../images/lesson23-scope.svg)

笔者在伪终端里回放过：48 列 14 行的画面里分隔线停在第 18 列，笔者从那一列按住拖到第 25 列再松手，线就停在了 25 列，波形区整体让出去了。而松手之后再按 Esc，画面其实没有反应，因为 `start` 已经被清空了，程序也就不认为还有拖动在延续了。要试撤销的话，就得趁着还在拖动的时候按：笔者又从第 25 列按住往第 21 列拖，还没松手就按了 Esc，线当场回到了第 25 列。窗口缩放的效果也一样，只有延续中的拖动会被退回原位。咱们再按一下名称区，开关照常地切换，拖动逻辑没抢它的活。

## 动手试一把

咱们来做个能亲眼看到后果的实验：把按下那句的 `m.x == divider(size)` 改成 `m.x >= divider(size)`，咱们重新编译之后再跑，这回您从波形区任何一列按住都能拖着线走。看着是方便了，不过波形区从此点不出安静了，您想拖着线挪一格，手一偏就压到旁边的事件了。不过原位倒是不会记错，`start` 存下的仍然是拖动开始前的 `split`，Esc 退回去的也还是那个位置，真正的代价是误触变多了。所以这个条件收紧才是对的，命中区宽到一格都不行了，您改回 `==` 一切照旧，试完了记得还回去。

## 本课小结与下一步

这一课咱们在上一课的命中判断前面装了一段捕获：按下点压在分隔线那一列上的话，咱们就把原位抄进 `start` 接管后续事件，移动的时候只有线跟着走，松手的时候核对一遍位置收尾。只要您还没松手，Esc 和窗口缩放就只会撤销您眼前这一趟拖动，而您手一旦松开，位置当场就确认下来了，您之后再按 Esc，线也不会再动了。

请您把分隔线拖到一半，按 Esc，看看它能不能回到起点。再拖一次，这次先松开鼠标再按 Esc。已经松手的分隔线应该留在新位置。请检查撤销分支是怎么判断拖动还在继续的。

下一步该收拾颜色了：下一课咱们就给逻辑分析仪 TinyScope 配一个新键 T，您按一下它，配色就会跟着您在普通色、亮色和默认色之间轮换，而颜色角色得定义在前、使用在后。另外还有个差别等着咱们对着代码看：移动分隔线能把波形区撑开，关闭通道却不会让剩下的通道重排占满。

本课源码笔者放在 GitHub 上了：

本课源码：[`examples/lesson25.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/examples/lesson25.cpp)、[`ui/splitter.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch05-scope/ui/splitter.hpp)。
