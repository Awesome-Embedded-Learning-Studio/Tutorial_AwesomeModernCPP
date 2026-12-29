---
title: "51 · Checking the Screen and Input After Exit with a Pseudoterminal"
chapter: 9
order: 51
description: "Send Q and Ctrl+C to the dashboard in separate pseudoterminal runs and see where we can still find evidence of the changes it made to the terminal after it exits."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["50 · What to Keep When the Dashboard Is Down to Thirty Columns"]
related: ["52 · Feeding Keystrokes from Different Systems to the Same UI Code"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/09-integration/51-restore.md
  source_hash: a4d41b75df8662e77094d4d255e97c7deae2da36e363e6764bcb999206a3008c
  translated_at: '2026-12-29T06:22:06+00:00'
  engine: anthropic
  token_count: 2017
---

# 51 · Checking the Screen and Input After Exit with a Pseudoterminal

[Shrink the dashboard to thirty columns and eight rows](../08-monitor/50-narrow.md) and press `Q`. The build command you typed earlier is back, right? Go ahead and type `pwd`, but don't press Enter yet.

It's those three letters you just typed that I'd like you to look at. While the dashboard was open, pressing the space bar paused the plot. You didn't see an extra space appear anywhere. Now we're back at the command line, and every letter you type shows up. Who switched the keyboard back to the way it worked before?

If you're thinking of writing a test that waits for the dashboard to exit and then has a program type `pwd` for you, there's something to bear in mind. By then the shell has taken over the terminal again. It can change terminal settings itself and even draw the characters you type on its own. We need to get a look before it does. Now you can press Enter.

## Can we give the dashboard a terminal of its own and leave even the shell out

On Linux we can. Remember `Session::open()` from [writing our terminal session](../04-events/19-session.md)? It checks whether standard output is a terminal and needs to read a set of terminal attributes from standard input. If we just pipe a `Q` to it, the program won't even get past those checks.

Linux has just the thing for us, a **pseudoterminal**, or `pty` as you'll see it in the manual. We open a pair of devices together. Connect the slave end to the dashboard and it can read keys and query the window size as usual. The test program keeps the master end. Write a `Q` to it and the slave end has input. In the other direction, we can read the bytes the dashboard sends to the terminal at the master end. <RefLink :id="1" preview="pty(7) describes two-way communication between the master and slave ends and how to open a UNIX 98 pseudoterminal pair." />

Here's the handy part: the test program can keep the slave end open, too. Even after the dashboard exits, we can still ask that terminal, “Is echo on now?”

Go back to `~/my-tui` and keep the `main.cpp` that ran `Responsive` last time. Write the next few blocks one after another in the same `tty_test.cpp`. We're using the Linux terminal interfaces and compiling the project as C++23, just as before.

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

`posix_openpt` gives us the master end. Once `grantpt` and `unlockpt` have taken care of permissions and unlocked the slave end, we can ask `ptsname` for its device name and use `open` to open it.

Hang on, we agreed on thirty columns and eight rows. Why is 8 first in `size`? Look back at [where we get the window dimensions](../04-events/22-loop.md). In `winsize`, the row count `ws_row` comes before the column count `ws_col`, exactly the reverse of our own `tui::Size`. Here we set the size with `TIOCSWINSZ` and read the slave's settings into `before` while the dashboard is still waiting in the wings.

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

After `fork`, look at things from the child's side. We close the master, use `dup2` to connect the slave to standard input and standard output, then run the program you specified with `execl`. What about standard error? I've deliberately left it alone so that if the dashboard reports an error, you can still see it in the window running the test. The child exits with 126 if it can't connect the slave and 127 if it can't start the program. The exit status you'll check from the command line later belongs to the parent. Don't mix those up.

## It's a bit early to press Ctrl+C

The second key we'll send is `Ctrl+C`. If you've read `pty(7)` and seen the example it uses, you may be wondering about that. Doesn't writing the interrupt character to the master send `SIGINT` to the foreground process group? Will the dashboard get a chance to put the terminal back in order?

For one thing, we haven't set the child up as the foreground process group of this pseudoterminal. And for the terminal to recognize the interrupt character, `ISIG` has to be on. At startup the dashboard calls `cfmakeraw`, turning off `ISIG` along with flags including `ECHO` for echo and `ICANON` for collecting input line by line. Once those settings take effect, the `0x03` we write is just a byte for the program to read. Look for `if (*part == "\x03")` in `app/loop.hpp`. The loop returns right there without even consulting the dashboard's `update`. `Q`, on the other hand, goes to `update` for handling. <RefLink :id="2" preview="The VINTR, ISIG, and Raw mode sections of termios(3) explain when the interrupt character becomes a signal." />

So the parent can't rush to send a key the moment it returns from `fork`. Wait a second? I'm not fond of that approach. Whether a second is long enough depends on how busy the computer happens to be that day. It's our own program. We can just find a bit of output we'll recognize.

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

Follow `interact` down and you'll see that we don't get to `MouseMode` until `Session::open()` succeeds. `MouseMode` enables mouse button tracking and selects SGR mouse encoding. The second sequence it sends is `\x1b[?1006h`. By the time that appears, the input mode we want is in effect. That doesn't tell us whether the plots have been drawn yet. If you want to test which plot the first click lands on someday, you'll need a different cue.

I collect the bytes from successive calls to `read` and search them together. If we get only `\x1b[?10` this time and `06h` next time, searching just the individual `buffer` contents won't find it either time. There's a similar wrinkle on exit. When `waitpid` reports that the child has exited, there may still be bytes we haven't read from the master. So we cap each wait in `poll` at 30 milliseconds and check with `waitpid` using `WNOHANG` on every pass rather than blocking there. Only when the child has exited and we've read the instruction to leave the alternate screen do we feel safe stopping.

Three seconds is the deadline for the test. If the child still hasn't exited by then, or we hit an error reading the master before that, the parent tries to terminate the child and waits for it to exit. That path won't count as a pass. We're checking what the program does when it exits on its own. We're not counting on `SIGKILL` to clean up the terminal for it.

## Can termios tell us whether the cursor is hidden

No. The `termios` we read from the kernel includes `ECHO`, but cursor visibility is a question for the terminal emulator that interprets control sequences. Today it's our own test program sitting at the master end, and it hasn't drawn a single character.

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

Look at the `restored` line. We're asking the same slave end whether its input, output, control, and local mode flags and its control character table have changed since before the run. At `return` we ask a different question. Did the program request that the terminal disable SGR mouse encoding, show the cursor, and leave the alternate screen? This time what we can check is whether those sequences occur in `bytes`. <RefLink :id="3" preview="The xterm control sequence tables list the switches for cursor visibility, the alternate screen, button tracking, and SGR mouse encoding separately." />

I missed one check here. Open `terminal/pointer.hpp` and you'll see that `~MouseMode` sends `?1002l` after `?1006l`. It's the former that actually stops button event tracking. Even if our test passes, we haven't checked for that instruction, much less the order of the instructions. If you like, add `bytes.contains("\x1b[?1002l")` to the conditions in `return`.

## Let the test open the dashboard twice for you

Append this to `~/my-tui/CMakeLists.txt`:

```cmake
add_executable(tty_test tty_test.cpp)
target_link_libraries(tty_test PRIVATE base)
```

Run it from the project root. Pass in the path to `tui`, too. Otherwise the test looks for `./tui` in the current directory by default.

```bash
cmake -S . -B build
cmake --build build
./build/tty_test ./build/tui
```

![Running tty_test to check the dashboard prints Q and Ctrl+C: restored in the terminal](../images/terminal/tty-test.png)

No plots flashing past, right? Both runs drew into the pseudoterminal. `main` tries `Q` first. Only if that passes does it open a fresh pseudoterminal pair to try `0x03`. If all you get is exit status 1, start investigating where we open the pseudoterminal. Some stripped-down environments can't even open `/dev/ptmx`. The test can be over before the dashboard starts.

::: warning When you try making the cursor disappear, run only the test program
Try temporarily removing `\x1b[?25h` from `~Session` in `terminal/session.hpp`, leaving the other control sequences alone. Rebuild and run only `./build/tty_test ./build/tui`, then check the exit status immediately with `echo $?`. With the conditions we just wrote, that missing sequence should give us 1. Put the instruction back and rebuild so you don't lose the cursor in your own terminal after running the dashboard directly.
:::

The accompanying [tty_test.cpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/tty_test.cpp) doesn't even mention `Responsive` by name. If you swap out the main program later, you can still use it to check what happens on exit. The dashboard itself, though, still knows quite a few terminal byte sequences. Even moving down one channel takes a comparison with `"\x1b[B"`. [Read the keyboard somewhere else](./52-portable.md) and will that comparison still work?

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="Linux man-pages" title="pty(7) — pseudoterminal interfaces" url="https://man7.org/linux/man-pages/man7/pty.7.html" />
  <ReferenceItem :id="2" author="Linux man-pages" title="termios(3) — terminal attributes and raw mode" url="https://man7.org/linux/man-pages/man3/termios.3.html" />
  <ReferenceItem :id="3" author="Thomas E. Dickey" title="XTerm Control Sequences" url="https://invisible-island.net/xterm/ctlseqs/ctlseqs.html" />
</ReferenceCard>
