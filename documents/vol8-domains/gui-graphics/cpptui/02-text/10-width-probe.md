---
title: "拿自己的终端核对列宽"
chapter: 2
order: 10
description: "CppTUI 第 10 课：程序算出的列宽与终端画出来的宽度是两回事，咱们写一个探测程序和一组测试，把字体造成的偏差记进自己的观察表。"
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["给字母加上重音，光标要多走一格吗？"]
related: ["数字变长了，怎么让单位留在原位？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 拿自己的终端核对列宽

上一课咱们问过[给字母加上重音，光标要多走一格吗？](09-clusters.md)，把字符分组补全了：组合重音贴回前面的字素，表情按自己的宽度算。接下来要回答一个更麻烦的问题，函数算出来的列宽，跟终端真正画出来的宽度，其实未必是同一回事。笔者想请您养成一个习惯，咱们把这两件事分开看，函数算错了叫分组错误，终端画歪了叫显示差异，两边的来源不一样，修法也就跟着不一样了。

## 为什么必须拿真终端核对

咱们写 `tui::width` 的时候，参考的其实有两份建议。列宽区间用的是第 8 课的小表，底本来自 Unicode 的[东亚宽度建议（UAX #11）](https://www.unicode.org/reports/tr11/)，它把字符分成了窄、宽、模糊等几类。组合符号怎么贴回前面的字素，出处是第 9 课提过的[文本分段建议（UAX #29）](https://www.unicode.org/reports/tr29/)。两份其实都只是建议，终端当不当回事还要看它自己的实现，再往下就到字体了。字体缺了某个字形，终端会拿别的字符顶上，宽度在您眼前说变就变。

所以课程只对支持范围内的字符保证列宽。范围其实写在两个文件里，`base/width.hpp` 的 `columns` 表管列宽区间，`base/text.hpp` 管重音段的贴回和替换规则，咱们只保证常见中英文加上一部分表情，组合符号咱们只认 U+0300 到 U+036F 一段。

别的序列咱们不保证。您在自己的机器上遇到了偏差，您记下来就好，遇到了就记进表里，没遇到咱们就照实写没有。

上一课的 `tui::width` 和 `next_glyph` 咱们接着用，`~/my-tui` 工程咱们也接着用，今天咱们只往里加一个探测程序和一组测试。

## 给工程加一个列宽探测

请您把 `main.cpp` 的全部内容换成下面这样：

```cpp
#include "base/text.hpp"
#include <iostream>

int main() {
    std::cout << "12345678|\n";
    for (std::string_view s : {"A中B", "e\u0301", "\U0001f642", "·", "\u2764\ufe0f"}) {
        auto w = tui::width(s);
        std::cout << s << std::string(w < 8 ? 8 - w : 0, ' ') << "| " << w << '\n';
    }
}
```

思路是这样的，头一行 `12345678|` 就是咱们的标尺，一眼就能看出后面每一行停在第八格的哪里。每行字符串咱们补空格补到第八格再画竖线，补完的竖线齐不齐，您拿眼睛对着标尺看一眼就知道，行尾那个数字是函数算出来的宽度。这里有两个值得念叨的字符。`❤` 后面跟着的 `\ufe0f` 是变体选择符，它其实是请求终端用彩色版本画这个符号，咱们的函数不认识它，红心和选择符各算了一格，两格其实是这么凑出来的，正好落在本课说的范围外，您终端里看到的宽度以您数出来的为准。轮到 `é` 的时候，咱们把它写成了 `e` 加组合重音，正好复用上一课的分组规则。

请您在 `main.cpp` 旁边新建 `text_test.cpp`，咱们拿它测分组这一侧：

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

这组测试替咱们守住了分组这一侧，五组期望值全是函数职责范围内该算对的。`\xe9` 也值得咱们说一句。它是孤零零的一个字节，按 UTF-8 的编码方案，0xE9 开头的本来是一个三字节序列，所以咱们只递给它一个字节，剩下的两个续字节咱们没跟着给，函数自然补不出完整的字符，所以它只好拿替换字符 U+FFFD 顶上一格，咱们数出来的宽度也就是 1。第 9 课那个预组字符 é 可不是这么写的，它在 UTF-8 里占的是 C3 A9 两个字节，所以它跟咱们这里的单字节样例是两回事。末尾那两行咱们专门用来看转义序列，`\x1b` 是 Esc 键发出的控制字节，它的十六进制写作 1B，是比空格还小的一个字节，落在了第 9 课拦下的控制字符区间里。咱们的规则不认识颜色转义，所以它算一格，`next_glyph` 把它当成一个替换字符（就是显示成问号方块的那个 U+FFFD）返回，剩下的 `[31m` 当普通文本继续走。

请您打开 `CMakeLists.txt`，咱们在文件末尾只追加这三行：

```cmake
add_executable(text_test text_test.cpp)
target_link_libraries(text_test PRIVATE base)
add_test(NAME text.width COMMAND text_test)
```

## 跑一遍看结果

咱们在 `~/my-tui` 目录里依次执行：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/tui
```

最后一个命令的输出摘录如下，中间省略的空格补齐部分不影响对照：

```text
12345678|
A中B    | 4
é       | 1
🙂      | 2
·       | 1
❤️      | 2
```

## 把您屏幕上的实情记成表

上面的输出是笔者机器的实情，您那边未必一样，所以今天的动手部分是拿自己的终端核对。建一张三列的表，咱们一列写字符，一列写函数算的宽度，一列写您眼睛看到的宽度，再备注一行您用的终端和字体。您对着标尺一格一格数，数完就跟行尾的数字比。要是您数出来的对不上，您别急着改函数，回头看看这是不是显示差异就知道了，字体里缺字形其实是常见原因，函数本身的判断没毛病。

## 试坏再改回

测试的价值得亲手试一次才知道。您把 `text_test.cpp` 里 `{"\U0001f642", 2}` 的 `2` 改成 `1`，您重新构建一遍，接着您跑一遍 `ctest --test-dir build --output-on-failure`，`text.width` 的结果就会被标成 Failed。ctest 只告诉您整条测试没过，不会把没对上的那一组指认出来，答案得您回到 `text_test.cpp` 里自己对着找。您看明白以后把 `2` 改回去，您同样重新构建一遍再跑，确认两个测试都回到了通过的状态。哪天咱们要扩展支持范围，比如认更多的组合符号段，其实就是照这个路子，咱们加一组期望值，让测试带着咱们走。

下一课咱们问[数字变长了，怎么让单位留在原位？](11-alignment.md)。数字一多的话，对齐就难了，因为单位会跟着数字的位置挤来挤去。咱们还是用今天的测量办法，在同一状态栏上排出顶左、顶右、中间留白的三版对照，拿您一格一格数出来的结果挑出读着最省力的版本。

## 参考资料

- [东亚宽度建议（UAX #11）](https://www.unicode.org/reports/tr11/)
- 本课源码：[`CMakeLists.txt`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/CMakeLists.txt)、[`examples/lesson10.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/examples/lesson10.cpp)、[`text_test.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch02-text/text_test.cpp)。
