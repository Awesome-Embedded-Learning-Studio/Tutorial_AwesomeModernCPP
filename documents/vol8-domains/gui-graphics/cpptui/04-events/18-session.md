---
title: "退出程序后，谁来恢复终端？"
chapter: 4
order: 18
description: "CppTUI 第 18 课：把终端会话装进对象，用 std::expected 报告打开结果，让析构函数负责恢复设置，提前返回、抛异常、移交对象都试一遍。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["不按回车，程序也能收到按键吗？"]
related: ["分三次读到一个“中”字"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 退出程序后，谁来恢复终端？

咱们在[上一课《不按回车，程序也能收到按键吗？》](17-input-mode.md)存下原设置、进了原始模式，也看清了一个软肋：恢复那几行只写在 `main` 的正常路径上，程序半路出了事就执行不到这里，终端就留在了原始模式里，您敲什么屏幕都不显示。所以这一课笔者陪您用 C++ 的老办法把标题里的问题答掉：咱们把进原始模式和还回去这两件事装进同一个会话对象，对象活着的时候终端就停在原始模式，对象一没了设置就自动回去。这招在 C++ 里有个正式的名字叫 RAII，其实说成白话就是资源在哪一步拿到，咱们就把它和收尾绑在同一个对象上，对象离开作用域的时候收尾就跟着执行了，程序不管是走完、提前返回还是抛了异常都一样。

## 为什么需要这个抽象

上一课的写法还有两处不顺手。一处是 `tcgetattr` 失败时咱们拿返回值和错误信息混在一起报，调用的人得自己去分辨哪次成功哪次失败。咱们用 `std::expected` 表示这两种结果：返回值要么装着成功的结果，要么装着失败的原因，所以两条路都摆在明处，调用的人拿 `if (!opened)` 一判就分清了。另一处其实是会话该只有一份，不然两份会话各自保存了设置又互相覆盖，终端就乱了，所以复制咱们直接在代码里堵死，咱们把拷贝构造和拷贝赋值都写成 `= delete`，您要是想拷一份会话，编译器当场就把您拦下来，移交的活儿就交给 `std::unique_ptr`，它天生就是独占的，咱们用 `std::move` 一交出去，旧指针那头立刻就空了。

## 新增 terminal/session.hpp

这一课咱们继续在 `~/my-tui` 里动手。`wave.hpp` 咱们不动，CMake 目标咱们也留着，既有的两个测试（第 7 课的 `status_test` 与第 10 课的 `text_test`）同样原样留着。上一课咱们只换了 `main.cpp`，这一课咱们接着换它，主程序目标还是原来的 `tui`。头文件要放进新的子目录，所以咱们建一个：

```bash
mkdir -p terminal
```

`terminal/session.hpp` 的全文咱们直接看：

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

咱们逐段看。构造函数被咱们收成了私有，外面的代码拿不到 `new Session` 的直接入口，所以只能走 `open()`，对象怎么造出来的咱们就管住了。咱们把会话装进 `unique_ptr` 之后再验环境：标准输出不是终端的时候、原设置读失败的时候、原始模式改不进去的时候、切换序列写不出去的时候，任何一种出现咱们就 `return std::unexpected(...)`，带上人话的原因，`unique_ptr` 顺手把半成品销毁了，此刻的 `active_` 还是 false，所以析构函数开头一看就直接退出，不会拿一份没保存过的设置去乱还。都成了咱们才置 `active_`、返回指针。那三串 `\x1b[?` 开头的是终端控制序列，`?1049h` 进的是备用屏、`?25l` 藏的是光标、`?7l` 关的是自动折行，字母 `h` 表示的是开、`l` 表示的是关。有一件事咱们得说清：这些常用切换只管发开关指令，它们既不查询、也不替咱们保存终端之前停在哪个状态，所以析构时咱们直接发关闭序列（`?1049l` 回主屏、`?25h` 显示光标、`?7h` 恢复折行，外加 `\x1b[0m` 把属性清了），这跟 `termios` 存整套再还回去的路子不同。析构最后那个 `while` 是信号把 `tcsetattr` 打断时的重试，`EINTR` 的意思是系统调用半路被打断了，咱们重交一次就好。

## 替换 main.cpp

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

`main` 自己挂了 `try`，这样的写法叫函数 try 块，异常在函数体末尾就被咱们就地接住了。带参数跑就等于咱们用 `throw` 模拟中途退出，不管咱们从哪个 `return` 离开、还是从异常里穿出去，`owner` 这样的局部对象都会销毁，析构把设置还了回去。您运行 `./build/tui throw` 就能亲眼看见这层兜底。

## 实测

咱们在 `~/my-tui` 目录下构建：

```bash
cmake -S . -B build
```

```bash
cmake --build build --parallel 2
```

构建起来咱们能看到三个目标依次编译链接，咱们摘两行看看：

```text
[ 16%] Building CXX object CMakeFiles/tui.dir/main.cpp.o
[100%] Built target text_test
```

接着咱们跑测试：

```bash
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

实测咱们分三路走。第一路咱们直接跑 `./build/tui`，程序正常退出之后屏幕就回到主屏了，进备用屏的三串序列和退出时的四串序列都会发到屏幕上，您可以抓下输出数一数字节数，再和 `stty -a` 的输出对一对照，原设置应该已经还回去了。第二路咱们接着跑 `./build/tui throw`，异常从 `main` 穿出去了，而外层把它接住了，对应的退出码是 2，屏幕上打出的是 `模拟中途退出`，退出去的序列照样出现，所以析构在异常路径上也没缺席。第三路咱们重定向标准输入跑，笔者这边打出的是 `需要交互终端`，对应的退出码是 1，走的正是 `std::expected` 的失败路。旧的两个测试照旧通过。

::: warning 析构有边界
析构的边界咱们得认清：它只管对象正常销毁的场合。进程要是被 `kill -9` 这类 SIGKILL 打死了，系统不会替程序运行 C++ 的析构函数，所以程序进了备用屏之后、正常析构还原之前，终端停在什么状态咱们就保证不了了，您的屏幕可能还留在备用屏，原始模式的设置也可能没还，`stty sane` 依旧是您的救援命令，实在不行咱们就开个新窗口。
:::

## 动手试一把

三个场景您都可以亲手推一遍。提前返回是最好验的，您把参数删掉重跑就行。抛异常的路咱们刚走过。移交值得单练：您在 `main` 里再写一个空函数，参数收的是 `std::unique_ptr<tui::Session>`，咱们把 `owner` 用 `std::move` 递进去，函数返回的时候这个指针销毁了，它管的会话也跟着断掉，您在屏幕上能看见备用屏退出。您要是试着不写 `std::move` 直接传，编译器会把咱们拦下来，独占所有权的意思就在这一拦上。

## 本课小结与下一步

本课咱们把会话装进对象，`std::expected` 负责报告打开的结果，`unique_ptr` 负责的是独占和移交，析构函数在提前返回、抛异常、移交三种离开路径上都把设置还了回去，析构和备用屏切换各自的边界咱们也认清了。不过现在的程序只会进屏退屏，还接不住一个中文按键：方向键和汉字都是好几个字节的序列，得拼起来才算一个完整的键。下一课咱们就写解码器，把 `E4 B8 AD` 攒齐了，就能交给您一个“中”字了。

本课源码：[`examples/lesson18.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/examples/lesson18.cpp)、[`terminal/session.hpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/terminal/session.hpp)。

## 参考

- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [Xterm control sequences](https://invisible-island.net/xterm/ctlseqs/ctlseqs.html)
- [std::expected — cppreference](https://en.cppreference.com/w/cpp/utility/expected.html)
