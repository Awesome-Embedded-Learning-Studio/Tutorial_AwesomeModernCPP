---
title: "同一个程序跑两回，进程表里记几份？"
description: "在 Ubuntu 里同时运行两次 sleep，再给 cppos 的每次运行各留一份寄存器、地址空间和进程号。"
chapter: 7
order: 1
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 同一个程序跑两回，进程表里记几份？

您有没有试过在两个终端里同时打开同一个程序？譬如咱们写第六站的 `hello`，左边的 `nano` 打开了用户程序，右边的 `nano` 打开了内核。您在左边往下翻了两页，右边还好好地停在第一行。要是笔者问您，电脑上到底装了几个 `nano`，您大概会奇怪，咱们什么时候装过第二个呀？

## 在 Ubuntu 里跑两次同一个程序

咱们拿个连文件都不用打开的程序试试看。请您在 WSL 里打开 Ubuntu 的终端，把下面几行一块儿交给 Bash 就行了。

```bash
sleep 10 & a=$!
sleep 10 & b=$!
ps -o pid,comm -p "$a,$b"
```

您要是单独敲过 `sleep 10`，大概还记得等了十秒才又见到 Bash 的提示符。咱们在后面加了个 `&`，Bash 就把 `sleep` 放到后台去跑了，这样头一个还没结束的时候就能启动第二个。`$!` 取的是最近放到后台的任务的进程号，所以笔者趁还没启动第二个，赶紧把头一个的进程号存进 `a`。咱们再请 `ps` 只查刚才的两个编号，看看它们各自的命令名。

```text
    PID COMMAND
 785448 sleep
 785449 sleep
```

您拿到的两个数字未必挨着，也不用跟笔者的一样。原来的 `sleep 10` 只等十秒，时间一到它自己就结束了。所以要是您只看见表头，不妨把两处的 `10` 都改成 `30` 再试一回。终端里还可能有 `[1]`、`[2]` 之类的提示，您别把方括号里的作业号当成 `ps` 左栏的数字。

现在咱们暂且把 `sleep` 在磁盘上的可执行文件叫程序，而把它运行起来的一个实例叫进程。您启动了两次，Linux 就给每次运行各分配了一个进程号。进程号的英文是 Process ID，咱们往后就简写成 PID。哪怕两个 `sleep` 都在等时间过去而没有执行用户指令，您照样能找出两个进程来。<RefLink :id="1" preview="getpid 取的是发起调用的进程的编号。" />

不过您要是只拿 `ps` 里的命令名给笔者看，笔者还可以挑个毛病。咱们平时在两个目录里各编译一个 `hello`，得到的文件名也一样，可内容完全可以不一样呀。咱们能不能问问 Linux，刚才两个进程到底用的哪一个可执行文件？

请您把前面两行 `sleep` 重敲一次，趁它们还在等的工夫执行下面这句。记得用刚才启动它们的终端，换个窗口可就没有 `a` 和 `b` 了。

```bash
readlink /proc/"$a"/exe /proc/"$b"/exe
```

```text
/usr/bin/sleep
/usr/bin/sleep
```

这里 `readlink` 读的是符号链接指向的地方。您在 Linux 上看 `/proc`，会发现里面有不少用数字做名字的目录。咱们拿 `a` 和 `b` 里的进程号去找各自的目录，里面的 `exe` 都指向了 `/usr/bin/sleep`。这回您看连目录都一样了。

等两个进程都结束了，您再敲一回 `readlink` 就查不到原来的两条路径了。难道 `/usr/bin/sleep` 也跟着没了？咱们敲 `ls /usr/bin/sleep` 就知道，磁盘上的可执行文件还好好地待在原处，明天咱们照样可以再拿来运行。

回到咱们要写的内核，这个小试验倒给了笔者一个很实际的要求。您要是结束了左边的 `nano`，右边编辑器里还没来得及保存的文字，可不能因为它俩的程序名字相同就跟着没了。咱们回收资源的时候总得能指到某一次运行才行。<RefLink :id="3" preview="Linux 在 /proc/pid/exe 中提供指向进程所执行文件的符号链接。" />

不过，您可别拿 `sleep` 的运行顺序猜咱们自己的内核怎么安排进程。刚才负责安排它俩的是 Linux。咱们的 cppos 还不能睡上十秒，更别提拿 `ps` 查进程了。要看两个进程的情况，咱们就得自己写一张进程表。

## 把上回的 run_image 再调一次行不行？

