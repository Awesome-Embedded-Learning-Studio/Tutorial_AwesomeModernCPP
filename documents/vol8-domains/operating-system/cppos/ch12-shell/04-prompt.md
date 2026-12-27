---
title: "让 cppos> 留在屏幕上，等咱们敲一行字"
description: "写 Shell 的命令循环，在 QEMU 上观察 Read、回显和退格，把终端显示同串口留下的原始字节对起来。"
chapter: 12
order: 4
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 让 cppos> 留在屏幕上，等咱们敲一行字

请您看看现在这个 Ubuntu 终端。上一条命令跑完了，下一行开头多了一串字，光标大概就停在 `$` 的后面。咱们平时敲 `cmake`，不用把前面的 `$` 一块儿敲进去。那么这串字是谁写到终端上的呢？

咱们把它叫作提示符。命令解释程序打出它来就是告诉您，已经可以敲下一行了。这回笔者用 `"cppos> "`，末尾特地留了一个空格。请您等它出来再敲 `hello`。眼下咱们只想知道收到的字对不对，所以要把收到的整行放进一对方括号里再念一遍。

上回咱们[让编号 2 的 shell 故意退出](./03-init.md)，`init` 能重新把它叫起来了。现在请您回到 `mine`，把那个只调用 `Ps` 就返回的临时程序整个换掉。这回咱们得让它留下来等着读字了。

```bash
cd ~/cppos-lab/mine
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano user/system/shell.cpp
```

## 把编辑到一半的字放在哪里？

咱们把 `shell.cpp` 从头往下写。请您把下面几段依次写进同一个文件，等笔者在最后一段补完匿名命名空间的右花括号再编译。

```cpp
#include "user/runtime/line.hpp"
#include "user/runtime/runtime.hpp"

namespace {
class Shell {
public:
    int run();

private:
    [[nodiscard]] bool execute() const;
    Line               line_;
};
```

这里的 `Line` 是咱们[在 Ubuntu 上试过的行编辑器](./02-line.md)。笔者把它放在了 `Shell` 的成员里面。虽说每次 `Read` 拿回来的只有一个字节，可只要咱们还在用同一个 `Shell`，下一回就能找到前面已经敲好的字。您还记得上回打完一行以后，有什么东西得留给下一行用吗？

请您回头看看 `after_cr_`。终端送来的是 `\r\n`，咱们看到 `\r` 就得交出一行。等 `execute` 做完了，后面的 `\n` 可能还没取出来。哪怕两次 `Read` 之间隔了一个程序的运行时间，咱们也得靠原来那个 `Line` 留下的 `after_cr_` 认出这个换行。

笔者还没打算执行命令，怎么就把 `execute` 的名字起好了？因为外面读一行的循环只需要问它，咱们还要不要接着读。今天咱们让它打印一行，明天换成启动子进程的代码，外面发提示符的地方都不用改。请您在类定义下面接着写。

```cpp
bool Shell::execute() const {
    if (line_.text()[0] == '\0') {
        return false;
    }
    Print("line: [");
    Print(line_.text());
    Print("]\n");
    return true;
}
```

您要是直接按回车，`text()[0]` 就是结尾的零，咱们暂时拿它当退出的意思。这里的 `false` 是告诉外面的循环不用再读了，程序可以正常结束了。您要是敲了一个空格才按回车，它就不算空行了，因为编辑器留下的第一个字节是空格。下一篇加上正式的 `exit` 以后，咱们就把这个临时办法撤掉。

## 提示符应该写在循环的哪一边？

请您把下面的 `run` 接在 `execute` 后面。咱们把 `Main` 也放在这里，跟第六站写的 `hello` 一样，最后还是由 `UserStart` 把 `Main` 的返回值交给 `Exit`。

```cpp
int Shell::run() {
    Print("cppos> ");
    for (;;) {
        const long kInput = Read();
        if (kInput < 0) {
            return 1;
        }
        const char kByte = static_cast<char>(kInput);
        switch (line_.push(kByte)) {
        case Edit::kEcho:
            Write(&kByte, 1);
            break;
        case Edit::kErase:
            Print("\b \b");
            break;
        case Edit::kOverflow:
            Print("\nline too long\ncppos> ");
            break;
        case Edit::kReady:
            Print("\n");
            if (!execute()) {
                return 0;
            }
            Print("cppos> ");
            break;
        case Edit::kNone:
            break;
        }
    }
}
}  // namespace

int Main([[maybe_unused]] const char* args) {
    return Shell{}.run();
}
```

