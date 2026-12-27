---
title: "一亿轮循环，另一个程序要等多久？"
description: "在第八站的内核上同时准备好 busy 和 mark，查一查循环里的指令，再给 busy 加一次 Yield 做对照。"
chapter: 9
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

# 一亿轮循环，另一个程序要等多久？

咱们在[第八站收退出码](../ch08-wait/05-reap.md)的时候，写过这么一句话：

```cpp
const long kHello = Spawn("hello");
```

您要是把这句话念成“运行一下 `hello`”，那笔者可就要追问了。等咱们拿到了 `kHello`，`hello` 里面的第一条指令执行了没有？

咱们沿着 `Spawn` 找到 `Processes::spawn`，临走前它调了一次 `publish`，把进程表里的一个位置改成了 `kReady`，接着就把编号还给了调用者。您再回到 `Kernel::system_call` 里看处理 `kSpawn` 的分支，父进程的状态还是 `kRunning`。上回是咱们自己在后面添了一次 `Yield`，`hello` 才赶在父进程等它之前跑了起来。

那咱们就趁父进程还在运行，让它再调一回刚写好的 `Spawn`。等两个子进程都准备好了，父进程才去等头一个创建的子进程。笔者想让头一个算得稍微久一点儿，看看排在后面的那个能不能赶在它算完以前就往串口上写一行字。

## 咱们给这个循环留个头尾

请您打开 WSL 里的 Ubuntu 终端，回到第八站写完的工程。咱们再让原来的测试跑一遍，尤其看看末尾的 `wait: reaped once` 还在不在。上回咱们试过等错了子进程会怎么样。要是您还留在 `lab/wait-errors` 里，可别在实验用的副本里接着写。

```bash
cd ~/cppos-lab/mine
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-08 --target check
tail -n 6 build-08/kernel.elf.serial.log
nano user/diagnostics/busy.cpp
```

咱们在新文件里写这样一个 C++23 程序。跟上回的 `worker` 一样，咱们写的是 `Main`，负责把返回值交给 `Exit` 的那段启动代码还在 `boot/user.cpp` 里。您写完按 `Ctrl+O` 保存，回车确认了文件名再按 `Ctrl+X` 就能回到终端了。

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    constexpr unsigned kIterations = 100'000'000;
    volatile unsigned  progress    = 0;
    Print("busy: begin\n");
    for (unsigned i = 0; i < kIterations; ++i) {
        progress = i + 1;
    }
    Print("busy: end\n");
    return progress == kIterations ? 0 : 1;
}
```

笔者故意没写死循环。要是程序永远也跑不到末尾的 `Print`，咱们光看一行 `busy: begin`，怎么分得清是程序还在算，还是内核出了毛病？现在咱们知道最后一轮的 `i` 是 `99'999'999`，咱们给它加上 1，再写回去就正好是一亿了。万一最后读出来的 `progress` 不对，咱们还能靠上一站写的 `Wait` 把这个错误带回来。

您大概会嫌这个 `progress` 有点多余。咱们从头到尾都在写同一个变量，下一回立刻就把上一回的值盖掉了，那咱们直接给它赋个一亿不就完了？麻烦就在这儿，编译器也可以这么想！咱们给 RISC-V 程序开了 `-O2`，如果只关心最后那个普通整数的值，就没法要求编译器替咱们保留前面那么多次写入。

所以笔者在 `progress` 前面加了 `volatile`。按 C++23 的可观察行为来讲，咱们通过这样的表达式访问 `volatile` 对象，编译器就不能随便省掉前面的写入。至于编译器挑了哪个寄存器来放循环变量，往回跳一趟到底安排了几次写入，您还得看编出来的指令。咱们一会儿就去找找。<RefLink :id="1" preview="C++ 的 as-if 规则对 volatile 访问的要求，本文用 C++23。" />

::: warning
咱们没有拿 `volatile` 在两个进程之间传消息。`progress` 就在 `busy` 自己的栈上，另一个进程压根儿用不着知道它的值。您要是以后写多线程程序，可别拿这个限定符代替线程间的同步。
:::

## 谁去启动这两个程序？

请您再敲 `nano user/diagnostics/mark.cpp`。咱们给同伴取名 `mark`，好让您一眼看出串口上的字出自谁。它只要进了 `Main` 就可以打印了，用不着等 `busy` 的通知。

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    Print("mark: running\n");
    return 0;
}
```

