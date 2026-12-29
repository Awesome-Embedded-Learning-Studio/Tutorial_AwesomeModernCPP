---
title: "38 · 选中一个汉字，该替换哪几个字节？"
chapter: 7
order: 38
description: "把海风路改成海滨路，顺着鼠标的列坐标找到 UTF-8 字节边界，再反过来画出选区和光标。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["37 · 给 TinyBoard 排出一张配置表单"]
related: ["39 · 列表滚远了，选中的那一行还在吗？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 38 · 选中一个汉字，该替换哪几个字节？

`海风滨风路`。

您没看错，原来叫「海风路」，笔者想把中间的「风」换成「滨」，一不小心，连风都多刮了一回。更有意思的是，同一段替换代码，从右往左拖选那个「风」，出来的又是好端端的「海滨路」。

这是后面要特意改坏给您看的一个例子。现在请您看看[刚排好的表单](./37-form.md)，工程名从画布第 2 列开始画。假如把「温度记录仪」换成「海风路」，鼠标应该从哪儿按下，又在哪儿松开，才叫选中了一个「风」？

## 鼠标点在字上，光标插在字缝里

咱们仍然从 0 开始数，用前面那张宽度表，一个汉字正好占两列。把鼠标的横坐标减掉编辑框左边的 2，就得到了框内的列号。下面把字和字之间可供插入的位置也写出来：

| 插入位置 | 画布横坐标 | 框内列号 | UTF-8 字节偏移 |
| --- | ---: | ---: | ---: |
| 海的前面 | 2 | 0 | 0 |
| 海和风之间 | 4 | 2 | 3 |
| 风和路之间 | 6 | 4 | 6 |
| 路的后面 | 8 | 6 | 9 |

从画布的 4 拖到 6，画面上选中了两列，字符串里要换掉的是从偏移 3 开始、到偏移 6 之前的三个字节，写成区间就是 `[3, 6)`。要是有人在「风」字右半边的第 5 列按下呢？

笔者给这个小编辑框定了个简单的办法。每个宽字的左半格算字前，右半格算字后。所以点第 5 列，光标也去偏移 6。您也可以选别的办法，不过，落点得是咱们允许插字的地方。

把一个字母和它后面的组合重音放在一起走，还记得[字素那篇](../02-text/10-clusters.md)的 `next_glyph` 吗？这里沿用它的分组结果。Unicode 的[文本分段规范 UAX #29](https://www.unicode.org/reports/tr29/#Grapheme_Cluster_Boundaries)讨论了用户眼里的一个字怎么划界。终端用了几列是另一个问题。咱们恰好已经有一个函数，既会取走这一组的字节，又告诉您它占几列。

## 给选区留一个不动的端点

在 `~/my-tui/ui/` 下新建 `editor.hpp`。`anchor` 叫锚点，鼠标按下时定在那里。另一个端点 `cursor` 跟着鼠标跑。两个数都用字节偏移来记。

```cpp
#pragma once
#include "buttons.hpp"

namespace tui {
struct Editor {
    std::size_t anchor = 0, cursor = 0;
    bool dragging = false;

    static std::size_t index(std::string_view s, int col) {
        auto length = s.size();
        while (!s.empty() && col > 0) col -= next_glyph(s).width;
        return length - s.size();
    }

    void replace(std::string& s, std::string_view text) {
        auto first = std::min(cursor, anchor);
        auto last = std::max(cursor, anchor);
        std::string next = s.substr(0, first) + std::string(text) + s.substr(last);
        if (width(next) > 27 || next.size() > 128) return;
        s = std::move(next);
        cursor = anchor = first + text.size();
    }
```

拿刚才那个落在字中间的点代进去。`col` 从 `5 - 2 = 3` 起步，走过「海」还剩 1，走过「风」就成了 −1。循环停下来，原来九个字节还剩「路」的三个，所以返回 6。往框的最右边空白处点也没关系，字走完了就停。

现在来找那阵多出来的风。假如把 `first` 直接写成 `cursor`，`last` 直接写成 `anchor`，从左往右拖完，前者是 6，后者是 3。按 [C++23 的 `substr` 取法](https://cppreference.com/cpp/string/basic_string/substr)，`s.substr(0, 6)` 取出「海风」，`s.substr(3)` 从「风」起拿到串尾，得到「风路」。两边各留了一份「风」，再往中间塞个「滨」，可不就成了开头那串字嘛。

倒过来拖，两个数刚好换了个位置，错误就藏起来了。笔者不愿意在拖动过程中交换两个端点，您把鼠标拖过按下的位置，再往回拉，那一头还得留在原处。所以只在需要一段有序区间的时候取较小值和较大值。两端重合，替换的范围就空了，此时再打字，做的恰好是插入。

`replace` 先拼出候选的名字，量完再决定收不收。框宽 28 列，行尾的光标要借一列，名字最多占 27 列。至于另一道 128 字节的限制，您给一个字母接连添上组合重音就知道为什么了，屏幕上不见得变宽，存下来的字节却在增加。超出任一限制，这一次替换就不改原文。

## 退格为什么要从行首往后找？

把这段接在 `replace` 后面：

```cpp
    bool input(std::string& s, const Event& e) {
        if (e.kind == Event::resize) dragging = false;
        if (e.kind == Event::pointer) {
            auto m = e.mouse;
            if (m.action == Pointer::down && Rect{2, 4, 28, 1}.contains(m.x, m.y)) {
                anchor = index(s, m.x - 2);
                dragging = true;
            }
            if (!dragging) return false;
            cursor = index(s, m.x - 2);
            if (m.action == Pointer::up) dragging = false;
            return true;
        }
        if (e.kind != Event::key) return false;
        if (e.text == "\x7f" || e.text == "\b") {
            if (cursor == anchor && cursor > 0) {
                auto before = std::string_view(s).substr(0, cursor);
                while (!before.empty()) {
                    anchor = cursor - before.size();
                    next_glyph(before);
                }
            }
            replace(s, "");
        } else if (e.text == "\x1b[H") cursor = anchor = 0;
        else if (e.text == "\x1b[F") cursor = anchor = s.size();
        else if (e.text == "\x01") {
            anchor = 0;
            cursor = s.size();
        } else if (!e.text.empty() && static_cast<unsigned char>(e.text[0]) >= 32)
            replace(s, e.text);
        else return false;
        return true;
    }
```

按下发生在框里才开始拖选，之后就算鼠标拖出了边，横坐标也能照样交给 `index`，松手时再算一次终点。您若在拖动途中改了终端大小，`dragging` 就清掉了。

假定光标在「风」后面，没有选区，您按退格，打算把 6 减去多少？减一会留下残缺的 UTF-8，倒过来找一个码点的起点又未必够用。比如 `e` 后面跟一个组合重音，照现在的分组办法，按一次退格要把它俩一起删掉。

于是让 `before` 只看光标左边那段字，从头往后走。**每次取字之前**把起点留在 `anchor` 里。到了末尾，最后留下的正是要删的那一组的起点。这样按一次退格，得把光标前面的字重新看一遍。工程名总共才允许存 128 字节，笔者乐得少维护一张边界表。要是让您写个能打开几万字一行的编辑器，咱们再谈谈要不要给这些位置建索引。

已经选中一段字就更省事了，直接用空串替换。Home 和 End 分别把两端一起送到行首、行尾，Ctrl+A 则把两端拉到最远。这里认的 Home 和 End 序列是 `Esc [ H` 和 `Esc [ F`，您的终端若发别的序列，得在分支里另加。左右方向键移动插入点，这一版还没做。

::: warning 这里的字素有个范围
`next_glyph` 只会把 U+0300 到 U+036F 的组合符号附在前一个合适的字符后面。带连接符的家庭表情可能要按好几次退格才能删完。输入解码器又是逐个码点送事件，所以粘贴一长串字碰到长度上限时，可能已经收下了前半段。要支持整段粘贴撤销，还得知道一次粘贴从哪里开始、到哪里结束。
:::

## 反色的「风」到底选中了没有？

给 `Editor` 写完绘制函数，注意循环里的 `i` 和 `x` 用的单位不同。

```cpp
    void paint(Canvas& c, std::string_view s) const {
        c.put(2, 4, std::string(28, ' '));
        int x = 2;
        auto length = s.size();
        while (!s.empty()) {
            auto i = length - s.size();
            bool on = cursor == anchor
                          ? i == cursor
                          : i >= std::min(anchor, cursor) && i < std::max(anchor, cursor);
            auto g = next_glyph(s);
            c.put(x, 4, g.text, on ? 7 : 0);
            x += g.width;
        }
        if (cursor == anchor && cursor == length) c.put(x, 4, "_", 7);
    }
};
}  // namespace tui
```

`i` 还在字符串里数走过多少字节，`x` 已经在画布上数列了。画之前要擦掉原来的 28 列，因为底下那张表已经画过一次工程名。到了串尾，没有下一个字可供反色，就补一条下划线。

这里笔者想留一个能让您挑出毛病的地方。光标停在「风」前面时，程序会把「风」反色。要是恰好只选中了「风」呢？画出来一模一样。可接下来敲一个 `A`，前者得到「海A风路」，后者得到「海A路」。同一个画面给了两种完全不同的编辑结果。如果要把这个框拿去日常用，笔者会把插入点改成另一种样式，比如给光标所在的字加下划线，把反色留给选区。

## 先让编辑框认一认这个 q

回到工程顶层，新建 `edit_form.hpp`。全局退出键在 `Form::update` 里，所以得给编辑框一个先处理输入的机会。

```cpp
#pragma once
#include "form.hpp"
#include "ui/editor.hpp"

struct EditForm : Form {
    tui::Editor editor;
    bool update(const tui::Event& e, tui::Size s) {
        if (e.kind == tui::Event::resize) editor.dragging = false;
        if (fits(s)) {
            if (e.kind == tui::Event::pointer && e.mouse.action == tui::Pointer::down &&
                tui::Rect{2, 4, 28, 1}.contains(e.mouse.x, e.mouse.y))
                focus = project;
            if (focus == project && editor.input(name, e)) return true;
        }
        return Form::update(e, s);
    }
    tui::Canvas frame(tui::Size s) const {
        auto c = Form::frame(s);
        if (fits(s) && focus == project) editor.paint(c, name);
        return c;
    }
};
```

鼠标在工程名上按下，同一条消息先让表单把焦点交给 `project`，再让编辑框定位，您不用点两次。编辑框认得 `q`，就把它写进名字，`Form` 根本见不到这个键。Tab 留给表单去切换焦点。切走后不再叠画光标，`editor` 里的两个端点倒还在。

把 `main.cpp` 换成：

```cpp
#include "edit_form.hpp"

int main(int argc, char** argv) {
    EditForm form;
    return tui::run(form, argc, argv);
}
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/tui --plain 68 24
./build/tui
```

第一条运行命令的输出里，工程名还是「温度记录仪」。刚启动时焦点在芯片上，连 `editor.paint` 都没轮到。进入交互后按 Shift+Tab，再用 Ctrl+A 把工程名换成「海风路」。在名字这一行，从「风」的左半格按下，拖到「路」的左半格松开。

![终端里的工程名是「海风路」，只有中间的「风」占的两格反色](../images/terminal/selection.png)

现在输入「滨」。换回「海风路」，把按下和松开的地点对调，再换一次。两次都应该得到「海滨路」。要重现开头的错，临时把 `first`、`last` 改成前面那两个没排过序的值，重新构建试过后再恢复。

现在按一下 `q`，确认它进了工程名。按 Tab 离开编辑框，再按 `Q` 就能退出。要是您还想改改目标芯片，等一下，明明给了五个型号，[怎么屏幕上只看得到一个](./39-scrolling.md)？

对照源码：[单行编辑器](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/ui/editor.hpp)、[编辑框和表单](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/edit_form.hpp)、[程序入口](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch07-board/examples/lesson36.cpp)。
