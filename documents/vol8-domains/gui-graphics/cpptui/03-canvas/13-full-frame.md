---
title: "让终端画出整张画布"
chapter: 3
order: 13
description: "CppTUI 第 13 课：亲手写第一版渲染器，把画布翻译成光标定位序列，连刷两帧实测字节数"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["往“时”字的右半格写一个 A"]
related: ["画面没变，还要再发一遍吗？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 让终端画出整张画布

[上一课咱们往“时”字的右半格写了一个 A](12-cells.md)，画布的格子一格一格躺在内存里，改了哪里就动哪里。可是内存里的表格终端看不见，中间还差一道翻译的活，渲染器接过了整张画布，把它翻成终端听得懂的指令再发出去。这一课笔者带您把翻译从零写出来，写完咱们连刷两帧，把第二帧的字节数当场量出来，量出来的记录第 14 课还要接着用。

## 渲染器怎么翻这张表

画布已经知道每个格子显示什么、占几格、什么颜色，渲染器的活儿其实就一件事，它把每个格子变成一条挪光标、设颜色、写字的指令。定位和样式的指令终端本来就认，它们是一套叫 VT100 的控制序列，上世纪七十年代的 VT100 终端把它们定下来，如今的终端模拟器基本都认，完整的指令表在 [VT100 用户手册第三章](https://vt100.net/docs/vt100-ug/chapter3.html)里。咱们用到的只有三条：清屏的 `\x1b[2J`，挪光标的 `\x1b[行;列H`，还有设置显示属性的 `\x1b[数字m`。开头的 `\x1b` 是 ESC 字符，终端看见它就知道往后都是指令了，咱们平时打的字不会触发这一套。

第一版咱们选整屏重画的路子，每帧都从头到尾把全部的格子发一遍。这么做笨，可它是对的，画布长什么样画面就该是什么样，不依赖上一帧留下了什么。等帧数多了咱们再回头收拾字节数，那是下一课的事。还有一个取舍值得咱们留意：`width` 记 0 的续格，咱们直接跳过不发。宽字的字头一画就占了两位，续格在画布里存的其实是空串，所以咱们跳过它不发。要是咱们也给续格发一条定位加设色，那等于咱们把字节花在不画任何东西的格子上，下一课咱们量字节数时就能当场看见这笔浪费。

## 写出第一版 paint.hpp

咱们把下面的代码存成新文件 `base/paint.hpp`，让它和上一课的 `canvas.hpp` 做邻居：

```cpp
#pragma once
#include "canvas.hpp"
#include <format>

namespace tui {
inline std::string draw(const Canvas& now) {
    std::string out = "\x1b[2J";
    for (int y = 0; y < now.rows(); ++y) {
        for (int x = 0; x < now.cols(); ++x) {
            const auto& cell = now.at(x, y);
            if (cell.width == 0) continue;
            out += std::format("\x1b[{};{}H\x1b[{}m", y + 1, x + 1, cell.ink);
            out += cell.text;
        }
    }
    return out + "\x1b[0m";
}
}  // namespace tui
```

几处细节值得咱们停下来看。终端的行列从 1 数起，画布的格子从 0 数起，所以定位时要加一，不加的话字就画偏一格。`std::format` 把坐标和颜色填进控制序列的对应位置，比手工拼接字符串省心多了，不过编译器和标准库得支持它才用得了。颜色直接用格子里存的数字编码，格子里的 `ink` 默认是 0，等于什么属性都不设，本课摆的“时钟”传了 36，36 在设色指令里表示的是青色前景，机制照这个思路立起来就够用了，剩下的留到后面几课再展开。结尾还追加了 `\x1b[0m`，这里的 0 是把所有的属性恢复成默认，免得程序退出后终端还穿着帧里的颜色。整个函数标了 `inline`，头文件是要被多个源文件包含的，加了它就不会重定义。

## 连刷两帧，量一量字节

把工程里的 `main.cpp` 整个换成下面的代码。画布还是四列一行的老样子，咱们摆上“时钟”，又把画布连画了两遍，把每遍的字节数打印出来：

```cpp
#include "base/paint.hpp"
#include <iostream>

int main() {
    tui::Canvas c(4, 1);
    c.put(0, 0, "时钟", 36);
    auto first = tui::draw(c);
    auto second = tui::draw(c);
    std::cout << first << second << '\n';
    std::cout << first.size() << ' ' << second.size() << '\n';
}
```

咱们照旧在 `~/my-tui` 里配置和构建，下面的构建日志只摘了关键行，动态的路径都省去了：

```bash
cmake -S . -B build
```

```text
-- Configuring done (0.2s)
-- Generating done (0.0s)
```

```bash
cmake --build build --parallel 2
```

```text
[ 83%] Built target tui
```

前面几课的 `status_test` 和 `text_test` 都还在工程里，咱们跑一遍测试，确认没把老代码碰坏了，测试输出也做了摘录：

```bash
ctest --test-dir build --output-on-failure
```

```text
1/2 Test #1: status.line ......................   Passed    0.00 sec
2/2 Test #2: text.width .......................   Passed    0.00 sec

100% tests passed out of 2
```

然后咱们跑程序本身。第一行输出是真的控制序列，终端会把它画成一闪而过的画面，笔者在这里只摘录第二行的数字，中间的具体字节您在自己的终端里亲眼看：

```bash
./build/tui
```

```text
36 36
```

两帧各 36 字节的来历，咱们手工核对一遍就明白了：清屏用的 `\x1b[2J` 占 4 字节。“时”“钟”两个字各发了一组，定位用的 `\x1b[1;1H` 是 6 字节，设色用的 `\x1b[36m` 是 5 字节，一个汉字占了 3 字节，所以每组是 14 字节，两个字加起来就是 28 字节了。收尾恢复默认的 `\x1b[0m` 再占 4 字节，咱们算一下：4 加 28 加 4 正好是 36。第二帧跟第一帧的内容一模一样，连字节的数目也一个不多，这就是本课的实测记录，两帧的字节都对得上，画面观感笔者替不了您，您在自己的终端里跑一遍就能亲眼确认。至于连刷看起来闪不闪、闪得多明显的体感，就得随终端和刷新时机而异了，笔者不敢替您的终端打包票，不过第 14 课就靠它派上用场：整屏重画的字节全花在没变化的地方，差量渲染要省下的正是这些重复字节。

## 试坏与改回

好玩的实验来了。请把 `draw` 里的 `if (cell.width == 0) continue;` 注释掉，重新构建了再跑。续格跟着字头一起发了，咱们在自己这边实测，`size()` 打出来的数从 36 36 变成了 58 58。每个续格存的虽然是空串，它还是领到了一条定位加一条设色，定位用的 `\x1b[1;2H` 是 6 字节，设色用的 `\x1b[36m` 是 5 字节，所以咱们一帧要为它们多付 22 字节，36 加 22 正好对上了 `size()` 报出来的 58。咱们对照画面看，画面其实没有坏，咱们把变体程序接到 GNU Screen 里做了文字硬拷贝，可见的字还是“时 钟”，咱们对照着看过，画面里没有哪个续格真的画出独立的半个汉字。代价其实落在字节上，咱们多发的这部分全花在不画任何东西的格子里，这正是跳过续格省下的那一笔。看完咱们把它改回来，字节数就落回 36 了。要是您想再折腾一下，咱们可以把画布加大到 `Canvas c(10, 3)`，咱们摆上几行字再连刷两帧，亲手算一算新帧的字节数，看看跟 `size()` 打出来的数对不对得上。

## 小结与本课文件

这一课也是只动两个文件：咱们新建了 `base/paint.hpp`，又替换了 `main.cpp`。画布的职责是显示什么，渲染器的职责是怎么送到终端，两边从这一课起正式分开了，下一课咱们让渲染器记上一帧，逐格比对了再发。

您可以对照[`examples/full_frame.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/examples/full_frame.hpp)、[`examples/lesson13.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch03-canvas/examples/lesson13.cpp)。为了和下一课的差量渲染器放在同一站，咱们把这课的 `base/paint.hpp` 在示例里另存为 `examples/full_frame.hpp`。
