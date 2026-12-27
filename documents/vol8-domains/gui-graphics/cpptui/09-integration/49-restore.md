---
title: "用伪终端检查退出后的屏幕和输入"
chapter: 9
order: 49
description: "CppTUI 第 49 课：用伪终端给 Responsive 仪表盘发 Q 和 Ctrl+C，核对终端设置和退出序列都还原干净"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["仪表盘只剩三十列，保留什么？"]
related: ["让不同系统把按键交给同一份界面代码"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 用伪终端检查退出后的屏幕和输入

[上一节](../08-monitor/48-narrow.md)咱们把仪表盘压到了三十列、八行，按键提示里还留着 Q 退出的字样。咱们敲一个 Q 看看终端有没有恢复原样，再跑一遍时您换成 Ctrl+C 试试。咱们用的是原始模式，您按下 Ctrl+C 时，终端送来的是字节 `0x03`，事件循环读到它就正常返回了。咱们在这里没给程序发 `SIGINT` 信号。这样的验证又慢又容易漏，所以笔者把 tty_test.cpp 写好放进了参考仓库的 course/49 目录，您把它取回来放进自己的工程，就让程序替咱们验。

tty_test 靠的东西叫伪终端，`man 7` 里的 [pty(7)](https://man7.org/linux/man-pages/man7/pty.7.html) 讲的就是它。刚到 WSL 的读者可以这么理解：伪终端是内核里的一对设备，咱们平时管两头叫主端和从端。被测的程序坐在从端那头，它以为自己连的是一台真终端。咱们的测试程序拿着主端，咱们能读它画出来的画面，咱们也能把按键塞给它，所以两边谁也糊弄不了谁。

## 开一对伪终端，咱们把基准设置存下来

咱们把 tty_test.cpp 翻一遍：文件的全部内容就是一个 check 函数加一个 main，咱们为两个按键各跑一遍 check。笔者从开头的头文件看起：

```cpp
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fcntl.h>
#include <iostream>
#include <poll.h>
#include <signal.h>
#include <string>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
```

咱们看 check 的第一段，它的任务是把这个伪终端立起来：

```cpp
bool check(char key, const char* executable) {
    int master = posix_openpt(O_RDWR | O_NOCTTY);
    if (master < 0 || grantpt(master) || unlockpt(master)) return false;
    auto name = ptsname(master);
    if (!name) return false;
    int slave = open(name, O_RDWR | O_NOCTTY);
    winsize size{8, 30, 0, 0};
    termios before{}, after{};
    if (slave < 0 || ioctl(slave, TIOCSWINSZ, &size) || tcgetattr(slave, &before)) return false;
```

咱们逐个看：`posix_openpt` 在内核里开出的是主端，`grantpt` 改好从端设备的访问权限，`unlockpt` 再解开它的锁，从端这就打得开了，`ptsname` 报出从端在 `/dev/pts/` 下面的名字，咱们再用 `open` 把它打开。`TIOCSWINSZ` 把窗口设成八行三十列的尺寸，正好是上一节缩出来的极限。`tcgetattr` 把此刻的终端设置整份存进 before，这是等会儿比较的基准，所以必须在程序启动之前取出来。

## 把被测程序放进从端

```cpp
    auto pid = fork();
    if (pid < 0) return false;
    if (pid == 0) {
        close(master);
        if (dup2(slave, 0) < 0 || dup2(slave, 1) < 0) _exit(126);
        close(slave);
        execl(executable, executable, static_cast<char*>(nullptr));
        _exit(127);
    }
```

这一段咱们让 fork 分出一个子进程。子进程这边的三步各有各的用处：头一步它把主端关掉了，因为咱们用不着这个端。接着 `dup2` 把从端接到文件描述符 0 和 1 的位置上，也就是咱们常说的标准输入和标准输出。然后 exec 把子进程整个换掉了，换上来的是上一课的 Responsive 仪表盘。而从这一刻起，仪表盘读按键、画界面的动作都发生在从端上，跟咱们在终端里手动运行时一样。失败码咱们也交代清楚，dup2 接不上从端的时候您看到的退出码就是 126，execl 没能换成新程序的时候咱们看到的一律是 127，这是 shell 的老惯例，父进程这边咱们只看子进程退得正不正常，咱们不去分它是死在哪一码上。

## poll、超时和收尾

```cpp
    using namespace std::chrono;
    auto end = steady_clock::now() + seconds(3);
    std::string bytes;
    bool sent = false, exited = false;
    int status = 0;
    while (steady_clock::now() < end) {
        pollfd input{master, POLLIN, 0};
        if (poll(&input, 1, 30) > 0) {
            char buffer[4096];
            auto n = read(master, buffer, sizeof buffer);
            if (n <= 0) break;
            bytes.append(buffer, n);
            if (!sent && bytes.contains("\x1b[?1006h")) sent = write(master, &key, 1) == 1;
        }
        if (!exited) exited = waitpid(pid, &status, WNOHANG) == pid;
        if (exited && bytes.contains("\x1b[?1049l")) break;
    }
    if (!exited) {
        kill(pid, SIGKILL);
        waitpid(pid, &status, 0);
    }
```

咱们来看这段循环：父进程给自己定了三秒的截止时间，靠 poll 等主端的数据，最多等三十毫秒就回头看看别的。有了数据就读进 bytes 里攒着，这些字节就是仪表盘画出来的全部输出。

您回头看 `MouseMode` 的构造函数，前面的 `\x1b[?1002h` 开启了按钮事件跟踪，后面的 `\x1b[?1006h` 选用的是 SGR 鼠标编码。咱们在 `bytes` 里等到后一个序列，父进程就把按键写进主端了。这个序列只告诉咱们程序已经走到了设置鼠标编码的地方。至于第一帧画完了没有，咱们从这个标记可看不出来。

`waitpid` 用了 `WNOHANG`，咱们只探一下子进程退没退，所以不用干等着卡住。三秒到了它还没退，咱们就 SIGKILL 强行收掉再等一次，不然的话整个测试就挂死了。程序退了、输出里也见到退出备用屏幕的序列，咱们的循环就收工了。

## 两类检查：termios 比较和控制字节

```cpp
    bool restored = tcgetattr(slave, &after) == 0 && before.c_lflag == after.c_lflag &&
                    before.c_iflag == after.c_iflag && before.c_oflag == after.c_oflag &&
                    before.c_cflag == after.c_cflag && std::ranges::equal(before.c_cc, after.c_cc);
    close(slave);
    close(master);
    return restored && sent && exited && WIFEXITED(status) && WEXITSTATUS(status) == 0 &&
           bytes.contains("\x1b[?1006l") && bytes.contains("\x1b[?25h") &&
           bytes.contains("\x1b[?1049l");
}

int main(int argc, char** argv) {
    const char* executable = argc > 1 ? argv[1] : "./tui";
    if (!check('Q', executable) || !check('\x03', executable)) return 1;
    std::cout << "Q and Ctrl+C: restored\n";
}
```

收尾的检查有两类，咱们把它们分开看。restored 这几行做的是 termios 比较：程序退出之后咱们再 `tcgetattr` 一次，咱们把结果存进 after，然后咱们逐项拿它跟 before 对，比的是回显、行缓冲所在的 lflag，输入侧的 iflag，输出侧的 oflag，管终端控制模式的 c_cflag，还有控制字符表 c_cc 的内容。仪表盘进原始模式的时候改过这些字段，退出的时候就得原样改回来，全都相等了才算还原。return 里的三个字节串是另一类，查的是屏幕还原的控制字节。咱们逐个对过去：`\x1b[?1006l` 关的是 SGR 鼠标编码，跟它配套的 `\x1b[?1002l` 才是停止按钮事件跟踪的序列，仪表盘退出的时候两个都会发，不过本课的返回值只查了 `\x1b[?1006l`，咱们又给它配上了 `\x1b[?25h` 和 `\x1b[?1049l` 两个字节串，所以咱们能说的是这套检查过了，不能说单凭 `?1006l` 就证明所有跟踪都关干净了。`\x1b[?25h` 是把光标重新显示出来的，`\x1b[?1049l` 是退出备用屏幕用的。两边都过了，咱们的退出才算干净。

main 让 check 跑了两遍，咱们把字符 Q 发过去，它那一遍过了才轮到 `\x03`，也就是 Ctrl+C 的控制字节。哪一遍不达标的话整个测试就以返回码 1 告终。

## 跑一遍看看

咱们接着用前几课一直用的那个工程，也就是您手里的 ~/my-tui，把文末 course/49 链接里的 tty_test.cpp 取回来，让它跟 main.cpp 待在您工程的同一层就行，界面代码咱们一行都没动过。构建还是咱们熟悉的老路子：

```text
$ cmake -S . -B build
$ cmake --build build --parallel 2
```

测试程序咱们没让它进 CMake，咱们单独编它就行：

```text
$ g++ -std=c++23 -Wall -Wextra -Wpedantic tty_test.cpp -o tty_test
```

咱们跑的时候，把被测程序的路径传给它：

```text
$ ./tty_test ./build/tui
Q and Ctrl+C: restored
```

Q 和 Ctrl+C 两遍都过了。这一轮是笔者在 WSL2 的 Arch Linux 上，用 GCC 16.2.1 和 C++23 实测的。桌面环境里的直接交互、原生 Windows 的控制台，咱们没试，咱们也不在这里替它们打包票。还有一层咱们得说清：运行环境连伪终端都开不出来的话，咱们调用 `posix_openpt` 就会直接失败，check 返回的是 false，失败说明的只是环境受限，咱们不能把它拿来当“还原没做到”的证据。

> 您要是想亲手看它抓问题，可以把第 18 课 terminal/session.hpp 的析构函数里发 `\x1b[?25h` 的那一段从字符串里拿掉，别把整行一起注释掉了，免得复位颜色和退备用屏幕的指令跟着丢。编好了再跑一遍，这时候输出里就找不到 `\x1b[?25h` 了，check 就过不去了，程序最后退出的返回码就是 1。这个对照笔者没单独跑过，上面的预期是从代码推出来的，您跑完要是结果跟预期不一样的话，就按您实际看到的来。试完了记得把那一段放回去，再编一遍界面就正常了。

这一轮咱们用上一课带过来的 Responsive 仪表盘把退出验完了，它把咱们查过的那几个 termios 字段和三串指令还原到没走样没有，程序替咱们逐项对了两遍，咱们不用再靠眼睛扫。下一节要解决的是把已经攒出来的退出序列和模拟键码转成同一个方向，同一个按键在两种终端下咱们就按同一个含义来认，到时候咱们摆在一起比，咱们在 Linux 上的这轮实测结果也就能当对照了。

## 参考资料

- [pty(7) — Linux manual page](https://man7.org/linux/man-pages/man7/pty.7.html)
- [本课源码（course/49）](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/tree/main/code/volumn_codes/vol8-labs/cpptui/course/49)
