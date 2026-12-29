---
title: "51 · 用伪终端检查退出后的屏幕和输入"
chapter: 9
order: 51
description: "用伪终端分别给仪表盘送入 Q 和 Ctrl+C，看看程序退出后还能从哪里查出它动过终端。"
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["50 · 仪表盘只剩三十列，保留什么？"]
related: ["52 · 让不同系统把按键交给同一份界面代码"]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 51 · 用伪终端检查退出后的屏幕和输入

您把[仪表盘缩到三十列八行](../08-monitor/50-narrow.md)，按一下 `Q`。刚才敲过的编译命令又回来了吧？请您顺手敲个 `pwd`，不过先别按回车。

笔者想请您看的是刚打上去的这三个字母。仪表盘还开着的时候，您按一个空格，曲线就停了，也没见哪个地方多出一个空格呀。现在咱们回到了命令行，敲一个字母就能看见一个。谁把键盘的用法改回来的？

您要是打算写个测试，等仪表盘退出以后，再请程序自己敲 `pwd` 看看，笔者倒有件事想提醒您。那时候 shell 已经重新接管了终端，它自己也可以改终端的设置，甚至可以自己把您打的字画出来。咱们得赶在它前头看一眼。现在可以敲回车了。

## 能不能给仪表盘单独开个终端，连 shell 都不请进来？

在 Linux 上办得到。您还记得[写终端会话](../04-events/19-session.md)时的 `Session::open()` 吗？它要检查标准输出是不是终端，还得从标准输入读出一份终端设置。要是咱们直接把 `Q` 用管道送给它，程序连这个检查都过不了。

Linux 有个挺合用的东西叫**伪终端**，英文是 pseudoterminal，您在手册里见到的 `pty` 就是它。咱们一次打开一对设备。把从端接给仪表盘，它能照旧在上面读按键、查窗口大小。主端留给测试程序，往里面写个 `Q`，从端就有了输入。反过来，仪表盘发给终端的字节，咱们能在主端读出来。<RefLink :id="1" preview="pty(7) 介绍主端和从端之间的双向通信，以及怎样打开一对 UNIX 98 伪终端。" />

这里有个很方便的地方：测试程序自己也可以留着从端。仪表盘退出了，咱们照样能问这个终端，您现在开着回显吗？

请您回到 `~/my-tui`，保留上回运行 `Responsive` 的 `main.cpp`。下面几段依次写进同一份 `tty_test.cpp`。咱们用的是 Linux 的终端接口，和前面一样，工程按 C++23 编译。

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

`posix_openpt` 给咱们主端。等 `grantpt` 和 `unlockpt` 处理好从端的访问权限和锁，再问 `ptsname` 要从端的设备名，就能用 `open` 打开它了。

欸，刚才明明说好的三十列八行，怎么 `size` 里把 8 写在了前头？您翻一下咱们[取窗口尺寸的地方](../04-events/22-loop.md)，`winsize` 里先放行数 `ws_row`，再放列数 `ws_col`，正好和咱们自己写的 `tui::Size` 反过来。这里用 `TIOCSWINSZ` 设好大小，趁仪表盘还没启动，把从端的设置读进 `before`。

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

`fork` 之后，您要是站在子进程这边看，咱们关掉主端，用 `dup2` 把从端接到标准输入和标准输出，再用 `execl` 运行您指定的程序。标准错误呢？笔者特意没接过去，仪表盘要是报错，您在运行测试的窗口里还能看见。接不上从端和启动不了程序这两种情况，子进程分别以 126 和 127 退出。稍后您从命令行查到的是父进程的退出码，别把这两处混了。

## 现在就按 Ctrl+C，早了点

咱们要送的第二个按键是 `Ctrl+C`。要是您翻过 `pty(7)`，看到手册拿它举的例子，估计会觉得奇怪。往主端写中断字符，不就给前台进程组发了 `SIGINT` 吗？那仪表盘还有机会把终端改回去吗？

您看，咱们并没有把子进程设成这个伪终端的前台进程组。况且，终端要把中断字符认出来，还得开着 `ISIG`。仪表盘启动时会调用 `cfmakeraw`，把 `ISIG` 连同回显 `ECHO`、按行收集输入的 `ICANON` 等标志一起关掉。等设置生效了，咱们写进去的 `0x03` 就是一个交给程序读的字节。您在 `app/loop.hpp` 里找一下 `if (*part == "\x03")`，这里直接返回了，连仪表盘的 `update` 都不用问。`Q` 倒是要交给 `update` 处理的。<RefLink :id="2" preview="termios(3) 的 VINTR、ISIG 和 Raw mode 小节解释了中断字符什么时候会变成信号。" />

所以父进程不能刚从 `fork` 回来就急着发按键。等一秒？笔者不太喜欢这么写，等得够不够久还得看当天电脑忙不忙。咱们自己写的程序，找一处能认出来的输出就行了。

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

