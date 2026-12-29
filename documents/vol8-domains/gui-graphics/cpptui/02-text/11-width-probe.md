---
title: "11 · 拿自己的终端核对列宽"
chapter: 2
order: 11
description: "用第九列的一根竖线核对程序和终端各给文字留了几格，再给分组函数写一份不依赖字体的测试。"
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["10 · 给字母加上重音，光标要多走一格吗？"]
related: ["12 · 数字变长了，怎么让单位留在原位？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 11 · 拿自己的终端核对列宽

笔者刚才说，[给 `e` 加一个重音](./10-clusters.md)，光标只用走一格。证据呢？

把 `columns=1` 那行输出贴给您看，好像还真不太合适。这个 1 是谁算出来的？咱们自己的函数。您就是把 `width` 改成碰见什么都交回一个 1，它也能打印出 `columns=1` 来。

那直接看字有多宽行不行？您找个居中的小圆点 `·` 看看，给它留一格还是两格，画出来可能都是很小的一个点。笔者想看的其实是它**后面那个字从哪儿开始**。正好，咱们前面画过一根竖线。

## 请看第九列

在 `~/my-tui` 里把 `main.cpp` 换成下面这版。第一行写满八个数字，竖线就落在第九列。其余各行让 `width` 估一个宽度，按它的估计补空格，看看竖线能不能回到同一个位置。

```cpp
#include <iostream>

#include "base/text.hpp"

int main() {
    std::cout << "12345678|\n";
    for (std::string_view s : {"A中B", "e\u0301", "\U0001f642", "·", "\u2764\ufe0f"}) {
        auto w = tui::width(s);
        std::cout << s << std::string(w < 8 ? 8 - w : 0, ' ') << "| " << w << '\n';
    }
}
```

请在常用的终端里把窗口拉宽一些，免得一行放不下自动折行。这里没有改工程配置，直接用已有的 `build` 目录：

```bash
cmake --build build --parallel 2
./build/tui
```

![xterm.js 里前四根竖线都跟第九列的标尺对齐，只有心形那行的竖线向左偏了一格，旁边却写着 2](../images/terminal/ruler.png)

诶，笔者这里最后一根竖线歪了。右边明明写着 `2`，竖线却跑到了标尺上 `8` 的正下方。这张图用的是 VS Code 随附的 xterm.js 6.1.0-beta.291，启用了 Unicode 11 宽度表，等宽字体用 Consolas。您在自己的终端里试出来，也可能是另一行没对上。

您数数，程序认为心形占两格，就补了六个空格。现在竖线落在第八列，前面一共用了七格。扣掉那六个空格，笔者这次运行时，终端给心形留的居然只有一格。

拿 `·` 举例。程序给了它一格，后面就补了七个空格。假如您看到这一行的竖线比标尺靠右一格，说明从行首走到了竖线之前，一共走了九格。扣掉已知的七个空格，您这边给圆点留了两格。反过来，竖线要是往左偏，说明程序多算了宽度，补的空格少了。

您可以把几行结果记在一起，顺手写明终端的名字、版本、字体和有关宽字符的设置。比如“`·`，函数算 1，竖线在第十列，推算占 2”就是上面那个假设的记录。要是只有一个空方框，竖线的位置却对得上，也请把这两件事分别记下来。换字体也许能找回缺的字形，光标前进了几列却不见得跟着变。

## 有一条竖线，排齐了也别太相信它

看最后那个 `\u2764\ufe0f`。前半个 U+2764 是心形符号，跟在后面的 U+FE0F 是个变体选择符，用来请求前面的字符采用[表情样式](https://www.unicode.org/reports/tr51/#Presentation_Style)。您在屏幕上看见的也许是一颗红心，也许是单色的，颜色并不能告诉咱们分组做对了没有。

咱们的 `next_glyph` 会把这两个码点放在一起吗？您不用运行调试器，翻翻 `base/text.hpp` 里的 `accent` 就行。它只认识 U+0300 到 U+036F 这一段，U+FE0F 可差得远了。于是函数把心形和选择符各取了一次，又都没在 `columns` 的双列区间里找到，按一加一算出了两列。

所以，哪怕您的终端把这整个符号画成两列，竖线正好对齐，按咱们的函数去移动编辑光标，仍然会在心形和选择符之间多停一次。您要查的是字符该怎么分组，可以看 [UAX #29](https://www.unicode.org/reports/tr29/)。要查宽窄属性，再看 [UAX #11](https://www.unicode.org/reports/tr11/)。前面那两个小函数各自只做了很有限的一部分。

## 哪些检查能交给 CTest

要把“在笔者这个终端里竖线排得齐”直接写进测试，您得连终端带配置一起准备好。可要检查 `e` 和重音合起来有没有算成一格，哪怕电脑上连能画这个字的字体都没有，照样能问 `width`。

请在 `main.cpp` 旁边新建 `text_test.cpp`。注意最后那几行，笔者还给它塞了一条眼熟的终端指令。

```cpp
#include "base/text.hpp"
#include <iostream>

int main() {
    for (auto [text, expected] :
         {tui::Glyph{"A中B", 4}, {"e\u0301", 1}, {"\U0001f642", 2}, {"\xe9", 1}, {"\x1b", 1}}) {
        if (tui::width(text) != static_cast<std::size_t>(expected)) return 1;
    }
    std::string_view rest = "\x1b[31m";
    if (tui::next_glyph(rest).text != "\ufffd" || rest != "[31m") return 1;
    std::cout << "text ok\n";
}
```

前三组您都见过。第四组 `\xe9` 只有一个字节，可别把它跟预先组合好的 `é` 弄混了。那个字母的 UTF-8 编码是 `c3 a9`。这里只有一个三字节序列的开头，解码器交回替换字符，按咱们的约定占一格。

最后那个 `\x1b` 更有意思。要是有人改坏了 `next_glyph`，把 ESC 原样交了回来，`columns` 里的默认值正好也是 1。只比宽度能看出区别吗？所以笔者拿 `\x1b[31m` 又试了一次，直接检查函数交回来的文字是不是 U+FFFD，顺便检查还剩下什么。留下 `[31m` 才说明这一回只取走了开头那个 ESC。

::: warning 竖线和测试各有看不到的地方
探测程序把已知样例原样写出去，适合看终端怎样排版。测试程序检查自己的分组和替换规则，不会把输入的控制字节交给终端执行。别把来历不明的字符串直接塞进前一个程序里打印。
:::

请在现有 `CMakeLists.txt` 末尾追加下面三行，原来那项 `status.line` 也留着：

```cmake
add_executable(text_test text_test.cpp)
target_link_libraries(text_test PRIVATE base)
add_test(NAME text.width COMMAND text_test)
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

在自己跟着写的工程里，现在应该能找到 `status.line` 和 `text.width` 两项。对照工程里还多登记了一项 `tui.preview`，所以您直接用仓库里的配置时会看见三项。

试一下把 `text_test.cpp` 里笑脸的期望值从 2 改成 1，再构建、运行测试。这回 `text.width` 会失败，`./build/tui` 里的笑脸却不会跟着缩小。程序遇到第一组不符合预期的数据就 `return 1`，所以您能知道哪一项测试失败了，却看不出是里面的哪一个样例。以后样例多了，笔者会在返回前把样例编号、期望值和实得值也打印出来。请把这个 1 改回 2，再构建并确认两项测试都通过。

现在连一根竖线都能放在指定的位置了。把它换成 `Hz`，前面的数从 `9.5` 变到 `100.0`，您希望[数字往哪边长](./12-alignment.md)？

仓库里可以分别查看[画标尺的程序](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/examples/lesson10.cpp)、[检查宽度和替换的测试](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/text_test.cpp)和[工程配置](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/CMakeLists.txt)。