笔者想请您从末尾往上看。`Shell{}.run()` 造了个 `Shell` 对象就拿它来调 `run`。在 `run` 返回之前咱们用的始终是同一个 `line_`。哪怕 `Read` 等了好几分钟，咱们也没从 `Main` 开头重新跑一遍。等到 `run` 返回了，`Main` 才把拿到的整数交出去。<RefLink :id="1" preview="C++23 临时对象的生存期，普通情形持续到所在完整表达式结束。" />

再看 `for` 上面的 `Print`。您要是把它挪到循环开头，每回准备读的时候都提示一下，看起来挺合适的。可咱们一趟循环只读一个字节，等您敲完 `h`，下一回读 `e` 之前就又多出了一串 `"cppos> "`。所以头一个提示符咱们在循环外面打，以后只在办完一行的地方打。

您沿着 `kReady` 往下读，咱们还特地把表示换行的 `Print("\n")` 放在了 `execute` 前面。因为编辑器拿回车或换行当作行尾的时候只返回了 `kReady`，并没有替咱们把这个字节也回显出来。要是忘了在这里换行，您刚敲完的 `hello` 和咱们打印的 `line: [hello]` 就得挤在一起。

还有个看起来多余的 `kInput < 0`。固件说没字的时候，咱们的 `poll_console` 只会让进程留在 `kReading`，用户程序根本收不到固件给的 `-1`。笔者把判断留在这里，是为了万一 `Read` 真给了一个错误，咱们能让 `shell` 返回 1，由 `init` 决定怎么办。您若把判断挪到了转换成 `char` 以后，就得担心原来的负值还能不能照原意判断了。

## 开机，咱们敲几下试试

```bash
cmake --build build-12 --target run
```

请您等 OpenSBI 的启动信息过去，在 `"cppos> "` 的后面敲 `hello` 并按回车。接下来咱们敲一行 `exit` 再回车。等到第三回提示符出来了，您什么都别敲就按回车退出。下面只列出笔者这次对应的几行，您不用把左边的 `cppos>` 也敲进去。

```text
cppos> hello
line: [hello]
cppos> exit
line: [exit]
cppos>
all processes reaped, free pages: 256
```

咱们在上一站开机就能看到的 `hello from user`，这回倒没有了。您再瞧瞧 `execute`，里面哪有调用 `Spawn` 的地方呢？所以敲 `exit` 跟敲 `hello` 没什么两样。您要是忘了怎么离开，在一行开头直接按回车就行了。要是已经敲过了空格，请您用退格把它退干净再按。

屏幕上 `hello` 出现了两回。头一回是咱们在 `kEcho` 里面一个字节一个字节写的，您哪怕只敲了 `h` 还没按回车，也已经能看到它了。第二回才轮到 `execute` 用 `Print` 从头写完 `line_.text()` 里的整个字符串。笔者有意把两头都留下。万一您敲的字在屏幕上个个都对，方括号里却少了一个，咱们就知道该去查编辑器存下的字了。

请您再启动一次，这回咱们敲 `a` 和 `b` 两个字母，每个字母的后面都留两个空格。笔者这次在第二行看到的是 `line: [a  b  ]`。要是去掉了末尾的右方括号，您很难分辨那儿还留着几个空格。咱们到了下一篇还要靠这个小实验检查 `write` 保存的内容。

## 为什么擦一个字得写三个字节？

请您再敲一次开头的 `hex`，这回咱们按一下退格键。要是终端按常见的方式处理退格，您会看到光标退了一格，`x` 也不见了。等咱们补上 `llo` 就成了 `hello`。编辑器里明明只写了一次 `--size_`，外面怎么写了个 `"\b \b"`？

笔者想请您在纸上写下 `hex`，再在 `x` 的右边画个光标。头一个 `\b` 把光标移到 `x` 的位置上，纸上的 `x` 并没有自己消失。接下来咱们写一个空格，原来的 `x` 终于不见了，光标却跟着向右走了一格。所以还得补上末尾的 `\b`，咱们才回到了刚想补 `l` 的地方。<RefLink :id="2" preview="终端控制字符中 BS 的作用是向左移动光标。" />

您光看屏幕上来回挪动的光标，恐怕数不清到底写了几个字节。咱们在空行上按回车退回 Ubuntu，再用下面的 `tee` 把串口输出另存一份。请您照刚才的按法敲 `hex`、退格、`llo` 和回车，最后再按一次回车就能退出了。咱们接着用 `od` 看看刚写进 `edit.log` 的字节，跟您在屏幕上看到的 `hello` 对一对。

```bash
cd ~/cppos-lab/mine
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -kernel build-12/kernel.elf | tee build-12/edit.log
tail -n 4 build-12/edit.log | od -An -tx1
```

笔者把从提示符开始的十六进制字节摘出来放在下面。您那里的 `od` 可能每行放十六个数，咱们找连续的 `08 20 08` 就行。

