---
title: "不按回车，程序也能收到按键吗？"
chapter: 4
order: 17
description: "CppTUI 第 17 课：用 tcgetattr 存下终端设置，cfmakeraw 进原始模式，poll 等三秒收按键字节，按时把设置还回去。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["在终端画出四路模拟波形"]
related: ["退出程序后，谁来恢复终端？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 不按回车，程序也能收到按键吗？

[上一课](../03-canvas/16-signals.md)咱们把四路模拟波形按通道循序画上了画布，画面是能看了，可它只是挂在墙上的一幅画，您敲了键盘，程序其实还没在听。这一课笔者陪您把标题里那个问题当面验一遍：答案是能收到，代价是把终端默认开着的几个设置关掉。所以咱们要在独立的终端里把当前设置整套存起来，改成原始模式后读一个字节就完事了，而读完就把设置还回去。

## 为什么平时要等回车

咱们平时在终端敲字，字符其实早就到了内核手里，是内核替程序攒着的。咱们要动的其实有三个开关：行模式、回显、信号生成。行模式开着的时候，您敲的字符会被内核攒到一整行，敲了回车，程序才收得到攒下的这一行，上一课那个程序感觉按了没反应，原因其实就在这。回显开着的时候，内核把您敲的字符画回屏幕，屏幕上是有字了，程序自己倒是没打一个字。信号生成开着的时候，您按 Ctrl+C，内核就把它翻译成 SIGINT 直接把进程带走了，程序其实根本收不到这个键。三个开关其实互不隶属，您改一个，也不影响另外的两个。

管这些开关的接口叫 termios，笔者带您把要用的几个函数过一遍。咱们用 `tcgetattr` 把当前设置整套读进一个 termios 结构体，再用 `tcsetattr` 把改好的那套写回去，咱们读写都对着描述符 0，也就是咱们说的标准输入。`cfmakeraw` 在读出来的副本上一次关掉行模式、回显、信号生成这些开关，终端就进了所谓的原始模式，字节来了就交一个。`TCSANOW` 告诉 `tcsetattr` 改了立刻生效。

## 替换 main.cpp

这一课的实验独立成篇。`~/my-tui` 里的 `wave.hpp` 和既有 CMake 目标咱们都留着不动，主程序目标还是咱们一直用的 `tui`，您只把 `main.cpp` 的全部内容换成下面这版：

```cpp
#include <iostream>
#include <poll.h>
#include <termios.h>
#include <unistd.h>

int main() {
    termios saved{};
    if (tcgetattr(0, &saved) != 0) {
        std::cerr << "需要交互终端\n";
        return 1;
    }
    auto raw = saved;
    cfmakeraw(&raw);
    std::cout << "按一个键，或等三秒。\n" << std::flush;
    if (tcsetattr(0, TCSANOW, &raw) != 0) return 1;
    pollfd input{0, POLLIN, 0};
    unsigned char byte{};
    const bool got = poll(&input, 1, 3000) > 0 && read(0, &byte, 1) == 1;
    if (tcsetattr(0, TCSANOW, &saved) != 0) return 1;
    if (got) std::cout << "byte=" << static_cast<int>(byte) << '\n';
    else std::cout << "没有读到字节\n";
}
```

咱们把这段一个个看过去。`saved` 存的是原设置，要是咱们发现 `tcgetattr` 读不到，就说明标准输入其实不是交互终端，咱们直接报错退出。`raw` 是 `saved` 的副本，`cfmakeraw` 只在咱们自己的副本上动手，原件咱们留着，还回去的时候才有的还。提示那行之所以带着 `std::flush`，是因为原始模式下内核不替咱们攒行了，咱们写在缓冲区里的提示要是出不去，就一直在里面见不到光了。`poll` 咱们让它在标准输入上等 POLLIN 事件，咱们最多等 3000 毫秒，等到了 `read` 就取一个字节，没等到就算超时了。咱们把恢复设置那行放在读字节之后、打印结果之前，所以无论读没读到，原设置都回去了。

## 实测

咱们在 `~/my-tui` 目录下依次构建：

```bash
cmake -S . -B build
```

```bash
cmake --build build --parallel 2
```

三个目标咱们这里会依次编译链接，其余的省略：

```text
[ 50%] Linking CXX executable tui
[100%] Built target text_test
```

接着咱们跑测试：

```bash
ctest --test-dir build --output-on-failure
```

```text
100% tests passed out of 2
```

两个旧测试照旧通过了，说明 `wave.hpp` 没被咱们碰坏。笔者运行 `./build/tui`，在伪终端里回放了一个 A 键，程序打出了 `byte=65`，那是字母 A 的 ASCII 码，这个字节没等回车就到了。笔者再回放 Ctrl+C，程序打出了 `byte=3`。您按下的 Ctrl+C 本来就是控制字符 ETX，信号生成的开关一关，它就退回成一个普通的字节。您什么都不敲，三秒后程序打出了 `没有读到字节`。笔者另开一个窗口验过，超时之后咱们在原终端照常敲命令，说明设置确实还回去了。笔者换成重定向跑，程序打出了 `需要交互终端`，退出的码是 1，因为标准输入其实根本不是终端，`tcgetattr` 第一步就自己失败了。这些实测都是笔者在 WSL2 里的 Arch Linux 上做的，编译器的版本是 GCC 16.2.1，C++ 标准用的是 C++23，按键走的是 Linux 伪终端回放。Windows Terminal 那边笔者没验过，不过命令本身是一样的。

::: warning 恢复只护住正常路径
恢复设置那行只有 `main` 顺顺当当地走到才会执行。程序要是半路崩溃、被 kill 掉了，终端就留在了原始模式里，您敲什么屏幕都不显示，回车也不攒行了。救援的办法是另开一个终端窗口，您对着出事的终端跑 `stty sane`，它只改出事的终端，别去动 shell 的全局配置。笔者还要把一件事说在明处：本课的 `read` 只取一个字节，只测单字节的按键，您按方向键和功能键，一下连发出来的字节就有好几个，得等后面的课。咱们非交互运行时到不了原始模式，用重定向或管道跑都会报错退出了。
:::

## 动手试一把

咱们前面在“为什么平时要等回车”一节说过的行模式、回显、信号生成，您可以在副本上逐个验。把 `cfmakeraw` 那行换成手动的改位写法：行模式的开关是 `c_lflag` 里的 `ICANON`，回显的开关是 `ECHO`，信号生成的开关是 `ISIG`。比如您只关行模式留着回显，敲下去的字符屏幕该照样显示，程序却要等回车才收得到您敲的字符，两件事从此就各归各了。您每验完一个就把原设置写回去，您再验下一个，三个开关都摸过了，输入何时送达、屏幕显不显示、Ctrl+C 归谁管的答案，就是您自己数出来的了。

## 本课小结与下一步

本课咱们存下终端原设置，用 `cfmakeraw` 进了原始模式，`poll` 等三秒收了一个字节，正常路径上把设置还了回去，行模式、回显和信号生成是三个独立的开关也分别认过了。可恢复只写在 `main` 的正常路径上，崩一下就没了，下一课要解决的就是这个：用 C++23 的 `std::expected` 报告打开终端的结果，让会话对象在析构的时候恢复设置，提前返回、抛出异常、移交对象咱们都试一遍。

本课的增量源码笔者放在这里，您想对照可以打开，完整工程还是咱们在 `~/my-tui` 里按课演进的：

[第 17 课源码目录（笔者按课写的增量）](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/17)

## 参考

- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [poll(2) — Linux man page](https://man7.org/linux/man-pages/man2/poll.2.html)