要是您现在顺着上回 `parent` 的写法，创建了 `busy` 就紧跟着 `Wait`，等拿到了退出码才去创建 `mark`，那咱们不跑都知道结果了。因为 `busy` 正忙的时候，进程表里连 `mark` 的名字都还没有，咱们去哪里找一个能运行的 `mark` 呢？

咱们另外写一个 `user/diagnostics/test.cpp`，专门做这回的实验。请您留意下面两次 `Spawn` 和头一次 `Wait` 的次序。

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    const long kBusy = Spawn("busy");
    if (kBusy < 0) {
        Print("test: cannot start busy\n");
        return 1;
    }
    const long kMark       = Spawn("mark");
    const long kBusyStatus = Wait(kBusy);
    if (kMark < 0 || Wait(kMark) != 0 || kBusyStatus != 0) {
        Print("test: child failed\n");
        return 1;
    }
    Print("test: both children exited\n");
    return 0;
}
```

您看，哪怕第二次 `Spawn` 失败了，咱们也已经有了一个活着的 `busy`。所以咱们等它退出了才去检查 `kMark`，退出码就存在刚写的 `kBusyStatus` 里。如果拿到的 `kMark` 是负数，后面的 `Wait(kMark)` 就不用做了。要是创建成功了，咱们还得等到 `mark` 退出，确认两份退出码都是零才打印成功的消息。

这儿有个挺容易看走眼的地方。咱们写的 `Wait(kBusy)` 只要求 `test` 等 `busy`，跟旁边的 `mark` 一点关系都没有。您翻一下 `Processes::wait`，它把调用者的 `waiting_for` 改成了孩子的编号，接着改的也是调用者的 `state`。要是 `mark` 比 `busy` 更早退出了，上一站留着退出码的那个 `kZombie` 正好用得上。

笔者还想保留原来检查 `37` 和重复等待的代码。请您打开 `user/diagnostics/parent.cpp`，在包含头文件的那行下面加上 `run_child`，再到 `Main` 的末尾调它。下面是改完的整个文件，前面两次等待的条件您不用重敲。

```cpp
#include "user/runtime/runtime.hpp"

namespace {
bool run_child(const char* name, const char* args = "", long expected = 0) {
    const long kPid = Spawn(name, args);
    return kPid > 0 && Wait(kPid) == expected;
}
}

int Main([[maybe_unused]] const char* args) {
    constexpr long kChildStatus = 37;
    const long     kChild       = Spawn("worker", "child");
    if (kChild < 0 || Wait(kChild) != kChildStatus || Wait(kChild) != -1) {
        return 1;
    }
    Print("wait: status 37\n");
    const long kHello = Spawn("hello");
    if (kHello < 0 || Yield() != 0 || Wait(kHello) != 0 || Wait(kHello) != -1) {
        return 1;
    }
    Print("wait: reaped once\n");
    if (!run_child("test")) {
        return 1;
    }
    return 0;
}
```

怎么刚说不能建一个就等一个，笔者又写了个建完就等的函数？您看看这里传进去的名字，是 `test` 呀。`parent` 在这里等的只有 `test`，至于它的两个孙进程，这回咱们得让它们自己的父进程 `test` 去等。要是您在这里调了 `run_child("busy")`，等它返回了才调 `run_child("mark")`，那 `mark` 又得等到 `busy` 退出才有机会创建了。

## 让第八站的内核运行新程序

请您打开 `cmake/rv64.cmake`，在 `cppos_image` 里找到列举用户程序的 `foreach`。咱们把循环开头的文件清单换成下面这几行，您看到 `worker.cpp)` 就可以停了。循环体和后面的 `endforeach()` 都保留。您别把参考工程里的整个脚本拿来用，里面还列着咱们没写的定时器驱动。

```cmake
    foreach(source IN ITEMS
            user/diagnostics/busy.cpp
            user/commands/hello.cpp
            user/diagnostics/mark.cpp
            user/diagnostics/parent.cpp
            user/diagnostics/test.cpp
            user/diagnostics/worker.cpp)