您顺着 `interact` 往下看，`Session::open()` 成功了才轮到 `MouseMode`。后者打开鼠标按钮跟踪，选用 SGR 鼠标编码，发出来的第二串字节就是 `\x1b[?1006h`。等它出现，咱们要的输入模式已经设好了。至于曲线画好了没有，从这里可看不出来。哪天要测第一次点击落在了哪条曲线上，您得另找个时机。

笔者把 `read` 读到的字节攒在一起查。如果这回只读到 `\x1b[?10`，下回才是 `06h`，光查各自的 `buffer`，两回都找不到。退出也有类似的麻烦，`waitpid` 报告子进程退出了，主端里可能还有咱们没读完的字节。所以咱们把 `poll` 的单次等待上限设成 30 毫秒，每回都用带 `WNOHANG` 的 `waitpid` 问一声，不停在那儿干等。等到子进程退出、离开备用屏幕的指令也读到了，才放心停下来。

三秒是给测试留的期限。到了期限还没等到退出，或者读主端时提前出了错，父进程就尝试结束子进程并等它退出。这条路不会算通过。咱们要查的是程序自己退出时做了什么，没打算指望 `SIGKILL` 替它收拾终端。

## 把光标藏起来，能从 termios 里查出来吗？

不能。咱们从内核读到的 `termios` 里有 `ECHO`，可光标显不显示，得问解释控制序列的终端模拟器。今天主端这边坐着的是咱们自己写的测试程序，它连一个字都没画过。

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

您看 `restored` 那一行，咱们问的是同一个从端，输入、输出、控制和本地模式的标志，还有控制字符表，跟运行前比有没有变化。到 `return` 那儿换了个问法，程序有没有发出关闭 SGR 鼠标编码、显示光标、退出备用屏幕的请求？这回能查的是 `bytes` 里有没有那几串字节。<RefLink :id="3" preview="xterm 控制序列表分别列出了光标可见性、备用屏幕、按钮跟踪和 SGR 鼠标编码的开关。" />

这里笔者还漏查了一项。您打开 `terminal/pointer.hpp`，`~MouseMode` 发完 `?1006l` 后面还跟了 `?1002l`，后者才负责停掉按钮事件跟踪。咱们眼下的测试就算通过了，也没检查这条指令，更没检查几条指令的先后次序。要是您愿意，可以在 `return` 里再加上 `bytes.contains("\x1b[?1002l")` 这个条件。

## 让测试替您开两回仪表盘

在 `~/my-tui/CMakeLists.txt` 的末尾加上：

```cmake
add_executable(tty_test tty_test.cpp)
target_link_libraries(tty_test PRIVATE base)
```

回到工程根目录运行。请把 `tui` 的路径也一起传进去，否则测试默认找当前目录下的 `./tui`。

```bash
cmake -S . -B build
cmake --build build
./build/tty_test ./build/tui
```

![运行 tty_test 检查仪表盘，终端显示 Q and Ctrl+C: restored](../images/terminal/tty-test.png)

没有曲线闪过去吧？两回都画到了伪终端里。`main` 先试 `Q`，通过了才另开一对伪终端试 `0x03`。您要是只拿到退出码 1，得从打开伪终端的地方开始查。有些精简的运行环境连 `/dev/ptmx` 都打不开，仪表盘还没启动，测试就已经结束了。

::: warning 试着让光标消失时，只跑测试程序
您可以临时从 `terminal/session.hpp` 的 `~Session` 里删去 `\x1b[?25h`，其余控制序列留着。重新构建后只运行 `./build/tty_test ./build/tui`，紧接着用 `echo $?` 查退出码。按刚才写的条件，少了这串字节应当返回 1。请把指令补回去再构建，免得您直接运行仪表盘时，退出以后自己的终端光标也不见了。
:::

配套的 [tty_test.cpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/tty_test.cpp) 连 `Responsive` 的名字都没提。您往后换掉主程序，照样可以拿它查退出。倒是仪表盘自己还认得不少终端的字节，连往下换一路都得跟 `"\x1b[B"` 作比较。[换个地方读键盘](./52-portable.md)，这句比较还管用吗？

<ReferenceCard title="参考资料">
  <ReferenceItem :id="1" author="Linux man-pages" title="pty(7) — pseudoterminal interfaces" url="https://man7.org/linux/man-pages/man7/pty.7.html" />
  <ReferenceItem :id="2" author="Linux man-pages" title="termios(3) — terminal attributes and raw mode" url="https://man7.org/linux/man-pages/man3/termios.3.html" />
  <ReferenceItem :id="3" author="Thomas E. Dickey" title="XTerm Control Sequences" url="https://invisible-island.net/xterm/ctlseqs/ctlseqs.html" />
</ReferenceCard>