```text
63 70 70 6f 73 3e 20 68 65 78 08 20 08 6c 6c 6f 0d 0a
```

咱们从左往右念，开头七个字节写的是 `"cppos> "`，后面的 `68 65 78` 则是 `hex`。您看日志里的 `78` 明明还在，后面跟着的才是擦掉它的三个字节。再接下来 `6c 6c 6f` 正是咱们补的 `llo`。所以您要是去日志里搜一整串 `cppos> hello`，这回反而可能搜不着。屏幕上的结果一样，输出过的字节可不一样。

尾巴上的 `0d 0a` 是笔者这次从输出方向收下来的回车换行。咱们在 `kReady` 里只调了一次 `Print("\n")`，您却在串口输出里看到了两个字节。那键盘到底送了几个字节进来呢？光看输出可猜不出来呀。上篇咱们拿已知的输入去试 `Line` 就是这个缘故。

## 一行装不下，提示符还会回来吗？

请您把 `line_.push` 里面检查 `overflow_` 的地方找出来。刚写满了 143 个字节的时候，咱们还能退格。可要是您再敲一个可打印字符，编辑器就把 `overflow_` 设成了 `true`，回的却是 `kNone`。所以光标不再往右走了，您再按退格也不会往左退。等到了行尾，咱们才收到一次 `kOverflow`。这个分支直接换行报错以后就把提示符也打出来了。

笔者用连续的 143 个 `a` 填满了数组，接着送了个 `b` 和一次退格，用回车换行结束了这行输入。下一行笔者只送了一个 `c`。咱们略过开头那一长串 `a`，看看后面的输出。

```text
line too long
cppos> c
line: [c]
cppos>
all processes reaped, free pages: 256
```

笔者可不想让您在屏幕上一个一个地数 143 个 `a`。咱们把行的上限临时改成 4，只敲五个字母就能看到整行作废的过程。请您回到 Ubuntu，在实验目录里给目前的工程另做一份副本。目录要是已经有了，请您换个名字。

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/short-line && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/short-line/
cd ~/cppos-lab/lab/short-line
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano user/runtime/line_config.h
```

请您把副本的 `kLineLimit` 改成 `4`，`kNameLimit` 和 `kArgsLimit` 还用原来的值。咱们这回只想让放整行的数组小一点儿，省得按那么多次键。

```bash
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target run
```

请您等提示符出来就敲一行 `abcde`，按了回车再敲一行 `c`。等您按回车看完结果，咱们照旧用空行退出。您数一下笔者这里的头一行，到底显示了几个字母？

```text
cppos> abcd
line too long
cppos> c
line: [c]
cppos>
all processes reaped, free pages: 256
```

您刚才明明敲了个 `e`，串口上怎么没有它？咱们回去看看 `Line::push`。收下第四个字母 `d` 之前的 `size_` 是 3，写完才变成了 4。所以轮到 `e` 的时候，`size_ == shell::kLineLimit` 正好成立了。咱们把 `overflow_` 设起来以后就直接回了 `kNone`，所以 `kEcho` 根本没得到这个字母。您要是只看屏幕，还以为 `e` 在半路丢了呢。可回车以后那句 `line too long` 恰好告诉咱们，编辑器确实收到了多出来的字节。

请您再启动一遍，这回咱们敲完 `abcd` 就按退格，拿 `e` 补上空出来的位置再按回车。这次退格的时候咱们还没丢过任何字，`size_` 可以从 4 减回原来的 3，所以最后那个位置就留给了 `e`。您试试看，方括号里最后一个字是不是也跟着换了。

::: warning
咱们只用副本的 `run` 看现象，别拿改小的上限去跑原来的 `host.line`，因为测试还要求最长的名字和参数刚好放下。您也别一次往模拟串口粘进太长的文字，万一前面的设备来不及接，编辑器就收不到完整的输入了。
:::

请您用空行退出，把副本里的 `kLineLimit` 恢复成 `kNameLimit + 1 + kArgsLimit`。咱们重新构建以后再敲 `cd ~/cppos-lab/mine` 回到手写的工程。现在只要行的长度没超限，咱们每次按回车，`execute` 都能拿到完整的字符串。下一篇咱们[给 shell 添上能用的 help 和 exit](./05-command.md)，再试试用您敲进去的 `hello` 到内存目录里找程序。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="Lifetime: temporary object lifetime" url="https://en.cppreference.com/w/cpp/language/lifetime.html" />
<ReferenceItem :id="2" author="Linux man-pages" title="console_codes: console escape and control sequences" url="https://man7.org/linux/man-pages/man4/console_codes.4.html" />
</ReferenceCard>