```

这些名字是按字母排的，您看 `busy` 都排到 `parent` 前头去了。可咱们开机运行的头一个程序仍然是 `parent`。因为这里决定的是哪些文件编成独立的用户程序，也就决定了 `find_image` 能找到哪些名字。您想知道执行的次序，还得看内核启动了谁，后面又是谁调了 `Spawn`。

咱们在 Ubuntu 终端里新建 `build-09`。为了以后能把两份输出放在一起看，笔者在这里直接把 QEMU 的命令写出来了。`-smp 1` 让里面的系统只有一个硬件执行线程，咱们暂时管它叫一个处理器。`-icount` 这一项沿用自动测试的设置，让模拟的时间跟运行过的指令数一起走，到了[对照两份串口记录](./04-round-robin.md)的时候咱们再细看。<RefLink :id="2" preview="QEMU 的 -smp 和 -icount 参数。" />

要是您上回自己指定了 OpenSBI 的文件，咱们这次配置新目录也得带上 `-DCPPOS_SBI`，等号后填原来的绝对路径。后面咱们在副本里新建目录也一样。要是咱们直接运行 QEMU，请您把 `-bios default` 里的 `default` 换成同一个绝对路径。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-09 -G Ninja -DBUILD_TESTING=ON
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tee build-09/coop.log
```

笔者这次拿第八站的内核加上这几个用户程序，串口末尾是这样的。

```text
child: running
child: resumed
wait: status 37
hello from user
wait: reaped once
busy: begin
busy: end
mark: running
test: both children exited
all processes reaped, free pages: 256
```

您看，`mark` 还真等到 `busy` 打完了第二行才有动静。可是 `busy` 刚开始就调了一次 `Print`，那不也得进内核吗？咱们翻到 `user/runtime/runtime.cpp`，这里的 `Print` 是通过 `Write` 把字符串交给内核的。

请您再打开 `kernel/core/dispatch.cpp`。您顺着 `kWrite` 这个分支往下看，咱们把写了多少个字节填回了 `args.first`，可进程的 `state` 动都没动。等咱们回到 `run_slice`，原来的进程还处在 `kRunning`，所以又带着原来的上下文调了 `RunUser`。

要是您看到了 `wait: reaped once`，却没见到后面的 `busy: begin`，咱们就去看看生成的文件。请您打开 `build-09/kernel-programs/images.S`，咱们来找找有没有 `name_test` 和 `name_busy`。要是连 `test` 都漏掉了，`parent` 的 `run_child` 就已经失败了，咱们自然也看不到 `test` 自己报错。如果看到了 `test: cannot start busy`，那就说明 `test` 已经跑起来了，您可以从 `busy` 这个名字往下查。

## 这一亿轮到底在执行什么？

请您在刚才的终端里把 `busy.elf` 反汇编出来。这里咱们得找单独的用户程序，内核里嵌进去的是一份数据，您要是只看内核自己的代码段，就看不到这个循环了。

```bash
llvm-objdump -d --no-show-raw-insn build-09/kernel-programs/busy.elf | tail -n 24
```

笔者这里用 Clang 23.1.7 编出来的循环只占了下面几行。您在 Ubuntu 24.04 用的是第一站装的 Clang 20，寄存器和指令地址都可能跟笔者的不同。咱们找一条往低地址跳的分支，再往回看看它跳到了哪里。

```text
1009e:       sw      a0, 0x4(sp)
100a0:       addiw   a0, a0, 0x1
100a2:       bne     a0, a1, 0x1009e <.text+0x9e>
```

