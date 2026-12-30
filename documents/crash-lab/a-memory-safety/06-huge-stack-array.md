---
title: "main 里开了个 40 MB 的数组，第一行都没跑到:栈装不下"
description: "main 里开 char buf[40 * 1024 * 1024]，栈默认 8 MB，函数序言扣栈就把栈指针落到栈区外面。第一行 printf 都没打出来，退出码 139。-Wall -Wextra 不报，要 -Wframe-larger-than 才拦。GDB 里 bt 只有一帧，rsp 比栈区下界还低 40 MB。ulimit -s 调到 64 MB 就活了，崩的是栈上限不是数组。治本是大块内存放堆上。"
chapter: 15
order: 6
difficulty: intermediate
platform: host
reading_time_minutes: 12
tags:
  - host
  - cpp-modern
  - intermediate
  - 内存安全
  - 调试
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "同一块内存，我释放了两次:double free"
  - "INT_MAX 加一，编译器说它更大：有符号溢出让优化器说胡话"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# main 里开了个 40 MB 的数组，第一行都没跑到:栈装不下

## 写给谁看的

这一案咱们看的是：main 里开了一个 40 MB 的局部数组，栈默认不过就是 8 MB，函数还没进到第一句就把栈指针压出了栈区，printf 的第一行自然没打出来，进程就以退出码 139 收场了。您在函数里开过大数组的话，多半没留意过栈也是有上限的，它可不是想用多少就有多少的。这一篇您读下来，就能说出为什么连第一行都没跑到，GDB 里的现场该怎么看，大块的数组又该怎么挪到堆上去。

## 怎么走到这一步

现场就在 `crash.cpp` 的源码里，咱们把它的要紧部分贴在下面，开头 7 行注释和一个空行省了：

```cpp
#include <cstdio>

int main() {
    char buf[40 * 1024 * 1024];
    std::printf("first line, buf=%p\n", static_cast<void*>(buf));
    buf[0] = 1;
    return buf[0];
}
```

配套的代码就摆在 `code/volumn_codes/crash-lab/06-huge-stack-array/`，里头放了三个源文件加一份 CMakeLists.txt，您想复现就照着摆。咱们把编译好的程序跑了一遍，stdout 上的输出一行也没有，`first line` 的那句 printf 就没露面，退出码也就落在了 139，也就是 SIGSEGV(段错误信号) 把进程收走了，g++ 和 clang++ 的表现一模一样。咱们就算开上了 `-Wall -Wextra`，两家的编译器也都不吭声，显式给上 `-Wframe-larger-than=8192` 才把问题拦了下来，g++ 的警告里说了一句 `frame size 41943056 bytes`，clang++ 也报了同一件事，说了一句 `stack frame size (41943048) exceeds limit`。两家数的口径不一样，差了 8 字节，都已经是 40 MB 往上了。

## GDB 看栈指针落在了哪

咱们拿 gdb 把崩溃的程序跑一遍，命令就是 `gdb -batch -ex run -ex bt -ex 'info registers rsp' ./crash` 这样的，`rsp` 是存栈指针的寄存器，`info registers rsp` 查的就是它，您在自己的终端里照着敲，就能看到同样的输出：

```text
Program received signal SIGSEGV, Segmentation fault.
0x000055555555517c in main () at crash.cpp:13
13	    std::printf("first line, buf=%p\n", static_cast<void*>(buf));
#0  0x000055555555517c in main () at crash.cpp:13
rsp            0x7ffffd7fd630      0x7ffffd7fd630
```

您把 rsp 那行看仔细，`0x7ffffffd` 开头的那段映射是栈区，下一步的比对就全靠 rsp 的落点和栈区的下界了。

咱们看 gdb 里的 bt，输出只有孤零零的一帧 #0 main()，连调用者的帧都没有了，停在了 crash.cpp:13 那行 std::printf 上。main 的调用者其实在 libc 那边，`info frame` 里能看到上一帧的返回地址，它落在了 libc 的可执行段内。bt 只有一帧是咱们机器上没装 libc 的调试信息，gdb 解不出 main 调用者那一帧的名字，这一点倒是和栈坏没坏没关系。您要是装了调试符号，就能看到 main 上面还有 `__libc_start_call_main` 的那层，而它上面才是 `__libc_start_main`。

再看 rsp 的落点，咱们用 `info proc mappings` 查一下地址布局，[stack] 区是从 0x00007ffffffdd000 到 0x00007ffffffff000 的，Linux 的栈按需增长，下界就落在 0x7ffffffdd000 了。可现在 rsp 落在了 0x7ffffd7fd630，比栈区下界还低了 41810384 字节，约莫就是 39.8 MB 了，而报成 40 MB 也不算夸大。要说清楚的是，栈区的地址和 rsp 来自两次 gdb 采样。也就是说栈指针整个落在了栈区外面，它指着的地址根本不属于这块映射，一访问自然就要页错误了。

机理其实不复杂。main 的序言是 `pushq %rbp`、`movq %rsp, %rbp`、`subq $41943056, %rsp`，前两条是保存旧的帧指针、把当前的栈顶设成新的帧指针，sub rsp 只改寄存器里的数值，它也碰不到内存里的字节，也就不触发页错误了，所以这一步稳稳过去了。真正出事的是序言之后第一条越界访问，`call printf@PLT` 里的 printf 走的是动态链接，@PLT 就是这一跳的跳板，压返回地址时可是要写到 rsp 下方的，而那个地址已经在栈区外面 40 MB 处了，一压就要触发页错误了，SIGSEGV 就这么来了。这也解释了为什么 gdb 停在了 call 上，而第一行 std::printf 还没执行到，咱们在输出里看到的正是这一步。

