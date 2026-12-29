---
title: "15 · 画面没变，还要再发一遍吗？"
chapter: 3
order: 15
description: "把时钟改成闹钟，终端只需重写哪一格？比较前后两帧，追查 36、0、18 个字节的来历，以及渲染器相信上一帧的条件。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["14 · 让终端画出整张画布"]
related: ["16 · 改颜色、换宽字和缩放后的重画"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 15 · 画面没变，还要再发一遍吗？

要省掉[上回第二帧的 36 个字节](./14-full-frame.md)，笔者有个特别省事的办法。把第二次 `draw` 删了嘛，明知道自己什么也没改，您还画它干什么？

可要是现在请您把「时钟」改成「闹钟」呢？

这一回不能删了。不过「钟」招谁惹谁了，为什么连它也要擦掉再写一遍？

## 谁知道「钟」没变

写程序的人当然知道。可上回的 `draw` 只拿到一张写着「闹钟」的画布。上一回您画的可能是「时钟」，也可能是「闹铃」，甚至一次也没画过。给它看同一张画布，三回要做的事却各不相同。要让 `draw` 自己决定省掉哪个字，至少得告诉它上回画了什么。

请在下面选一次画面不变，再把「时」换成「闹」。咱们暂时只看前后两张画布，猜猜哪些列得重新发指令，再和标出来的格子对一对。

<CppTuiCanvas />

「闹」明明占了两格，怎么只给一格发指令？因为新画布的第 1 列是续格，左边的「闹」一写出来就占了它的位置。后面的「钟」呢，终端上已经有一个好好的「钟」了。这两处都能跳过，理由却不同。

把想画的画面和以为已经显示的画面对照，只把需要改变的部分交给终端，这就是这里说的**差量渲染**。[早期 BSD curses 的论文](https://docs-archive.freebsd.org/44doc/psd/19.curses/paper.html)在 1.3 节就讨论过怎么省去多余的更新。您要是用过今天的 [ncurses](https://invisible-island.net/ncurses/man/curs_refresh.3x.html)，还可以先让几个窗口分别调用 `wnoutrefresh`，把各自的内容放到同一张虚拟屏幕上，等它们都画完了才调用一次 `doupdate` 去比较和更新。

这样做有个挺有意思的结果。假如底下的时钟变了，上面正好有个对话框把它挡得严严实实，负责画时钟的代码照常改字就行。等对话框把字盖住，两张最终画面一比，终端用不着知道底下发生过什么。

## 第一次画的时候拿什么来比

在 `~/my-tui` 里把 `base/paint.hpp` 整个换掉。原先的自由函数现在成了 `Renderer` 的成员，往后给同一个终端画画，请一直用同一个 `Renderer`。

```cpp
#pragma once
#include "canvas.hpp"
#include <format>
#include <optional>

namespace tui {
class Renderer {
    std::optional<Canvas> previous_;

public:
    std::string draw(Canvas now) {
        bool full =
            !previous_ || previous_->cols() != now.cols() || previous_->rows() != now.rows();
        std::string out = full ? "\x1b[2J" : "";
        for (int y = 0; y < now.rows(); ++y) {
            for (int x = 0; x < now.cols(); ++x) {
                const auto& cell = now.at(x, y);
                if (cell.width == 0) continue;
                if (!full && cell == previous_->at(x, y)) continue;
                out += std::format("\x1b[{};{}H\x1b[{}m", y + 1, x + 1, cell.ink);
                out += cell.text;
            }
        }
        previous_ = std::move(now);
        if (!out.empty()) out += "\x1b[0m";
        return out;
    }
};
}  // namespace tui
```

笔者一开始就不想拿空白画布冒充上一帧。您试想，程序启动前终端里还留着刚才的编译信息，第一张画布偏偏全是空白。拿两张空白画布一比，程序很满意，什么也不写，那些编译信息可还在呀！

所以 `previous_` 用 [C++17 的 `std::optional`](https://en.cppreference.com/w/cpp/header/optional.html) 表示「有一张画布，或者还没有」。没有上一帧时，`full` 为真，照旧清屏再画。哪怕有上一帧，只要行数或列数变了，笔者也宁可从头画一遍，下一篇再来试这个分支。

尺寸相同才轮到那个 `==`。当初给 [`Cell` 写的默认比较](./13-cells.md)终于用上了，字、宽度和颜色都相同才跳过。再往下看，样式复位也多了一道判断。要是无条件在末尾添上 `\x1b[0m`，您期待的 0 字节就成了 4 字节。

## 只让「闹」跑一趟

把 `main.cpp` 换成下面这段。暂时不把颜色和定位指令写到终端上，光看 `draw` 生成的字符串有多长。这样哪怕您的终端不认这些指令，也能和笔者对上数字。

```cpp
#include "base/paint.hpp"
#include <iostream>

int main() {
    tui::Canvas c(4, 1);
    tui::Renderer renderer;
    c.put(0, 0, "时钟", 36);
    auto first = renderer.draw(c);
    auto second = renderer.draw(c);
    c.put(0, 0, "闹", 36);
    auto third = renderer.draw(c);
    std::cout << first.size() << ' ' << second.size() << ' ' << third.size() << '\n';
    return second.empty() && !third.empty() ? 0 : 1;
}
```

在 `~/my-tui` 里按 C++23 编译。检查第二次有没有多画、第三次有没有漏画的代码在 `main` 末尾，别忘了最后一条命令。

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

<details>
<summary>前三条命令的输出节选，原来的两项测试还没检查渲染器</summary>

```text
[ 83%] Built target tui
```

```text
100% tests passed out of 2
```

</details>

![运行差量渲染示例，三次 draw 生成的字节数依次为 36、0、18](../images/terminal/delta.png)

前两个数正是咱们想要的。笔者请您单独算算第三个数，为什么恰好是 36 的一半？定位 6 字节，青色 5 字节，「闹」3 字节，再加上末尾 4 字节的复位，正好 18。碰巧而已，换成字母 `A`，您就不能再拿一半去估了。

::: warning 请别单独把 third 打到屏幕上
您看 `previous_ = std::move(now)` 在哪儿执行？`draw` 还没返回，渲染器已经把目标画面记下来了。这段实验只输出长度，所以终端压根没收到「时钟」。要看「闹钟」，请按顺序把 `first`、`second`、`third` 都写出去。实际程序中如果中途有别的输出覆盖了画面，或有一帧没送到，得让渲染器忘掉旧画面，例如换一个新的 `Renderer`，下次从整屏开始。
:::

## 把判断拿掉，怎么没回到 36？

如果您觉得省下来的全靠循环里那个 `continue`，不妨把 `base/paint.hpp` 中比较新旧格子的那行注释掉，另一个跳过续格的判断留着。

```cpp
// if (!full && cell == previous_->at(x, y)) continue;
```

重新构建，运行 `./build/tui`，再敲 `echo $?`。输出成了 `36 32 32`，退出码是 1，因为 `second.empty()` 没通过。怎么还少 4 个字节？您改的是循环里面，外边的 `full` 可没动呀。后两帧都没有清屏，少掉的正是 `\x1b[2J`。请恢复判断，再构建运行，确认回到了 `36 0 18`。

那现在能说画面没变时，重画就不花时间了吗？您把窗口开到 88 列、26 行，一圈循环照样得走过 2288 个位置，还要存上一张画布。假如每个格子都变了，比较了一大圈，和刚才关掉比较的版本相比，一个字也没少写。至于花在比对上的时间和省下的输出时间孰多孰少，这个只打印长度的程序可没量过。

笔者还给您留了个只改颜色的办法。在第三次 `draw` 之后加上 `c.put(0, 0, "闹", 31);`，再单独打印一次 `renderer.draw(c).size()`。原来的比较给出 18，若改为只比两格的 `text` 就成了 0。您也可以在上面的演示里勾选只比文字，看一看这次省掉的字节会让画面错在哪儿。下一篇咱们[直接去找那条设色指令](./16-repaint.md)，免得靠猜长度来认颜色。

参考工程里的 [`base/paint.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/base/paint.hpp) 和 [`examples/lesson14.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/examples/lesson14.cpp) 保留了比较完整格子的版本。
