---
title: "41 · 移动和缩放窗口时，谁处理 Esc？"
chapter: 7
order: 41
description: "拖住记录窗试试 Esc，顺着一次按下推算窗口的位置和大小，再看松手、撤销和终端改尺寸各自留下了什么。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["40 · 确认框外的按钮，为什么点不动？"]
related: ["42 · 进度条还在走，工程名已经改了"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 41 · 移动和缩放窗口时，谁处理 Esc？

笔者想请您把「查看记录」这扇窗往左下角挪一点，看看它底下盖着什么。按住标题栏，挪开了就行。先别松手，按一下 Esc。

<CppTuiWindows scene="drag" />

现在松开鼠标，再按一次 Esc。要是手边没有鼠标，您也可以用演示下面的「移动」和方向按钮，挪几步再点「Esc」。

第一下，窗回去了。第二下，窗才关了。

您要是在[上回的程序](./40-modal.md)里照这么做，第一下它就关了。因为那时程序只知道您打开了记录窗。现在它还得知道，您在这扇窗上有个动作没做完。

## 抓着标题中间那个字，窗口就不该突然跳一下

把窗口左上角放在 `(18, 5)`。假如鼠标按下时在 `(30, 5)`，您抓的是距左边 12 列的地方。接下来指针走到了 `(34, 7)`。笔者第一次给您看这个算式，您可能觉得没什么好算的，往右四列、往下两行，左上角当然去 `(22, 7)`。

可要是直接拿鼠标坐标当窗口坐标呢？按在第 30 列，窗口左边立刻从第 18 列跑到了第 30 列。鼠标一格没动，窗口先跑了 12 列。把鼠标和窗口的位置在按下时各记一份，就不用猜您抓住的是标题的哪个字了。

在 `~/my-tui` 里，挨着 `dialogs.hpp` 新建 `windows.hpp`。`before` 保存按下那一刻的整个矩形，`x`、`y` 保存同一刻的指针位置。记整个矩形是因为右下角那个 `+` 也要用到它。

```cpp
#pragma once
#include "dialogs.hpp"

struct Windows : Dialogs {
    struct Drag {
        tui::Rect before;
        int x, y;
        bool resize;
    };
    std::optional<Drag> drag;
```

这里沿用滑块的写法。[`std::optional` 自 C++17 起可以直接检查有没有值](https://en.cppreference.com/w/cpp/utility/optional/operator_bool.html)，这个 C++23 工程里，`drag` 空着就表示没有拖动。里面有值，才去看 `resize` 是挪窗还是改大小。

## 鼠标一离开标题栏，谁还会收到它的消息？

您按在第 5 行，下一条鼠标报告已经到了第 7 行。此刻原来的标题还在第 5 行，假如每次都要求指针命中标题才许移动，那咱们永远也挪不出这一行了。

所以，只有按下的那一次需要检查您抓住了哪里。往后的移动和松手，先让已经开始的拖动处理。这跟[按钮的鼠标捕获](../06-widgets/31-capture.md)是同一个问题。网页里的小窗还真用到了浏览器的 [setPointerCapture](https://developer.mozilla.org/en-US/docs/Web/API/Element/setPointerCapture)，让指针离开标题后，原来的元素还能收到后续事件。终端这边管的是另一段路，程序拿到坐标以后，自己决定交给哪个控件。

把下面的 `update` 接进去。笔者把撤销放在处理鼠标前面，您等会儿可以沿着两个提前返回的地方读一遍。

```cpp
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

这里有个小地方挺方便。按下之后马上就能进 `if (drag)`，这时算出的 `dx`、`dy` 都是 0，窗口自然不会跳。反过来，松手事件也带着位置，先用它算完最后一回，然后才把 `drag` 清掉。哪怕中间少收到几条移动消息，只要起点和这一回的坐标一样，算出来的矩形也一样。

## 在右边碰到边界，再往回走一格

还是 68 列、24 行的终端。窗口宽 36 列、高 8 行。挪窗时宽高不变，左上角最远可以去 `(32, 16)`。再多走一列，右边就有一列够不着了。您把标题栏一直拖到右边，窗口停下后，鼠标还可以继续往右走。

现在只往回挪一列，窗会跟着回来吗？

如果按起点算出的横坐标已经到了 35，[`std::clamp`](https://en.cppreference.com/w/cpp/algorithm/clamp.html) 会让窗口停在 32。您往回挪一列，算出来还是 34，窗口当然还在 32。等您把多走的那几列退完，它才跟着回来。这是按最初抓住的位置算的结果。另一种写法每次只累加指针相对上次的位移，碰到边就丢掉多出来的部分，往回挪一列马上就能带动窗。代价是鼠标相对窗口的位置变了。两种都可以，笔者希望能抓着同一个字拖回原处，选了前一种。

改大小得换个算法。右下角画 `+` 的格子在 `(18 + 36 - 1, 5 + 8 - 1)`，也就是 `(53, 12)`，最后那两个减一别漏了。按在这里，左上角不动，宽度可以从 24 列拉到 `68 - 18 = 50` 列，高度可以从 6 行拉到 `24 - 5 = 19` 行。您把窗口先挪到左上角再拽，能拉到的最大尺寸就变了。

确认框右下角也画了个 `+`，能拖吗？您看外面还有个 `layer == history`。这版画法给两扇窗共用了角标，只有记录窗真的可以拖。笔者会把确认框上那个 `+` 去掉，免得让人白点。这里先留着给您对照。

## 松手以后，Esc 不该再把窗挪回来

沿用原来的 `Dialogs::frame` 就行，画窗时它每回都来读 `window`。`main.cpp` 换成下面几行：

```cpp
#include "windows.hpp"

int main(int argc, char** argv) {
    Windows form;
    return tui::run(form, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
./build/tui
```

纯文本首帧仍能找到 `已选 F103C8` 和 `[预览]        [记录]`，此时没开窗，拿它检查拖动就有点为难它了。进交互以后，点「记录」，重复开头那次操作。拖到一半按 Esc，`Windows::update` 把 `before` 写回去，清掉 `drag`，到此返回。再按 Esc 时这条路走不通了，才会交给 `Dialogs::update` 去关窗。拖动过程中按 Tab 倒会继续交给下面的表单，捕获鼠标不等于把所有键盘事件一起拿走。

再开一次记录窗。笔者照着前面的算式，从 `(30, 5)` 按下，拖到 `(34, 7)` 松手。您看「查看记录」这几个字，现在正好跟「目标芯片」在同一行，位置却没跑到鼠标底下去。

![记录窗向右移动四列、向下移动两行，标题从坐标 22、7 起笔，右下角仍有缩放标记](../images/terminal/window.png)

这回已经松手了，按一下 Esc 就关了。重新打开，它仍在刚刚松手的地方。要是这时您去开预览，还会发现确认框也挪过来了。因为两扇窗共用同一个 `window`，想让它们记住各自的位置，就得给它们各存一个矩形。

::: warning 不要靠松手以后窗口跟不跟着跑来检查拖动是否结束
把清掉 `drag` 的 `Pointer::up` 那一行临时注释掉，重新构建。工程启用的是按住按钮时报告移动的鼠标模式，松手后终端可能根本不再送普通移动消息。试试松手后按 Esc：如果窗回到原处还开着，就说明程序仍把您当成正在拖动。恢复这行再试，松手后的第一次 Esc 就该关窗了。
:::

还有一条路也能结束拖动。请您把终端本身缩小一点。`Event::resize` 让 `Windows` 把矩形恢复到 `(18, 5)`、36 列 8 行，再交给 `Dialogs` 关窗。这样做省掉了重新安排窗口位置的麻烦，也把您刚才辛苦挑的位置忘了。要是需要保留，就得按新尺寸重新算一遍可用范围。

窗口这回能挪开了，不过「暂无记录」几个字还真耐看，您点多少次确认它都不肯换。接下来试试[确认以后立刻改掉工程名](./42-snapshot.md)，看看该把哪一个名字写进去。

对照源码：[窗口拖动与撤销](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/windows.hpp)、[程序入口](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/examples/lesson39.cpp)。