> 还有个细节值得您留意，40 MB 对应的字节数是 41943040，可汇编里扣的是 41943056，多出来的 16 字节是栈保护 canary 加对齐的，canary 是编译器埋在栈里的一小段随机值，函数返回的时候检查它有没有被改，改了就是栈被写坏了，后面紧跟着的 `movq %fs:40,%rax` 就是在取 canary。

## probe：多大才崩，分界线在栈上限

咱们写了个小探针 `probe.cpp`，里面的 `buf` 是个 VLA(运行期才定大小的局部数组)，它的大小就交给命令行参数来定，咱们拿它的 MB 数去试崩不崩，咱们贴的是 main，开头 5 行注释、两个 include 和它们前后的空行省了，注释里写了 `./probe 7` 活着、`./probe 9` 崩的用法：

```cpp
int main(int argc, char** argv) {
    int mb = argc > 1 ? std::atoi(argv[1]) : 1;
    char buf[mb * 1024 * 1024];                // VLA，大小运行期定
    buf[0] = 1;
    std::printf("%d MB ok, buf[0]=%d\n", mb, buf[0]);
    return 0;
}
```

编好之后咱们就一档一档往上加，`./probe 1` 活了，`./probe 4` 也活了，`./probe 7` 还是好好的，三个的退出码都是 0。加到 `./probe 9` 就崩了，16 MB 的那一档也一样，两个都倒在了 SIGSEGV 上，退出码还是咱们见过的那个 139。所以分界线就压在了 8 MB 的栈上限附近，7 能活而 9 会崩。

咱们还想确认崩的原因到底在不在数组本身，所以就拿 `ulimit`(shell 里管资源上限的命令)验了一把：`ulimit -s 65536` 把栈上限改到了 64 MB，之后咱们在同一个 shell 里再跑前面那个 `./crash`，它就活了，`first line` 也打出来了。程序的结尾是 `return buf[0]`，而 `buf[0]` 咱们早就赋成了 1，所以退出码就是 1。数组还是原来的数组，程序还是原来的程序，可它们活了，崩的是栈上限，而不是数组本身。

警告也得单独说一说：`-Wall -Wextra` 您全开上，它对 VLA 还是不吭声的，一句提示咱们也等不来。g++ 这边就麻烦一点了，您得显式加上 `-Wvla`，它才肯报出 `variable length array 'buf' is used` 的警告。clang++ 就主动多了，`-Wall -Wextra` 默认就带上了 `-Wvla-cxx-extension`，VLA 一露头它就提醒您了。所以同一段代码，两家的动静并不一样，咱们平时还是得自己留心。

## 修法：大块内存放堆上

40 MB 这么大的内存，栈是装不下的，咱们就把它搬到堆上，交给 `std::vector` 替咱们管。改完的 `fixed.cpp` 咱们贴要紧的部分，开头 3 行注释和一个空行省了：

```cpp
#include <cstdio>
#include <vector>

int main() {
    std::vector<char> buf(40 * 1024 * 1024);    // 堆上
    std::printf("first line, buf=%p\n", static_cast<void*>(buf.data()));
    buf[0] = 1;
    return buf[0];
}
```

这回咱们再跑一遍，您就能看到第一行打出来了，退出码就是 1 了：

```text
first line, buf=0x75b0367ff010
```

退出码 1 的来历上一节说过了。您再看这个地址，它是 `0x75` 开头的，对不上栈区 `0x7fff` 的样式，它是堆地址的样子，所以堆上的内存不受 `ulimit -s` 约束，40 MB 就这么放下了。

标准是怎么看这件事的呢？咱们翻开 cppreference 的 storage duration 页，它把存储期分成了四种：自动存储期、静态存储期、线程存储期、动态存储期。crash.cpp 里崩掉的局部数组是自动存储期，这里的 `std::vector` 呢，它的对象本身在栈帧里，可它管的那块数据内存是动态存储期，落在了堆上。标准就只给了分类，栈该多大它是没写的，8 MB 是操作系统给的默认值，换个环境它就可能不一样了。

## 这一案带走了什么

咱们当初写这段代码的时候，想法倒是很朴素：main 里缺一块 40 MB 的临时缓冲区，随手就开了个大数组，编译器悄悄地放过去了，咱们压根没想到栈只有 8 MB 的上限。序言扣栈的机理，GDB 那一小节讲过了。

您以后自己写代码的时候，最容易犯的错就是以为数组开多大都行，反正编译器也不拦您。可栈偏偏是种稀缺资源，默认给的就是 8 MB，线程栈的上限也由同一套机制管，咱们这案没测，所以大块的内存请您放到堆上，交给 `std::vector` 这样的容器去管，栈上只留小对象和指针就够了。

## 参考

- [storage duration - cppreference](https://en.cppreference.com/w/cpp/language/storage_duration)：标准对存储期的分类就出自这个页面，四种存储期它都列了。
- [std::vector - cppreference](https://en.cppreference.com/w/cpp/container/vector)：`std::vector` 的参考手册，咱们代码里那个 40 MB 的缓冲区就是它管的。
- [ulimit(3) - Linux manual page](https://man7.org/linux/man-pages/man3/ulimit.3.html)：Linux 手册里的 ulimit 函数页，咱们说的 8 MB 上限就归这类资源限制管。