您从 `0x1009e` 往下看，`sw` 把 `a0` 的低四个字节写到栈上，接着 `addiw` 把 `a0` 里的数加一。到了 `bne`，只要 `a0` 和 `a1` 里的数还不相等，处理器就回到循环开头的 `sw` 再写一次。您在这几行里找不到 `ecall`，连调别的函数的指令也没有。上回写得好好的 `Processes::next()`，这会儿谁去调用它呀？

## 假如笔者把 volatile 去了呢？

咱们刚才看到了往回跳的分支。要是换成了普通的 `unsigned`，编译器到底会不会替咱们省事儿？这个问题笔者不想光靠猜，正好手里有能跑的程序，咱们就拿同一个编译器再试一次。

请您在 `lab` 里另开一个目录。这回咱们只带源码过去，原工程编出来的 `busy.elf` 还得留着做比较。如果您已经用过了 `busy-loop`，记得给下面的副本换个名字。

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/busy-loop && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/busy-loop/
cd ~/cppos-lab/lab/busy-loop
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano user/diagnostics/busy.cpp
```

请您找到定义 `progress` 的那一行，只去掉前面的 `volatile`。改完以后您看到的就是 `unsigned progress = 0;`，别的地方都不动。尤其是末尾读 `progress` 判断结果的那一句，笔者还特地把它留着了。要是把它也删了，咱们就光顾着给 `progress` 赋值却从来不读它，您可能连前面的编译都过不了。

```bash
cmake -S . -B build-09 -G Ninja -DBUILD_TESTING=ON
cmake --build build-09 --target kernel
llvm-objdump -d --no-show-raw-insn build-09/kernel-programs/busy.elf | tail -n 14
```

请您从靠近末尾的 `ret` 往上找，笔者这里两次 `jalr` 跳去的地方都是 `0x1002e`。咱们原来的两次 `Print` 都还在，可中间剩下的地方好像不太够放一个循环了。

```text
1008e:       jalr    -0x5c(ra) <.text+0x2e>
10092:       auipc   a0, 0x0
10096:       addi    a0, a0, 0x18
1009a:       auipc   ra, 0x0
1009e:       jalr    -0x6c(ra) <.text+0x2e>
100a2:       li      a0, 0x0
```

第一回打印返回的地方就在 `0x10092`。咱们借着 `auipc` 和 `addi` 算出了另一个字符串的地址，放到了 `a0` 里面。接下来又去调了打印函数，等打印完了，直接往 `a0` 里面填了个零。您看，连末尾判断两个数相不相等的代码都没了。因为每一轮写进去的都是 `i + 1`，只要循环按咱们写的次数结束，`progress` 的值就一定是一亿。

您编出来的指令要是跟笔者不同，倒也不用为了把循环去掉而特意去换编译器。这个实验想问的是，源代码里明明写了一亿次，咱们能不能据此断言处理器忙了一亿轮？光笔者手里这回的结果，就已经不敢这么讲了。请您把副本里的 `volatile` 加回来，再跑一遍上面的构建和反汇编命令，看看原来的分支回来了没有。

## 改成等 mark，能不能让它早点运行？

笔者还想试个不用改 `busy` 的办法。既然 `test` 等的是 `busy`，那咱们让它改等 `mark`，内核会不会照顾一下父进程的要求？请您留在刚才的副本里打开 `user/diagnostics/test.cpp`。咱们从定义 `kMark` 的那一行开始换，往下找到打印 `test: child failed` 的那个 `if`，一直换到它的右花括号为止。后面打印成功消息的部分不变。

```cpp
    const long kMark       = Spawn("mark");
    const long kMarkStatus = kMark < 0 ? -1 : Wait(kMark);
    const long kBusyStatus = Wait(kBusy);
    if (kMarkStatus != 0 || kBusyStatus != 0) {
        Print("test: child failed\n");
        return 1;
    }
