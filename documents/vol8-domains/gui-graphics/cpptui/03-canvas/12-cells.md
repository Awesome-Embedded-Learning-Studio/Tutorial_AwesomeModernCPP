---
title: "往“时”字的右半格写一个 A"
chapter: 3
order: 12
description: "CppTUI 第 12 课：一格一格存字的画布，宽字续格的记法，覆盖时怎么不留半截"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["数字变长了，怎么让单位留在原位？"]
related: ["让终端画出整张画布"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 往“时”字的右半格写一个 A

[上一课咱们给状态栏做了左右两版对照，居中那一版留给您动手](../02-text/11-alignment.md)，靠的是把字符拼成一行再交出去。现在请您在纸上画四个格子，写上占了四格的 `时钟`。要是咱们指定在左起第二格写一个 `A`，原来的 `时` 还留不留？

## 咱们要改的是哪一格

咱们从 0 开始给列编号，`时` 占了第 0、1 列，`钟` 占了第 2、3 列。要是按字符串的字节下标去改，您找到的下标 1 还在 `时` 的 UTF-8 编码中间。要是按字素的顺序从 0 数起，下标 1 指的却是 `钟`。咱们想改的是第 1 列，正好落在 `时` 的右半边。

笔者打算把纸上的格子搬进程序里，记下每个字占的是哪几格。这样咱们写 `A` 的时候就能找到整个 `时` 字，把它占的两格都清掉，右边的 `钟` 还在原处。存放这些格子的表就是咱们要写的画布。

## 完整的画布代码

请您在 `~/my-tui` 里新建 `base/canvas.hpp`，把下面的完整代码写进去。后面咱们还会挑出几段来读，不用再往文件里添第二遍了：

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

## 宽字的第二格存什么

咱们把 `时` 存在第 0 列，第 1 列还要再存一遍吗？您看 `plain()` 拼接的是每一格的 `text`，存了两遍就会打出两个 `时`。所以第二格只记它是前一个字的续格：

```cpp
struct Cell {
    std::string text = " ";
    int width = 1;
    int ink = 0;
    bool operator==(const Cell&) const = default;
};
```

咱们把普通空格和续格比一比。默认的 `Cell` 里，`text` 存了一个空格，`width` 记的是 1。宽字的首格里存着整个字，宽度记的是 2，而续格的 `text` 是空字符串，`width` 记的是 0。这样咱们就能从续格往左找到首格了。`ink` 留给以后的颜色设置，本例里咱们用的是默认值 0。

## 画布怎么摆这些格子

咱们把画布一行接一行地存在 `cells_` 里。画布的行号 `y` 和列号 `x` 都从 0 开始算，`y` 乘上画布的总列数 `cols_`，得到的只是第 `y` 行的行首下标。咱们还得加上列号 `x`，才是要找的格子在 `cells_` 里的下标 `y * cols_ + x`：

```cpp
class Canvas {
    int cols_, rows_;
    std::vector<Cell> cells_;
```

咱们在构造函数里检查画布的尺寸。只要行数或列数超出了 1 到 512 的范围，您就会收到 `std::invalid_argument` 异常，后面的 `resize` 也就不会执行了：

```cpp
    Canvas(int cols, int rows) : cols_(cols), rows_(rows) {
        if (cols < 1 || rows < 1 || cols > 512 || rows > 512)
            throw std::invalid_argument("canvas dimensions");
        cells_.resize(cols * rows);
    }

    const Cell& at(int x, int y) const {
        if (x < 0 || y < 0 || x >= cols_ || y >= rows_)
            throw std::out_of_range("canvas position");
        return cells_[y * cols_ + x];
    }
```

`at` 是只读的，坐标越界的时候它照样抛异常，咱们写错了坐标就能在当场把问题抓住。

## 擦格子的时候，一次擦一整个字

![宽字覆盖示意：在第 1 列写入 A，第 0 列恢复为空格，第 2 列的钟保持不变](../images/lesson12-cells.png)

覆盖是画布最容易出错的地方。假设格子里的旧字是“时”，咱们要往它的右半格写一个 A：右半格的 `width` 是 0，要是咱们只清它，“时”的左半格就还杵在原地，A 落进续格以后画布里的槽位就对不上了，咱们把串拼出来一量，五列就塞不进咱们的四列画布。所以擦任何一个格子的时候，咱们都得看清它是不是续格。是的话咱们就退回字头，再把整个字的两格一起清掉：

```cpp
    void erase(std::size_t i) {
        if (cells_[i].width == 0) --i;
        if (cells_[i].width == 2) cells_[i + 1] = {};
        cells_[i] = {};
    }
```

咱们拿第 1 列的下标走一遍。`erase` 发现这里的宽度是 0，就把自己的 `i` 减到 0。第 0 列的宽度是 2，所以它把第 1 列和第 0 列都恢复成了默认的空格。您再回头看参数，`erase` 拿到的是下标的副本，所以 `put` 里写 `A` 的位置还是第 1 列。

## 放字进去

咱们往画布里放一串字，其实就是一个循环：每次取出的是一个字素，咱们再找地方把它搁下。字素的拆分工作，第 9 课的 `next_glyph` 已经替咱们做好了，这里咱们只管边界：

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

如果您传进来的 `y` 越界了，或者起始的 `x` 是负数，咱们就直接返回，哪怕字符串的后半段能落进画布也不画。起始的 `x` 大于等于 `cols_` 时，`while` 的条件不成立，同样什么都不写。

起点在画布里才有右侧裁剪的事。`room` 是咱们这次调用还能写的格数，默认值跟画布的列数上限一样是 512。要是下一个字素超出了 `room`，或者越过了画布的右边界，咱们就停在这个字素之前，已经写好的字都留着。

您看写 `A` 的时候，`put` 只调用了一次 `erase(i)`，旧字 `时` 的两格都由这次调用清掉了。只有咱们要写的新字占两格，才会走到 `if (glyph.width == 2)` 里的 `erase(i + 1)`。要是您在同一个位置改写 `中`，新字要占的是第 1、2 列，右边碰到的恰好是 `钟` 的首格，所以还得把 `钟` 占的两格也清掉。

`plain` 的活是把整张画布拼成文本，咱们在命令行里看结果就方便了：

```cpp
    std::string plain() const {
        std::string result;
        for (int y = 0; y < rows_; ++y) {
            for (int x = 0; x < cols_; ++x) result += at(x, y).text;
            result += '\n';
        }
        return result;
    }
```

## 动手：把 A 写进“时”的右半格

头文件已经写好了，接下来请您把工程里的 `main.cpp` 整个换成下面的内容。咱们在同一张四列一行的画布上写两回，每回写完都用 `plain()` 把画布的内容打印出来：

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

咱们照旧在 `~/my-tui` 里构建，测试咱们也跟着跑一遍：

```bash
cmake -S . -B build
```

配置的日志里大半是编译器探测，咱们只留最后一行，写到哪个目录是笔者机器上的事，您跑出来的路径会不一样：

```text
-- Build files have been written to: /tmp/cppclass-12.7ugbl6wq/source/build
```

```bash
cmake --build build --parallel 2
```

编译日志一个目标一个目标地刷，咱们只留最后两行：

```text
[100%] Linking CXX executable text_test
[100%] Built target text_test
```

```bash
ctest --test-dir build --output-on-failure
```

测试的清单咱们原样留下，顶上一行项目路径就省了：

```text
1/2 Test #1: status.line ......................   Passed    0.00 sec
2/2 Test #2: text.width .......................   Passed    0.00 sec

100% tests passed out of 2
```

您看测试的名字，过的是状态行和文本宽度两项测试。咱们刚写的覆盖检查放在 `main()` 的返回语句里，还得运行编出来的程序：

```bash
./build/tui
```

```text
时钟
 A钟
```

第二行开头多出来的空格就是证据：第 0 列被咱们清成了空格，“时”整字让了位，A 坐进了第 1 列，“钟”安稳地待在原处。返回值里的比对就是本课的验收，只要画布拼出来的行跟验收串对不上，程序就以非零码退出了。

## 试坏与改回

笔者去掉了 `erase` 里遇到续格就往左退的那行代码，重新编译运行后得到的第二行是 `时A钟`，程序的退出码是 1。您对照着 `plain()` 看就明白了：第 0 列还存着完整的 `时`，第 1 列又写进了 `A`，拼起来的文字就多占了一列。

请您把 `base/canvas.hpp` 里的 `if (cells_[i].width == 0) --i;` 注释掉，保存后在 `~/my-tui` 里重跑上面的构建命令，再运行刚编好的 `./build/tui`。要看退出码的话，紧接着在同一个终端里敲 `echo $?` 就行了。试完请您恢复注释掉的代码，重新构建并运行后核对第二行开头的空格和退出码 0。

还想试试右侧裁剪的话，您可以在写完 `A` 之后、第二次打印之前加上 `c.put(3, 0, "中")`。四列的画布从第 3 列起只剩一格，放不下两格宽的 `中`，所以这次调用什么也不写。

## 小结与本课文件

这回咱们用 `plain()` 把格子里的文字拼了起来。下一课咱们换个实验，用渲染器把光标移回原点再逐格画出完整的 `时钟`。续格里存的是空字符串，渲染器还要为它发指令吗？咱们还会量一量连刷两帧时第二帧的输出字节数。

笔者把本课改动的两个文件放在了下面的目录里，您得把它们放回前几课的工程里才能编译：

- [第 12 课源码（GitHub）](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/12)

这课的选做题 CP03 在[实验工程](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/README.md)里，不在您自己的 `~/my-tui` 里。导出的 `cp03-canvas/practice/base/src/canvas.cpp` 里，`Canvas::erase_glyph` 遇到续格就返回了，请您改成退回首格再擦掉整个宽字。咱们再往“时”的右半格写个 A，得到的应该是 `" A钟"`：A 的左边恰好有一个空格，整行的宽度仍是四列。
