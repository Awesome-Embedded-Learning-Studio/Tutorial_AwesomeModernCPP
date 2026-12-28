---
title: "让不同系统把按键交给同一份界面代码"
chapter: 9
order: 50
description: "CppTUI 第 50 课：在 ~/my-tui 里新增 terminal/keys.hpp，把 Linux 的转义序列和 Windows 的虚拟键码收进同一个 Arrow 接口"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["用伪终端检查退出后的屏幕和输入"]
related: ["把一次操作变成能反复运行的测试"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 让不同系统把按键交给同一份界面代码

[用伪终端检查退出后的屏幕和输入](49-restore.md)那一课，咱们用伪终端向您在第 48 课收窄后保下来的 Responsive 仪表盘发了 `Q` 和 `Ctrl+C`，两种退出方式下查过的终端字段都对上了，关闭 SGR 鼠标编码的 `?1006l`、显示光标的 `?25h`、离开备用屏幕的 `?1049l`，三条指令咱们都在输出里逐一找到了。这一课要说的是更根本的一件事：咱们的界面迟早要跑到别的系统上去，可按键在不同系统里的样子不一样。Linux 的终端里按一下下方向键，程序读到的是三个字节的转义序列 `\x1b[B`。到了 Windows 的控制台，同一个动作改成了读输入事件，拿到的是一个叫虚拟键码的整数，下方向键对应的码是 `0x28`。到处写 `if` 判断这是哪家的按键的话，画界面的代码就剩不下几行，判断倒占了大头，所以咱们把这个差异收进一个叫 `Arrow` 的小接口里，两条来源各自翻成 `Arrow` 了，而后再交给同一个选择函数去挪行号。工程还是咱们熟悉的 `~/my-tui`，咱们没有另开新工程，头文件就放进第 18 课建好的 `terminal` 目录里。

## 一个头文件，两种来源

咱们新增的文件叫 `terminal/keys.hpp`，跟第 18 课的 `session.hpp` 住在同一个 `terminal` 目录里，笔者把完整内容贴在下面：

```cpp
#pragma once
#include <string_view>

namespace tui {
enum class Arrow { up, down, other };

inline Arrow from_sequence(std::string_view s) {
    if (s == "\x1b[A") return Arrow::up;
    if (s == "\x1b[B") return Arrow::down;
    return Arrow::other;
}

inline Arrow from_virtual_key(unsigned key, bool pressed) {
    if (!pressed) return Arrow::other;
    if (key == 0x26) return Arrow::up;
    if (key == 0x28) return Arrow::down;
    return Arrow::other;
}

inline int select(int row, Arrow key) {
    if (key == Arrow::up) return (row + 3) % 4;
    if (key == Arrow::down) return (row + 1) % 4;
    return row;
}
}  // namespace tui
```

咱们逐个看。`Arrow` 这个枚举是两边约定的公共语言，界面代码从此只认它给出的上、下、其它三种结果，而不必关心按键从哪一路来。`from_sequence` 接的是 Linux 这一路：终端把方向键编码成转义序列发进来，咱们拿字符串一对比就认出来了。

`from_virtual_key` 接的是 Windows 那一路，它的键码表在微软的[虚拟键码文档](https://learn.microsoft.com/en-us/windows/win32/inputdev/virtual-key-codes)里，`0x26` 对应的是向上、`0x28` 对应的是向下，咱们课内只做这层对照。参数里的 `pressed` 表示键正被按下还是已经松开，咱们只认按下这一下，因为同一个键码按下和松开的时候各报一次事件，咱们不把松开挡掉的话，只按了一次方向键也会被算成两步。事件的读取方式微软在[控制台输入缓冲的文档](https://learn.microsoft.com/en-us/windows/console/reading-input-buffer-events)里讲得细，笔者就不在课内展开了。

`select` 管的是一个四行的列表，咱们从第 0 行数到第 3 行。您在第 0 行按一下上方向键，咱们把行号加 3 再对 4 取模，就绕到了末行（第 3 行）。您从第 3 行往下挪一步，行号加 1 再对 4 取模就回到了第 0 行。两条来源翻出来的都是 `Arrow`，所以 `select` 只认这个结果，不用管按键是从转义序列来的，还是从虚拟键码来的。

有读者可能问，真正的移植是不是就在这几十行了。不是的，这一课只做按键语义的适配，咱们原有的 Linux 程序原样待在工程里，课上也没有直接去调 Windows 的接口。要看两种系统各自怎么读取输入，您可以在第十站的 [终端适配目录](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/ch10-showcase/libs/terminal/src)里对照 `windows.cpp` 和 `posix.cpp`。

## 用测试确认两条路通向同一处

光写完了还不算数，咱们得证明转义序列和虚拟键码走完接口之后得到的是同一个结果。所以笔者另写了 `keys_test.cpp`，咱们把完整内容贴在这里：

```cpp
#include "terminal/keys.hpp"
#include <iostream>

int main() {
    int a = tui::select(0, tui::from_sequence("\x1b[B"));
    int b = tui::select(0, tui::from_virtual_key(0x28, true));
    b = tui::select(b, tui::from_virtual_key(0x28, false));
    if (a != 1 || b != a) return 1;
    if (tui::select(0, tui::from_sequence("\x1b[A")) != 3) return 1;
    if (tui::select(0, tui::from_virtual_key(0x26, true)) != 3) return 1;
    std::cout << "CSI B and VK_DOWN: row " << a << '\n';
}
```

变量 `a` 走的是 Linux 这一路，变量 `b` 走的是 Windows 那一路，两边的起点都是第 0 行。咱们各按一下下方向键，它们的行号就都该停在第 1 行。`b` 后头咱们给它再传一次松开事件，就是上面说的松开要被挡掉的设计，所以它不该改变行号。往上那对判断也是同样的道理，`0x26` 和 `\x1b[A` 难道不都该把第 0 行送到第 3 行吗？顺带把最后那句输出也翻一下：咱们在终端里看到的 CSI 是控制序列引入符，它是 ESC 加左方括号两个字节拼出来的，所以 `CSI B` 说的其实就是 `\x1b[B`，引入符后面又跟了一个 `B`。咱们把输入的方向捋一下，终端收到咱们按下的下方向键之后，就把 CSI B 发给了应用，应用把它解释成向下的选择，`select` 于是把行号改到了下一行，`VK_DOWN` 是微软文档给下方向键起的名称。

咱们把按键测试也交给 CMake 构建。请在自己工程的 `CMakeLists.txt` 末尾加上这两行：

```cmake
add_executable(keys_test keys_test.cpp)
target_link_libraries(keys_test PRIVATE base)
```

回到 `~/my-tui`，构建并运行测试：

```bash
cmake -S . -B build
cmake --build build --target keys_test
./build/keys_test
```

```text
CSI B and VK_DOWN: row 1
```

您看到 `row 1` 就说明两条来源算出的行号一致，接口把两边的差异挡在了外面，这一关算过了。万一咱们写的哪个判断没过，程序就会安静地返回 1，什么都不打印，咱们靠返回值来断言。

## 一个能试错又改回的小实验

想亲手看看松开检查的用处的话，咱们可以做个能改回来的实验。笔者把 `from_virtual_key` 里开头那句 `if (!pressed) return Arrow::other;` 临时删掉，然后咱们重新编译再跑。这一次屏幕上什么都不出，因为松开的 `0x28` 也被当成了按下，`b` 就从第 1 行又走到了第 2 行，跟 `a` 的结果对不上，程序于是就返回了 1。看完咱们把它原样补回去，咱们再编译一遍，输出就回到了 `row 1`。这么一来一回，您对按下与松开各报一次事件这件事就有手感了。

## 哪些验过，哪些还没

咱们在测试里把模拟的虚拟键码交给 `from_virtual_key`，没有调用 Win32 接口。这个测试能比较两条路径的按键含义，但没有验证原生控制台的输入。

## 本课源码

- [`keys_test.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/keys_test.cpp)、[`terminal/keys.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/terminal/keys.hpp)。
- [微软虚拟键码文档](https://learn.microsoft.com/en-us/windows/win32/inputdev/virtual-key-codes)
- [微软控制台输入缓冲文档](https://learn.microsoft.com/en-us/windows/console/reading-input-buffer-events)