咱们回到[第六站里让 `hello` 用系统调用打印的 C++23 工程](../ch06-syscalls/index.md)。您在 Ubuntu 上沿用跑通第六站的工具就好。要是重开了终端，记得把前面准备的裸机 C++ 头文件目录也告诉 CMake。

> 笔者实测用的是 WSL2 里的 Arch Linux。编译和链接用的是 Clang 23.1.7 和 LLD 23.1.7，构建工程用的是 CMake 4.5.2。运行时笔者给 QEMU 11.2.0 配的固件是 OpenSBI 1.8.1。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
mkdir -p ~/cppos-lab/lab
nano boot/kernel.cpp
```

您暂时不用改这个文件。咱们从 `run_image` 里找出这么几行，笔者把紧挨着的几句摆在一起看：

```cpp
Space   space;
Context context{};
Require(LoadUser(space, context, kPrograms[0].image, ""), "ELF load");
for (;;) {
    const auto kTrap = RunUser(&context, space.satp());
```

要是咱们只想把 `hello from user` 看两遍，在 `KernelMain` 里连着调两次 `run_image()` 就行了。不过您再往下读读，头一回要等到什么时候，咱们才有机会执行第二个 `run_image()`？

咱们从 `RunUser` 回来时，用户程序可能只提了个打印字符串的请求。等内核打完了，咱们还得沿着 `for` 回去，接着用原来的 `context` 和 `space`。直到用户程序调用了 `Exit`，咱们才从 `run_image` 返回。等咱们再进来，前一回用过的地址空间都已经还掉了。您想让第二个 `hello` 趁头一个还没结束就插进来说句话，这样可就办不到了。

那咱们趁第一次打印完毕，直接再往 `context` 里装一回程序呢？上回咱们已经让 `LoadUser` 拒绝了非空的 `space`。即便您另建一个地址空间，头一个进程调用打印函数以前保存的返回地址在哪儿？用户栈现在用到哪儿了？等第二个进程也改过寄存器了，您还能从哪里找回头一个进程的值？

您在第四站写过的 `Context` 正好能记下这些东西。`ra` 留着函数的返回地址，`sp` 指着用户栈里用到的地方，`pc` 留的是下回要交给处理器的指令地址。偏偏这里还有个容易忽略的问题，咱们把 `sp` 的数字记得再仔细，用户栈上存的那些字节也没装进这个数字里。要是把头一个进程的栈页还掉了，第二个进程完全可能拿去写自己的数据。将来您拿着旧的 `sp` 回来，怎么读回原来的东西？

这就是笔者打算把 `Space` 和 `Context` 放在一起的原因。您下回挑中哪个进程，就从同一处找出它的寄存器和它的地址空间。咱们现在每个进程只有一条执行路径，所以一份用户寄存器就够了。您在别处看到一个进程里还可以有好几个线程，那是好几条执行路径共用一个地址空间的情形，咱们眼下还没做这部分。<RefLink :id="2" preview="MIT 的 xv6 课程从地址空间和执行线程解释进程保存的状态。" />

## 给第二个进程留个位置

您按 `Ctrl+X` 退出刚才的文件，咱们打开上回给装载器定下参数长度的地方：

```bash
nano kernel/process/process_config.h
```

请您在原来的 `namespace process` 里添上头三行，原来规定程序段数量、参数长度的两行也保留。改完以后这个命名空间是这样的：

```cpp
namespace process {
inline constexpr size_t kNameSize     = 16;
inline constexpr long   kInitPid      = 1;
inline constexpr size_t kProcessCount = 8;
inline constexpr size_t kMaxSegments  = 8;
inline constexpr size_t kArgumentSize = 128;
}
```

您看，两个常量的值碰巧都是 `8`，笔者倒建议您把注释放到容易弄混的那一行。咱们用 `kMaxSegments` 限制一个 ELF 里可装载段的个数。那内核最多能同时保留几份进程记录呢？这才是 `kProcessCount` 管的事情。您把后者改大，页池里的页数可不会跟着变多，所以能不能把这么多程序都装进去还得另外试。

咱们按 `Ctrl+O` 再回车确认文件名，保存好了就用 `Ctrl+X` 退出。接下来请您新建一个头文件：

```bash
nano kernel/process/process.hpp
```

您不妨写到 `Process` 的右花括号就停一下，看看这回是哪两个对象从原来的 `run_image` 里搬了出来。

```cpp
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <array>

#include "kernel/device/rv64/trap.hpp"
#include "kernel/memory/space.hpp"
#include "kernel/process/elf.hpp"
#include "kernel/process/process_config.h"

enum class State : uint8_t {
    kFree,
    kReady,
    kRunning,
};
struct Process {
    Space   space{};
    Context context{};
    long    pid   = 0;
    State   state = State::kFree;
    char    name[process::kNameSize]{};
};
```

咱们试着往里面填点东西。您刚找了一条没人用的记录，连 ELF 都还没装进去的时候，当然谁也不能拿着刚才的 `context` 去运行。咱们管空位叫 `kFree`。等程序装好了，有自己的用户栈，入口地址也填好了，只要内核选它就能运行了。可您要是同时装好了两个，咱们的 QEMU 只开了一个处理器，眼下总得有一个还没轮到吧？所以咱们管准备妥当的叫就绪，用的就是 `kReady`，选中了才改成 `kRunning`。

您或许会觉得，既然咱们已经进内核来替它打印了，处理器执行的明明是内核的指令，还能管这个进程叫运行吗？咱们在进程表里照样把它记作运行。因为笔者要靠这个状态判断，等打印完了，是接着让刚才的进程跑，还是得从表里另挑一个就绪的进程。普通的打印用不着换人，咱们就让它保持 `kRunning`。等它自己提出要把处理器让给别人了，咱们再把它改回 `kReady`。

您把下面这一段接在同一个头文件里。咱们把许多条 `Process` 放进一个固定大小的数组，给管这个数组的类起了个复数的名字 `Processes`。您写到 `entries()` 的时候可别漏了返回类型里的 `&`，咱们是借出原来的进程表给外面看一眼。

```cpp
class Processes {
public:
    /** @brief Commit the slot only after the whole image and stack are mapped. */
    [[nodiscard]] long        spawn(Image image, const char* name, const char* args);
    /** @brief Select the next ready process in round-robin order. */
    [[nodiscard]] Process*    next();
    /** @brief Release all pages when the process exits. */
    void                      finish(Process& caller);
    [[nodiscard]] const auto& entries() const { return slots_; }

private:
    std::array<Process, process::kProcessCount> slots_{};
    size_t                                      cursor_   = 0;
    long                                        next_pid_ = process::kInitPid;
};
```

咱们暂时只写声明就好。您要装一个程序就找 `spawn`，轮到挑进程的时候就问 `next`，等进程结束了再调用 `finish`。这里笔者特意把数组下标和进程号分着记。譬如咱们给头一个进程取名叫 A，用下标 0 找到的是 A 的位置，给 A 发的编号却是 1。更要紧的是，等 A 结束了，下一回咱们还可以用下标 0 这块地方，但新来的进程可不能因此又领到 1 号。

## 表刚建好，咱们已经用了多少页？

您看数组里光 `Space` 就有八个，咱们是不是已经偷偷分出去八张根页表了？笔者建议这回不用启动 QEMU，直接拿 Ubuntu 的 Clang 跑一个小试验。咱们把小程序写在实验目录里：

```bash
nano ~/cppos-lab/lab/table.cpp
```

您看，咱们只要用已经写完的 `entries` 就能挨个查表里的记录，那几个还没有函数体的成员函数都用不着。

```cpp
#include "kernel/process/process.hpp"
#include <cstdio>
int main() {
    Processes tasks;
    size_t free = 0;
    for (const auto& p : tasks.entries()) {
        if (p.state == State::kFree && p.space.satp() == 0) {
            ++free;
        }
    }
    std::printf("free: %zu/%zu\n", free, tasks.entries().size());
}
```

咱们数空位的时候，除了看 `kFree` 还得问问 `Space` 有没有拿走一页做根页表。您翻回 `Space::satp()` 看，手里没拿着根页表的时候，它给咱们的就是 0。这里读的是准备交给处理器的数值，您在 Ubuntu 上跑这个程序可没去碰 RISC-V 的寄存器。

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined \
  ~/cppos-lab/lab/table.cpp kernel/memory/{pages,space}.cpp test/poison.cpp \
  -o ~/cppos-lab/lab/table
~/cppos-lab/lab/table
```

```text
free: 8/8
```

笔者在这儿漏过一次 `test/poison.cpp`，结果链接器找不到 `SetAccessible` 和 `Require`。您要是也看到了 `undefined reference`，就看看自己有没有把主机测试用的实现编进去。它还用到了地址检查器，所以咱们也把 `-fsanitize=address,undefined` 带上，别拿给裸机编译的那套选项来编这段 Ubuntu 程序。

::: warning 空位和空页是两回事
您看见的 `8/8` 说的是八条记录都空着，咱们还没有数页池。哪怕您把表缩成两条，在程序还没装进去的时候，页池里的 256 页照样可以全都空着。以后咱们回收进程时要是光改状态却忘了还页，单看进程表可发现不了这个错误。
:::

## 空着的表占多少内存？

前面咱们问的是有没有从页池里拿走一页。可您要是追问笔者，那写在 `main` 里的 `Processes tasks` 到底有多大，笔者光看 `8/8` 还真没法回答。咱们这回把对象的大小和页池里剩下的页数一块儿打出来。

您打开刚才的 `table.cpp`，在文件开头补上页池的头文件。眼下咱们用的 `space.hpp` 也会把它带进来，所以您没补这一行也能编译：

```cpp
#include "kernel/memory/pages.hpp"
```

咱们紧跟着 `main` 里的 `Processes tasks;` 加上下面几行，用上面的命令重新编译运行：

```cpp
std::printf("Context=%zu Space=%zu Process=%zu Processes=%zu pages=%zu\n",
            sizeof(Context), sizeof(Space), sizeof(Process), sizeof(Processes),
            Pages::self().available());
```

```text
Context=264 Space=8 Process=304 Processes=2448 pages=256
free: 8/8
```

笔者用的是 x86-64 Linux 的 Clang，您拿别的编译器编出来的大小可能跟笔者不一样。咱们就拿眼前的结果来算。您从 `trap.hpp` 数起，数组里的每一项都按一个寄存器大小去数，连同存内核栈地址的位置在内，前面一共留了 32 个位置。咱们再算上后面的 `pc`，就有 33 个 `uintptr_t` 了。笔者这里一个 `uintptr_t` 有 8 个字节，所以 33 乘以 8 正好是 264。

您可能要问，`x0` 的值明明永远是零，咱们何必替它留个位置？您看看 `Context` 的第一个成员叫什么。咱们把内核栈指针搁在那里，后面通用寄存器在数组里的偏移便还能按寄存器编号算。

咱们再算大一点的 `Process`。笔者这里的 `long` 占 8 字节，状态占了一个字节，再加上 16 字节的名字。您拿计算器把它们跟 `Space`、`Context` 加一加，怎么才 297 呀？您不妨在刚才的 `main` 里再打一回 `alignof(Process)`，看看数组里下一个 `Process` 的起点要对齐到几字节。笔者用的布局里每条记录末尾还留了七个字节。所以咱们算进程表的大小得拿 304 乘以 8，加上 `cursor_` 和 `next_pid_` 占的地方，正好就有 2448 字节了。

这里最叫笔者在意的倒是最小的那个数。`Space` 的大小只有 8 字节，难道咱们给它装了好几页程序以后，它在数组里的位置就要挤得下好几页吗？您看看它里面的 `root_`，咱们把根页表的指针留在对象里，真正的页表和用户数据都从页池借。将来不管给它挂了多少页，旁边保存的寄存器都不必往后挪。等会儿您可以在装载前后各打印一遍 `sizeof(Process)` 和 `available()`，猜猜变的是哪个数字？

在 Ubuntu 的 `main` 里放个两千多字节的局部对象，咱们可能不会多想。不过搬到内核里，咱们给启动栈留多大地方，是自己在链接脚本和启动代码里安排的。您要是嫌八条记录不够，想在 `kProcessCount` 的值后面添两个零，请您也把表的大小再算一回。等会儿咱们还要在同一条内核调用路径里准备临时的 `Process`，让装载器解析 ELF 也要用到栈上的地方。页池里空着的有 256 页，难道咱们的内核栈也有 256 页可以用吗？

现在请您回头看一眼 `kPrograms[0].image`。上回咱们只有一个 `hello`，这回还要把 `worker` 也放进应用的列表里，谁排在前头可就有关系了。等咱们[按名字找出想运行的程序](./02-spawn.md)，您就能试试同一个程序跑两回是不是真能各占一条记录了。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="Linux man-pages" title="getpid(2)" url="https://man7.org/linux/man-pages/man2/getpid.2.html" />
<ReferenceItem :id="2" author="MIT 6.1810" title="Lecture 11: Thread switching" url="https://pdos.csail.mit.edu/6.828/2023/lec/l-threads.txt" />
<ReferenceItem :id="3" author="Linux man-pages" title="proc_pid_exe(5)" url="https://man7.org/linux/man-pages/man5/proc_pid_exe.5.html" />
</ReferenceCard>
