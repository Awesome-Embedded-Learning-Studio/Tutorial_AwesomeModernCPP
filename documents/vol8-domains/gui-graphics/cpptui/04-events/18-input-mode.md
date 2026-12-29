---
title: "18 · 不按回车，程序也能收到按键吗？"
chapter: 4
order: 18
description: "在 Linux 终端里敲一次 A，再试一次 Ctrl+C。用一个只等三秒的程序区分屏幕回显、按行读取和信号处理。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["17 · 在终端画出四路模拟波形"]
related: ["19 · 退出程序后，谁来恢复终端？"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 18 · 不按回车，程序也能收到按键吗？

请您另开一个 Linux 终端，输入 `cat`，敲回车。等它运行起来，打一个大写的 `A`，手先别往回车键上放。

看见 `A` 了吧？现在敲回车。诶，怎么又来一个 `A`？

在常见的终端设置下，第一个 `A` 是 Linux 的终端驱动替您显示的，这叫**回显**。它一面把字回显出来，一面还替您攒着这一行。您大可以按退格把 `A` 删掉，再敲个 `B`。等到回车结束这一行，`cat` 才读到您改好的内容，原样写出来。这才有了第二行。试完请在空行起头按 `Ctrl+D` 结束 `cat`。

写[逻辑分析仪](../03-canvas/17-signals.md)就有点别扭了。您按空格是想开关一路信号，哪儿需要再按回车确认一次？何况画面刚画好，终端自己又往光标底下写个空格，渲染器保存的上一帧岂不也不准了。

## 让程序等您三秒

怎么知道字节到了程序手上？让它把刚读到的字节当成数字打出来。哪怕回显还开着，您也分得清 `A` 和 `65`。

先在刚才那个独立窗口里敲 `tty`，记下它显示的终端设备名。再回到 `~/my-tui`，留下 `wave.hpp` 和原来的 CMake 配置，把 `main.cpp` 换成下面这个只读一次的程序。测试时请一次只按一个键。

::: warning 万一敲字看不见了
下面的程序会暂时关掉回显。正常情况下，什么也不按，等三秒左右它就会自己恢复。若程序意外中止，已经回到 shell 却看不见输入，可以在原窗口输入 `stty sane`，用 `Ctrl+J` 送出。如果要从另一个窗口恢复，请在 Linux 下用 `stty -F` 指明刚才 `tty` 显示的设备名，再接 `sane`。直接在新窗口执行 `stty sane` 改的是新窗口自己的设置。`sane` 只恢复一组常用设置，不能找回您的所有自定义选项。
:::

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

您找一找，终端是从哪一行开始变的？容易误会的是 `cfmakeraw(&raw)`。它只在程序手里那份副本上改，直到 `tcsetattr` 把副本交回去才生效。`TCSANOW` 的意思是现在就改。原件由 `tcgetattr` 从描述符 0（标准输入）读出来，留在 `saved` 里，等读完字节再写回去。

Linux 的 [termios 手册](https://man7.org/linux/man-pages/man3/termios.3.html)把平时攒一行再交给程序的办法叫规范模式（canonical mode）。`cfmakeraw` 准备的是原始模式，除了关掉按行读取和回显，还会改变特殊字符处理、输出处理等设置。笔者把提示放在切换之前，并用 [`std::flush`](https://en.cppreference.com/w/cpp/io/manip/flush.html) 刷新标准输出，免得程序已经开始计时，提示还在输出缓冲里。这个刷新动作管不到键盘输入。

真正等您的是 [poll](https://man7.org/linux/man-pages/man2/poll.2.html)。`POLLIN` 表示关心有没有可读的输入，3000 是请求等待的毫秒数。`poll` 不会替您读走字节，后面 `read` 的最后一个参数 1 才规定了一次最多取一个字节。这里做了个简化，`poll` 返回正数就尝试读取，只有读到一个字节才令 `got` 成立。超时、等待失败或读不到数据都会走到同一句「没有读到字节」，还不能靠它诊断具体错误。

## Ctrl+C 也能读成一个数？

在 `~/my-tui` 里构建：

```bash
cmake -S . -B build
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

<details>
<summary>构建结果与原来的两项测试，它们还用不着改终端设置</summary>

```text
[ 50%] Linking CXX executable tui
[100%] Built target text_test
```

```text
100% tests passed out of 2
```

</details>

现在运行 `./build/tui`，看见提示再按大写的 `A`，这回别敲回车。找找下面的窗口，您能找到自己刚才敲的那个字母吗？

![终端提示按一个键，下一行直接出现 byte=65，没有回显字母 A](../images/terminal/raw-key.png)

下面是用伪终端（让另一个程序代替人输入字节的终端接口）分别回放的结果，每一行都要重新启动一次程序。

| 看到提示以后 | 程序打印的结果 |
| --- | --- |
| 按大写的 A | `byte=65` |
| 按 Ctrl+C | `byte=3` |
| 什么也不按 | `没有读到字节` |

平时您按 `Ctrl+C`，常见设置下 3 这个字节恰好是终端指定的中断字符。`ISIG` 开着，终端驱动会给前台进程组发 `SIGINT`，默认处理会终止进程。现在关掉了 `ISIG`，这个字节反倒交给了程序。等写自己的界面，想让 `Ctrl+C` 退出，就得有人认得这个 3。

再运行 `./build/tui </dev/null`，这回标准输入接的是设备文件，程序读不到终端属性，打印 `需要交互终端`，退出码 1。这里检查的是**输入**，只把标准输出重定向到文件可走不到这个分支。

## 让 A 露面，但别让程序等回车

既然回显和按行读取各有自己的开关，能不能让 `A` 和 `byte=65` 都出来，还不用敲回车？请在原来通常开启回显的终端里，把 `cfmakeraw(&raw);` 暂时换成下面几行，保留取副本和恢复原设置的代码。

```cpp
    raw.c_lflag &= ~ICANON;
    raw.c_cc[VMIN] = 1;
    raw.c_cc[VTIME] = 0;
```

用 `cmake --build build --parallel 2` 重新构建，再运行 `./build/tui`。`ICANON` 关了，非规范读取只要求一个字节，`read` 自己不设定时器。`ECHO` 还开着，您按一下 `A`，回显的字和程序打印的数字可能就挨到一起了。再加一句 `raw.c_lflag &= ~ECHO;` 试试。要观察信号生成，可以接着加 `raw.c_lflag &= ~ISIG;`，重新构建后再按 `Ctrl+C`。请别在 `ISIG` 还开着时拿这个程序试中断，它可能来不及恢复原设置。

试完把 `cfmakeraw` 那行放回去，和 [`examples/lesson17.cpp`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch04-events/examples/lesson17.cpp) 对照。方向键先缓一缓，这个程序只拿一个字节，余下的可能留给 shell。笔者现在更担心另一件事：如果在 `read` 后面添一句出错就 `return`，[谁还能走到恢复设置的那一行](./19-session.md)？

## 参考

- [termios(3) — Linux man page](https://man7.org/linux/man-pages/man3/termios.3.html)
- [poll(2) — Linux man page](https://man7.org/linux/man-pages/man2/poll.2.html)