```

```bash
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tail -n 5
```

笔者这边看到的仍然是 `busy: end` 在 `mark: running` 前面。咱们去看 `next()` 用来挑进程的那个 `if`，里面哪儿读过父进程的 `waiting_for` 呀？它只找就绪的进程，遇到 `busy` 就返回了。您改了等待的对象，改变的倒是 `busy` 退出时的去处。因为 `test` 这时要的还是 `mark` 的结果，咱们只能把 `busy` 的退出码临时留在表里。等 `mark` 跑完了叫醒 `test`，后面紧跟着的 `Wait(kBusy)` 才把原来留下的零取走。

您要是觉得分不清到底谁在等谁，可以拿张纸写下 `test`、`busy` 和 `mark` 的名字。咱们从调用 `Wait` 的进程画一根箭头到它等的那个进程，等拿到了退出码就把箭头擦掉。您会发现，哪怕两次实验里箭头的方向都变了，创建两个孩子的顺序可从来没变过。

要是您以后想再做一遍，请按前面的 `test.cpp` 把副本里的等待次序也恢复。咱们现在敲 `cd ~/cppos-lab/mine` 回原工程，您可以用 `pwd` 确认一下，别让刚才的改动跟着进了后面的实验。

## 咱们自己让出一回处理器

咱们到了这里，其实已经有两个办法能让 `mark` 早些打印了。您可以把创建两个孩子的顺序反过来，也可以把 `busy` 的循环次数改小。笔者不想这样改，因为咱们想查的是 `busy` 已经开始算了，另一个就绪的程序还有没有机会运行。要是您把 `mark` 排在前面，等 `busy` 跑起来的时候，`mark` 早就退出了。要是缩短了循环，咱们顶多让 `mark` 少等一会儿，等的仍然是 `busy` 退出。

那咱们就从上一站 `worker` 的办法试起。您再打开 `user/runtime/runtime.cpp`，看看 `Yield` 的定义。怎么连个参数都没有呢？笔者一开始特地没往这里填个目标进程编号，因为写 `busy` 的时候，咱们连 `mark` 有没有创建成功都不知道。知道这件事的是它们的父进程。至于还有哪些就绪的进程可以跑，咱们在内核里已经有了进程表，让内核自己去找就行了。

等会儿咱们还要看 `busy: end` 会不会出现。假如只看到了 `mark` 的打印，原来的程序却再也回不来，咱们也只知道处理器已经让出去了。您想想，要是咱们把 `Yield` 换成 `Exit(0)`，不也能让 `mark` 跑起来吗？可一亿轮只算了一半，连父进程拿到的零也跟着失去了原来的意思。所以咱们得把开头和末尾的两次打印一起留下。

请您打开 `user/diagnostics/busy.cpp`，找到循环里的 `progress = i + 1;`。咱们紧跟着这次赋值加上下面几行，别写到循环的花括号外头去了。然后重新敲下面的构建和运行命令，原来的 `coop.log` 咱们留着不动。

```cpp
        if (i == kIterations / 2) {
            Yield();
        }
```

```bash
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tail -n 5
```

```text
busy: begin
mark: running
busy: end
test: both children exited
all processes reaped, free pages: 256
```

您看，咱们连一行内核代码都没动，`mark` 就进来了。因为 `busy` 调了 `Yield` 主动把处理器让出来，咱们才有机会回到 `next()`，去找后面准备好的进程。咱们管原来的办法叫合作式调度。要是正在运行的程序不肯让出处理器，咱们就只能等它阻塞或者退出了。

请您把刚添的整个 `if` 删掉。上面那组构建和运行命令咱们再敲一遍，看看 `mark` 是不是又回到了 `busy: end` 后面。笔者特地请您改回来，是因为下回咱们再看到 `mark` 插在中间，光凭这几行字还真分辨不出是谁让它进来的。下一篇咱们就[给内核约一个十毫秒以后的时刻](./02-deadline.md)，到时候就算 `busy` 不调 `Yield` 也得停一停了。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="The as-if rule" url="https://en.cppreference.com/w/cpp/language/as_if.html" />
<ReferenceItem :id="2" author="QEMU Project" title="System Emulation: Invocation" url="https://www.qemu.org/docs/master/system/invocation.html" />
</ReferenceCard>
