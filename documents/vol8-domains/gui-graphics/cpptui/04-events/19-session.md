---
title: "19 · 退出程序后，谁来恢复终端？"
chapter: 4
order: 19
description: "终端已经关了回显，切换屏幕却失败了，该由谁恢复？从这条出错路径写一个 C++23 终端会话，再用异常和重定向检查它。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["18 · 不按回车，程序也能收到按键吗？"]
related: ["20 · 分三次读到一个“中”字"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 19 · 退出程序后，谁来恢复终端？

您用过终端里的全屏编辑器吗？刚才编译的那一大串输出，编辑器一打开就不见了。等您看完文件退出来，连上回敲的命令都还在。它怎么知道我原来写了什么？难不成趁我没注意，把屏幕上的字偷偷读了一遍？

在支持备用屏的终端里，有个省事得多的办法。请终端换一块地方给编辑器画，原来的主屏留着，退出时再切回来。咱们也借一块来用，这样画波形时就不用把编译信息全擦掉了。

不过，切回主屏，刚才关掉的键盘回显就跟着回来了吗？您再翻一翻[读一个字节的小程序](./18-input-mode.md)，回显归 Linux 终端驱动的 `termios` 设置管。就算屏幕看上去一切正常，您敲下去的字也可能一个都看不见。

## 只改成了一半，算打开成功了吗

假如 `tcsetattr` 已经成功，写备用屏指令时却出了错，程序当然不能若无其事地往下画。可要是此时 `return 1`，谁去把键盘还给您？笔者可不想以后每添一个提前返回的地方，都得回头翻一遍前面改过哪些设置。

正好借这件事用一回 C++ 的 [RAII](https://en.cppreference.com/w/cpp/language/raii.html)。您大概见过拿它管文件和内存。这里交给对象管的是一段时间内对终端做的改动，咱们叫它一次会话 `Session`。对象里存一份原设置，一旦改动生效就记下来。以后谁销毁这个对象，谁就会执行析构函数里的恢复操作。

在 `~/my-tui` 里给终端相关的代码建个目录。`wave.hpp`、原来的测试和 CMake 目标都留着。

```bash
mkdir -p terminal
```

新建 `terminal/session.hpp`。读到 `active_ = true` 时请您停一下，看看这行往下挪两行会怎样。

```cpp
#pragma once
#include <cerrno>
#include <expected>
#include <iostream>
#include <memory>
#include <termios.h>
#include <unistd.h>

namespace tui {
class Session {
    termios saved_{};
    bool active_ = false;
    Session() = default;

public:
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    static std::expected<std::unique_ptr<Session>, const char*> open() {
        std::unique_ptr<Session> owner(new Session);
        if (!isatty(1) || tcgetattr(0, &owner->saved_) != 0) return std::unexpected("需要交互终端");
        auto raw = owner->saved_;
        cfmakeraw(&raw);
        if (tcsetattr(0, TCSANOW, &raw) != 0) return std::unexpected("无法改变终端模式");
        owner->active_ = true;
        std::cout << "\x1b[?1049h\x1b[?25l\x1b[?7l" << std::flush;
        if (!std::cout) return std::unexpected("无法写入终端");
        return owner;
    }

    ~Session() {
        if (!active_) return;
        std::cout << "\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l" << std::flush;
        while (tcsetattr(0, TCSANOW, &saved_) != 0 && errno == EINTR) {
        }
    }
};
}  // namespace tui
```

先沿着失败的地方往回找。`isatty(1)` 查的是标准输出，`tcgetattr(0, ...)` 读的是标准输入。要是输出接了个普通文件，连原始模式都不用试。读不到原设置，或是设置原始模式失败，也还没走到 `active_ = true`。局部的 `owner` 离开函数时销毁会话，析构函数看见 `active_` 为假就返回了。

再往下走两行，`std::cout` 写失败，`open()` 同样要报告错误。区别是这一回 `active_` 已经为真，析构函数还会尝试把 `saved_` 写回去。要是等屏幕也切好了才把 `active_` 置为真，这条出错路径就没人管了。`tcsetattr` 若被信号打断，`errno` 是 `EINTR`，循环会再试。别的恢复错误，这版析构函数没再上报。

## 一份能原样还回去，另一份只能尽量还

您看 `saved_` 里有哪一位记录光标原来藏没藏起来？没有。备用屏、光标和自动折行靠的是写给终端模拟器的 [xterm 控制序列](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)。开头的 `?1049h` 切到备用屏，`?25l` 隐藏光标，`?7l` 关闭自动折行，免得写到最右一格后继续把下一行挤乱。

退出时先复位显示属性，再用 `?7h` 打开折行，`?25h` 显示光标，`?1049l` 回到主屏。这些都是往常用状态设，程序没去查询您原来是否关闭了折行。如果输出本身就写不出去，那几串恢复指令也未必能送到。相比之下，输入那边确实保存了一份完整的 `termios`。

## 现在该由谁销毁会话

`Session` 把构造函数放在私有部分，让外面通过 `open()` 来拿会话。返回类型长了点，外层的 [C++23 `std::expected`](https://en.cppreference.com/w/cpp/utility/expected.html) 让调用者能拿到成功的结果，或者读到一条失败原因。里面的 [`std::unique_ptr`](https://en.cppreference.com/w/cpp/memory/unique_ptr/unique_ptr.html)（C++11 起）回答另一个问题，成功以后，到底由谁销毁这份会话？

咱们试着把它从 `opened` 里移交给 `owner`。把 `main.cpp` 换成下面这段：

```cpp
#include "terminal/session.hpp"
#include <stdexcept>
#include <utility>

int main(int argc, char**) try {
    auto opened = tui::Session::open();
    if (!opened) {
        std::cerr << opened.error() << '\n';
        return 1;
    }
    auto owner = std::move(*opened);
    if (argc > 1) throw std::runtime_error("模拟中途退出");
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 2;
}
```

`if (!opened)` 走的是失败那边。成功时 `std::move(*opened)` 让新的独占指针接管会话，原来的指针空了。这里移交的是指针，并没有把 `Session` 复制一份。`Session` 自己也删去了复制构造和复制赋值，免得两个对象拿着同一份旧设置先后去还。至于您另调一次 `open()`，这段代码可没禁止，请别把两次会话交错着用。

`main` 后面紧跟一个 `try`，这种写法叫函数 try 块。只要多给一个参数，`throw` 就会让程序跳到下面的 `catch`。在进入这个处理异常的地方之前，函数体里的局部对象要先销毁。于是「模拟中途退出」这句话有机会印在刚切回来的主屏上。

## 把前后的终端设置拿来对一对

回到 `~/my-tui` 编译。这里用到了 C++23 的标准库，若找不到 `<expected>`，请先核对[实验环境](../index.md#实验环境)。

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

<details>
<summary>编译会话程序和运行旧测试的记录节选</summary>

```text
[ 16%] Building CXX object CMakeFiles/tui.dir/main.cpp.o
[100%] Built target text_test
```

```text
100% tests passed out of 2
```

</details>

下面几条命令请在同一个终端窗口里敲。`stty -a` 可以让您逐项读设置，笔者这回用 `stty -g` 把设置记成方便比较的一串值。

```bash
before=$(stty -g)
./build/tui
echo $?
test "$before" = "$(stty -g)" && echo 'termios ok'
./build/tui throw
echo $?
test "$before" = "$(stty -g)" && echo 'termios ok'
./build/tui </dev/null
echo $?
```

头一回成功后立刻 `return 0`，屏幕切得快，您可能什么都没看见。笔者把第二回单独跑了一次。看见那个 `2` 了吧？异常确实发生了，接下来比较前后的终端设置，结果却是 `termios ok`。

![运行 throw 分支后打印模拟中途退出，退出码是 2，比较两次 stty -g 的结果相同](../images/terminal/restore.png)

末尾一次标准输入接了 `/dev/null`，程序报 `需要交互终端`，退出码 1，连切屏的机会也没有。

::: warning 析构函数得有机会执行
这里的异常有 `catch` 接着。进程如果直接收到 `SIGKILL`，系统不会为它运行 C++ 析构函数。遇到键盘不回显时可以参照[上回的恢复办法](./18-input-mode.md)，`stty sane` 只管终端驱动设置，不能替您切回主屏。试验最好单独开个窗口。
:::

还有个办法能看清谁在收尾。请在 `main` 前面写一个空函数 `void finish(std::unique_ptr<tui::Session>) {}`，在拿到 `owner` 后加一句 `finish(std::move(owner));`，紧接着再打印一行字。还没等 `main` 结束，接走会话的参数就已经销毁了，您这行字会写到哪儿？去掉 `std::move` 直接传 `owner`，还可以看看编译器对复制独占指针的意见。试完撤掉这两处改动。

您可以对照 [`examples/lesson18.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/examples/lesson18.cpp) 和 [`terminal/session.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/terminal/session.hpp)。接下来总算能把注意力放回键盘上了。输入法送来一个「中」，程序却[只读到了 `E4`](./20-decoder.md)，剩下的字节等不等？

## 参考

- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [Xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)
- [std::expected — cppreference](https://en.cppreference.com/w/cpp/utility/expected.html)
