---
title: "13 · 往“时”字的右半格写一个 A"
chapter: 3
order: 13
description: "把“时钟”写进四列画布，再往第二列写一个 A。用多出来的一列追查宽字覆盖，给画布定下裁剪的办法。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["12 · 数字变长了，怎么让单位留在原位？"]
related: ["14 · 让终端画出整张画布"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 13 · 往“时”字的右半格写一个 A

请您看一眼[上回排过的读数](../02-text/12-alignment.md)，第二行开头写的是「时钟」。要是笔者说，您帮我把第二个字换成 `A`，这事好办，改完叫「时A」。

可要是我说，把 `A` 写到**第二列**呢？

从 0 数起，第二列的横坐标是 1。您按 UTF-8 的字节找，下标 1 在「时」的编码中间。按[前面写的 `next_glyph`](../02-text/10-clusters.md) 一个字素一个字素地取，下标 1 又跑到「钟」去了。咱们要写的地方，偏偏在「时」占的两格当中的右边那格。

您可能要问，谁会这么改字啊？写文章的时候笔者当然也不会。可假如这行读数上面弹出了一扇小窗，窗框的左边恰好落在第二列，您打算让窗框绕开这个字吗？

## 不妨先在内存里画一回

笔者给这扇窗定个画法。先把底下的读数画好，再往上盖窗框。凡是窗框碰着的宽字，整个擦掉，别的字留在原位。这样一来，写读数的函数甚至不用知道待会儿要弹窗。

桌面 GUI 里也有把画面暂存在内存里、画好了再送去显示的做法。例如 Qt 6 的 [QBackingStore](https://doc.qt.io/qt-6/qbackingstore.html) 给窗口留了一块绘图区，还可以只把指定区域的内容更新到窗口上。轮到终端，咱们能指定的是哪行哪列写什么字，没法单独给「时」的右边几个像素涂色。那就按终端的本事来，一列一格，在内存里给这张表起个名字叫 `Canvas`，画布。

在 `~/my-tui` 新建 `base/canvas.hpp`，下面几段依次接着写。工程沿用 Linux 下的 C++23。笔者先把一个格子写出来，您看看空格和空字符串能不能互换。

```cpp
#pragma once
#include "text.hpp"
#include <stdexcept>
#include <utility>
#include <vector>

namespace tui {
struct Cell {
    std::string text = " ";
    int width = 1;
    int ink = 0;
    bool operator==(const Cell&) const = default;
};
```

咱们把「时」整个存在第 0 列，宽度填 2。要是第 1 列再存一个「时」，顺着读出来就成了「时时」。填一个空格呢？「时」自己已经占了两列，您再补个空格，「钟」就得往右挪了。

所以第 1 列的 `text` 留空，`width` 填 0，表示「这格归左边的字用」，下文叫它**续格**。反倒是真正的空白要存一个空格，宽度为 1，正好是 `Cell` 的初值。`ink` 留给颜色，暂时用 0。末尾的 `= default` 是 [C++20 起的默认比较](https://en.cppreference.com/w/cpp/language/default_comparisons.html)，以后比较两格是否相同，连颜色也会算进去。

## 谁都可以读一格，能不能只改一格？

![宽字覆盖示意：在第 1 列写入 A，第 0 列恢复为空格，第 2 列的钟保持不变](../images/lesson12-cells.png)

您拿笔把图里第 1 列的续格改成 `A`，左边的「时」先别擦。现在把四格的文字连起来念一遍，得到了「时A钟」。好家伙，四列的画布居然排出了五列字！

笔者不打算把修改格子的权力交给调用的人。要写字，得经过画布，让它有机会把旧字擦干净。接着写到刚才的 `namespace tui` 里：

```cpp
class Canvas {
    int cols_, rows_;
    std::vector<Cell> cells_;

    void erase(std::size_t i) {
        if (cells_[i].width == 0) --i;
        if (cells_[i].width == 2) cells_[i + 1] = {};
        cells_[i] = {};
    }

public:
    Canvas(int cols, int rows) : cols_(cols), rows_(rows) {
        if (cols < 1 || rows < 1 || cols > 512 || rows > 512)
            throw std::invalid_argument("canvas dimensions");
        cells_.resize(cols * rows);
    }

    int cols() const { return cols_; }
    int rows() const { return rows_; }
    const Cell& at(int x, int y) const {
        if (x < 0 || y < 0 || x >= cols_ || y >= rows_) throw std::out_of_range("canvas position");
        return cells_[y * cols_ + x];
    }
```

把 `erase` 的参数代成 1 就好读了。看到宽度为 0，它沿着续格退回第 0 列。这里的字占两格，于是第 1 列和第 0 列都恢复成了普通空格。`erase` 改的是自己的下标，等会儿调用它的地方还记着 `A` 要写在第 1 列。

这里敢往左退一步，是因为画布自己保证了续格左边一定有个宽字的首格。要是 `at` 把格子交给您随便改，往行首填个宽度 0，您再回来看看这个 `--i` 该往哪儿退？所以 `at` 只交出只读的引用，连读的位置错了也会报 `std::out_of_range`。

`cells_` 里各行首尾相接。比如每行四列，第 2 行第 1 列（都从 0 算）前面已经有两整行，再走一格，下标就是 `2 * 4 + 1`。构造时把行列都限在 1 到 512 之间，超出范围先报 `std::invalid_argument`，不会拿那个尺寸去分配格子。

## 右边放不下了，原来的字还在吗？

这回留着原来的「时钟」，直接往最右一格写个占两格的「中」。新字放不下，要是先擦了「钟」再检查宽度，岂不白白丢了一个字？您看下面的 `break` 和 `erase`，哪一个在前面？

```cpp
    void put(int x, int y, std::string_view s, int ink = 0, int room = 512) {
        if (x < 0 || y < 0 || y >= rows_) return;
        while (x < cols_ && !s.empty() && room > 0) {
            auto glyph = next_glyph(s);
            if (glyph.width > room || x + glyph.width > cols_) break;
            const auto i = y * cols_ + x;
            erase(i);
            if (glyph.width == 2) {
                erase(i + 1);
                cells_[i + 1] = {"", 0, ink};
            }
            cells_[i] = {std::move(glyph.text), glyph.width, ink};
            x += glyph.width;
            room -= glyph.width;
        }
    }
```

`next_glyph` 取走一段文字，`x` 就按它占的列数往右走。画到右边沿自然得停，可有时候屏幕还宽着呢，左栏的名字已经快盖到右栏的读数了。为此调用的人还能传一个 `room`，限定这次新写的字最多占几列。默认的 512 列够铺满最宽的一行。哪边先放不下，就停在哪个字之前，已经写上的部分保留。

::: warning 这还算不上任意矩形的裁剪
起点在画布外，`put` 会放弃整串文字，哪怕后半段能伸进来。还有个容易忽略的地方，`room` 限制的是新字的宽度。往「时」的右半边写一个 `A`，哪怕 `room` 只有 1，也得连左边那格一起擦。
:::

再回头看 `erase(i + 1)`。既然 `erase(i)` 已经会擦掉两格，为什么还得再来一次？您在「时钟」的第 1 列写个「中」试试。它的左边碰着了「时」，右边恰好又碰着了「钟」，这回要擦掉的是两个完整的字。

还差一段就能看结果了。把每格的 `text` 按行接起来，续格自然什么也不添。记得在这儿合上类和命名空间。

```cpp
    std::string plain() const {
        std::string result;
        for (int y = 0; y < rows_; ++y) {
            for (int x = 0; x < cols_; ++x) result += at(x, y).text;
            result += '\n';
        }
        return result;
    }
};
}  // namespace tui
```

## 四列的画布，能打出五列字吗？

把 `~/my-tui/main.cpp` 换成下面这段。笔者在第二次打印之后特地又读了一遍 `plain()`，免得您还得对着终端数空格。

```cpp
#include "base/canvas.hpp"
#include <iostream>

int main() {
    tui::Canvas c(4, 1);
    c.put(0, 0, "时钟");
    std::cout << c.plain();
    c.put(1, 0, "A");
    std::cout << c.plain();
    return c.plain() == " A钟\n" ? 0 : 1;
}
```

回到 `~/my-tui`，原来的构建配置就够用：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

请留意测试的名字（这里省略了路径）：

```text
1/2 Test #1: status.line ......................   Passed    0.00 sec
2/2 Test #2: text.width .......................   Passed    0.00 sec

100% tests passed out of 2
```

一个管状态行，一个管文字宽度。还没人查过覆盖呢，刚写的检查得运行 `tui` 才算数。

```bash
./build/tui
```

![第一行是「时钟」，第二行的 A 出现在「时」的右半格，「钟」的位置没变](../images/terminal/continuation.png)

「钟」上下对齐，第二行开头空了一格。紧接着敲 `echo $?`，看到 0 就表示连行末的换行符也对上了。

现在请您把 `base/canvas.hpp` 里遇到续格就往左退的那行 `if (cells_[i].width == 0) --i;` 注释掉，保存后再跑：

```bash
cmake --build build --parallel 2
./build/tui
echo $?
```

第二行果然成了 `时A钟`，退出码 1。您看，`plain()` 连一行代码都没改，原封不动读了四个格子，照样能打出五列字。请把刚才那行恢复，重新构建，确认退出码回到 0。

还记得前面说要把「中」往最右边挤吗？在写完 `A` 之后、第二次打印之前添上 `c.put(3, 0, "中");`。要是这回「钟」不见了，您就回去看看 `erase` 和检查宽度的那两行谁在前面。

刚才两次打印，第二行出现在第一行下面。这对检查结果挺方便，可有谁愿意看着一个弹窗把原来的窗口挤到上一行去呢？接下来得让[终端在原来的位置画出这张画布](./14-full-frame.md)了。

分段写头文件时如果漏了括号，您可以对照完整的 [`base/canvas.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/base/canvas.hpp) 和 [`examples/lesson12.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/examples/lesson12.cpp)。
