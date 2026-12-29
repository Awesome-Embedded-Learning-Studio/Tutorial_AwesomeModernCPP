---
title: "07 · 给状态行写一个会失败的测试"
chapter: 1
order: 7
description: "把通道数的两个参数换个位置，让 CTest 报一次错。改回去以后测试通过了，为什么两行勾选框还没对齐？"
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["06 · 不用颜色，怎么让标题和读数一眼分开？"]
related: ["08 · 把一个“雪”字读成一个码点"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 07 · 给状态行写一个会失败的测试

```text
通道  4/3
SCK   [x]
```

请拿[上回的方格纸](./06-monochrome.md)比一下。读数从第七格开始，`4` 和 `[` 也对上了。您要是只负责排版，到这里就可以交差了。

可照这行字的说法，这台仪器一共只有三路，笔者居然打开了四路。

[写第一行通道状态](./02-first-line.md)时，咱们就试过把两个数交换位置。这么小的程序，您大概看一眼就能发现写反了。等哪天屏幕上有几十个读数，每改一行代码都要挨个检查一遍，笔者可没把握每一回都能看出来。干脆趁着还只有一行，把您刚才检查的东西写给电脑看。

## 从画面里挑出能单独检查的那几个字

今天让程序模拟一台四路的仪器，开三路。笔者想把这个条件直接写成 `status(3, 4)`，它负责拼出状态行，至于这行字摆在哪儿、用什么颜色，暂时都不管。

请在 `~/my-tui` 里把 `main.cpp` 换成下面这份程序。顺便把上回手动给标签补的空格也交给程序来补。为了方便比较，同一个时钟信号的英文名字和中文名字咱们各写一遍。

```cpp
#include <iostream>
#include <string>

std::string status(int visible, int total) {
    return "通道  " + std::to_string(visible) + '/' + std::to_string(total);
}

int main() {
    std::cout << "\x1b[1;7m SPI \x1b[0m\n\n";
    std::cout << status(3, 4) << '\n';
    for (std::string label : {"SCK", "时钟"}) {
        label.resize(8, ' ');
        std::cout << label << "[x]\n";
    }
}
```

您看 `status`，它连 `std::cout` 都没碰。要是想知道它拼得对不对，原则上只要比较它交回来的字符串就够了。眼下 `main` 里只有一处调用，咱们索性连调用处也一起检查，直接让测试程序去找输出里的 `通道  3/4`，中间那两个空格也算上。

## 让 CTest 替您跑一遍程序

从这里开始会陆续多出几个可以单独运行的小程序。为了不用记住每个程序的编译命令，咱们请 CMake 来管这个工程，再用它配套的 CTest 运行测试。在 `main.cpp` 旁边新建 `CMakeLists.txt`：

```cmake
cmake_minimum_required(VERSION 3.20)
project(MyTui LANGUAGES CXX)
add_executable(tui main.cpp)
target_compile_features(tui PRIVATE cxx_std_23)
enable_testing()
add_test(NAME status.line COMMAND tui)
set_tests_properties(status.line PROPERTIES PASS_REGULAR_EXPRESSION "通道  3/4")
```

前四行定下了工程名 `MyTui`，要从 `main.cpp` 编出名为 `tui` 的程序，编译器至少得支持 C++23 模式。笔者把 CMake 的最低版本写成 3.20，因为[从这个版本起](https://cmake.org/cmake/help/latest/release/3.20.html)，咱们可以用 `cxx_std_23` 来表达这项要求。

`enable_testing()` 打开测试功能，[`add_test`](https://cmake.org/cmake/help/v3.20/command/add_test.html) 登记了一项叫 `status.line` 的测试。您找找这段配置里有没有哪个地方写了 `visible`，或者调用了 `status`？都没有。CTest 只知道要运行 `tui`，然后拿最后一行里的正则表达式去匹配输出。这里的表达式很简单，就找原样的那串文字。

回到工程根目录，下面几条命令以后还会经常用到：

```bash
cd ~/my-tui
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

`-S .` 让 CMake 在当前目录读配置，`-B build` 让它把生成的构建文件放到 `build` 目录。`--build build` 按这个目录里的配置构建程序，`--parallel 2` 让构建工具最多同时跑两个任务。CTest 也要到 `build` 里找测试，失败时才把程序输出一并列出来。报告里请您找这一行：

```text
100% tests passed out of 1
```

## 测试过了，咱们敢把两个参数交换一下吗

先别改测试。只改 `main.cpp` 里的一处调用，把 `status(3, 4)` 换成 `status(4, 3)`。您没有动工程配置，所以只要重新构建、运行测试就行：

```bash
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

下面是失败报告的节选，省略了终端样式和行尾的空格：

```text
1/1 Test #1: status.line ......................***Failed  Required regular expression not found. Regex=[通道  3/4
]  0.00 sec
 SPI

通道  4/3
SCK     [x]
时钟  [x]

0% tests passed, 1 tests failed out of 1

The following tests FAILED:
	  1 - status.line (Failed)
```

`Regex=` 后面写的是 CTest 要找的文字。再往下几行看，标题好好的，通道数却成了 `4/3`。既然给错了参数它能发现，咱们就把调用改回 `status(3, 4)`，再跑一次刚才的两条命令，确认测试重新通过。

::: warning 这一项测试究竟查了多少东西？
[`PASS_REGULAR_EXPRESSION`](https://cmake.org/cmake/help/latest/prop_test/PASS_REGULAR_EXPRESSION.html) 在输出中找匹配，通常的进程退出码不参与这项判定。哪怕您把正确的 `通道  3/4` 打在一条调试消息里，真正显示给用户的状态行写成了 `4/3`，这个条件也可能满足。等主程序不再需要打印状态行，咱们就把它移到单独的小程序里检查。
:::

## 刚才那份失败报告里，还有一处没改好

现在请运行刚编出来的程序。留意一下路径，`./tui` 还是以前您手动编译的那一份，CMake 在这里用的是 `./build/tui`。

```bash
./build/tui
```

![终端里的通道数已经是 3/4，但「时钟」右侧的勾选框比 SCK 旁的勾选框靠左两列](../images/terminal/byte-padding.png)

咦，第二个 `[` 怎么往左跑了两格？回去翻翻刚才的失败报告，里面两个 `[x]` 也没排齐。刚才测试没过，您修好了 `4/3`，现在测试通过了，这两个括号却从头到尾都歪着。

把程序的输出交给 `od`，检查那两个 `resize(8, ' ')` 的结果：

```bash
./build/tui | od -An -tx1
```

```text
 1b 5b 31 3b 37 6d 20 53 50 49 20 1b 5b 30 6d 0a
 0a e9 80 9a e9 81 93 20 20 33 2f 34 0a 53 43 4b
 20 20 20 20 20 5b 78 5d 0a e6 97 b6 e9 92 9f 20
 20 5b 78 5d 0a
```

`53 43 4b` 是 `SCK`，数到第一个左方括号 `5b` 以前，还有五个 `20`。下一行的标签从 `e6` 开始，“时”用了 `e6 97 b6`，“钟”用了 `e9 92 9f`，到第二个 `5b` 以前只剩两个 `20` 了。合起来居然都是八个字节。

C++23 的 [`std::string::resize`](https://en.cppreference.com/w/cpp/string/basic_string/resize.html) 调整的是 `char` 元素的个数。在咱们用的 UTF-8 环境里，这里刚好就是字节数。`SCK` 加上五个空格，正好占八格。“时钟”两个汉字按每字两格算，加上两个空格只占六格。少的那两格找着了。

您可能想把八改成十试试。两行各添两个空格，原本的差距还在。再说了，要是名字长过八个字节，`resize` 还会把多的部分去掉，截在一个汉字的编码中间怎么办？咱们得先知道[一个字到底在哪个字节结束](../02-text/08-utf8.md)。

对照工程里有这份 [main.cpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch01-terminal/main.cpp) 和 [CMakeLists.txt](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch01-terminal/CMakeLists.txt)。后者还收录了前面用过的几个小程序，您在自己的目录里写到 `set_tests_properties` 那一行就够了。
