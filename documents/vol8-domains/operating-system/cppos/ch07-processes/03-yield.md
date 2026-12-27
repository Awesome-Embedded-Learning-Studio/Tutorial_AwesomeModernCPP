---
title: "调用 Yield，把处理器让给别人"
description: "把用户的 Yield 请求交给内核，用两次模拟调用观察保存的返回值、指令地址和进程状态。"
chapter: 7
order: 3
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 调用 Yield，把处理器让给别人

[上回](./02-spawn.md)咱们把两个进程都准备好了。笔者想让 A 写一句 `A: running`，等 B 也打过招呼了，再轮到 A 写自己的第二句 `A: resumed`。您说咱们把上回那个写控制台的函数改一改，每打印完一回就换个进程跑怎么样？

您别急着改，咱们算一算一行字要调几次打印。第一个字母是咱们从用户栈上拿到的参数，后面的几个字才是程序里写好的字符串。要是您在用户程序里这么写：

```cpp
Print(args);
Print(": running\n");
```

您看头一回写完的时候，串口上才只有一个 `A` 呀！这时候您要是让另一个进程进来，它也写了个 `B`，等咱们再回来补上冒号，您看到的第一个冒号前面都挤了两个字母了。何况咱们在上一站还规定了单次写入的长度，您要是给 `Print` 一个长字符串，光这一次 `Print` 就可能得分好几回请内核帮忙了。

## 把愿意停下来的地方留给程序自己选

笔者想把让出处理器的动作单独写成一个函数，名字就叫 `Yield` 好了。您在两次 `Print` 都结束以后才调用它，咱们就到这儿停一停。等下一回轮到您，用户程序看见的还是一次普普通通的函数返回，拿到的返回值是 0。至于中间让谁跑了，甚至有没有别的进程可选，咱们写用户程序的时候都不用替内核操心。

您在 Linux 的手册里也能找到 `sched_yield` 这个名字。咱们只借它主动让出处理器的意思，Linux 里还得看线程具体用的调度策略，您不能靠在两个 Ubuntu 程序里各写一次 `sched_yield`，就要求它们按咱们这回的次序打印。<RefLink :id="1" preview="Linux 手册说明了 sched_yield 和调度策略的关系，也提到可能再次选回自己。" />

咱们回到 WSL 的 Ubuntu 终端，把用户程序请求让出处理器的办法写出来。笔者还想顺便给 `GetPid` 留个号，等程序恢复了就能问问内核，我还是刚才那个进程吗？

```bash
cd ~/cppos-lab/mine
nano kernel/abi/syscall.hpp
```

您保留开头的头文件和 `#pragma once`，把原来的 `Call` 枚举补成下面这样。这里 `kGetPid` 的 2 是请求的号码，可别把它和第二个进程的 2 号弄混了。哪怕咱们让第一个进程来问，发出的请求也得是 2 号。

```cpp
enum class Call : uintptr_t {
    kWrite   = 0,
    kExit    = 1,
    kGetPid  = 2,
    kYield   = 3,
    kInvalid = UINTPTR_MAX,
};
```

您敲 `nano user/runtime/runtime.hpp`，在 `Exit` 的声明下面添加两行。咱们不用从用户程序传一个进程号进去，因为内核接到请求的时候就知道刚才运行的是谁。

```cpp
long GetPid();
long Yield();
```

然后咱们打开 `user/runtime/runtime.cpp`，紧跟在 `Exit` 的右花括号后面写下面两个函数。您写完了，下面原来的 `Print` 还留着。

```cpp
long GetPid() {
    return rv64::Invoke(Call::kGetPid);
}

long Yield() {
    return rv64::Invoke(Call::kYield);
}
```

您往 `kernel/device/rv64/cpu.hpp` 里翻一翻，`Invoke` 后面的几个参数都给了默认值，所以咱们只填了请求号。再找一下 `kernel/device/rv64/cpu.S` 的开头，真正让用户程序停下来的指令就在这里：

```asm
EnvironmentCall:
    mv a7, a3
    li a6, 0
    ecall
    ret
```

咱们在 C++ 里调用 `EnvironmentCall` 的时候，传进去的第四个参数才是请求号，所以它到了 `a3`。等运行到了 `ecall`，前面的 `mv` 已经把它放到了 `a7`。您再读一遍这几行跟上回一模一样的汇编，哪里写了是哪个进程要让出处理器？又有哪一行写了第二个进程的地址？

## 给谁填返回值？

您回到第六站的 `boot/kernel.cpp` 看看，咱们以前有个十分省事的写法，`auto& args = context.args`。那时咱们手里只有一份 `context`，怎么填都不会认错人。现在咱们要是打算切到 B 去，A 调用 `Yield` 要返回的那个 0 还往哪里搁？

咱们从请求进来的时候往下走。CPU 因为用户态的 `ecall` 进了内核，汇编已经把当时的寄存器往 A 的 `Context` 里存好了。咱们在 C++ 里看见的 `context.args.first` 就是那一刻的 `a0`。等咱们下次要进用户态了，汇编还要从选中进程的 `Context` 把寄存器装回去。既然 A 再运行时还得来自己的 `Context` 取数，咱们趁 A 还在手里，直接把 A 留下的 `a0` 改成 0 就行了。至于什么时候才装回处理器，咱们可以等等再决定。

您敲 `nano kernel/core/dispatch.cpp`，找到上回 `find_image` 所在的匿名命名空间。咱们在它结束以后添上下面的成员函数。原来 `run_image` 里判断请求号的几句，咱们这回集中放在这里，等启动入口换过来就不用留两份了。

```cpp
void Kernel::system_call(Process& caller) {
    auto&               args      = caller.context.args;
    constexpr uintptr_t kExitMask = UINT8_MAX;
    caller.context.pc += rv64::kEcallBytes;
    switch (args.call) {
    case Call::kExit:
        Require((args.first & kExitMask) == 0, "worker failed");
        tasks_.finish(caller);
        return;
    case Call::kWrite:
        args.first = WriteConsole(caller.space, args.first, args.second);
        return;
    case Call::kGetPid:
        args.first = caller.pid;
        return;
    case Call::kYield:
        args.first   = 0;
        caller.state = State::kReady;
        return;
    case Call::kInvalid:
        break;
    }
    args.first = UINTPTR_MAX;
}
```

这里笔者最怕自己顺手漏掉一个字符，就是 `auto&` 的 `&`。您要是把它写成了 `auto args`，那就复制了一份 `Arguments` 给局部变量。咱们往局部变量里填了 0，函数返回以后它自己倒没了，留下来的 `caller.context` 里还是旧数。更麻烦的是，`Yield` 本来就没什么参数，咱们的 `Invoke` 把第一个参数默认填成了 0，您光看这一次调用，哪里分得清那个零到底是谁写的？

您再看 `kWrite` 的分支，咱们用的也是 `caller.space`。用户交进来的地址得在自己的地址空间里查。还记得咱们刚才拿两个相等的栈指针读字符串吗？您要是提前换成了 B 的地址空间，地址检查倒是可能通过，可读出来的字母是别人的。

要是用户问的是进程号，咱们直接从调用者的记录拿 `pid`。您留意 `kWrite` 和 `kGetPid` 都没动 `state`。到了 `kYield`，咱们才多做一步，把原本正在运行的调用者改回就绪。您可别把它标成空位，A 的第二句还没说呢。咱们只是让它停一会儿，它自己的栈页还得留着。

咱们碰到 `Exit` 才真的结束这次运行。为了知道用户程序有没有报错，笔者拿 `UINT8_MAX`，也就是低八位全是 1 的掩码，取出退出值的低八位来跟 0 比。您现在只要知道用户程序返回 1 就会走到 `worker failed`，回收用的 `finish` 等咱们写到退出那儿再补。没认出来的调用号，咱们把 `UINTPTR_MAX` 写回去，沿用上回用户侧读到 `-1` 的约定。

## 这四个字节什么时候加？

等咱们再选中 A，该从哪条指令接着跑呢？您回到 `system_call` 的开头看看，咱们还没问它想办什么事，就已经改了 `pc`：

```cpp
caller.context.pc += rv64::kEcallBytes;
```

RISC-V 在处理这次异常的时候，留给咱们的 `sepc` 指向引发异常的 `ecall` 本身。咱们的汇编把它保存到了 `pc`，这会儿用户程序可还没执行到紧跟着的 `ret`。所以咱们要跨过占四字节的 `ecall`，把下回执行的位置改成 `ret` 的地址。您要是想等选好下一个进程再加，手上拿的可能已经是第一次运行的 B 了。您给 B 加了 4，A 还留在原来的 `ecall` 上，B 倒从入口往后跳了四个字节。<RefLink :id="2" preview="ECALL 发生异常时，接收异常的特权级保存的是 ECALL 自身的地址。" />

::: warning 咱们还得检查进内核的原因
您别在每回 `RunUser` 一返回就随手加 4。只有确认了原因是用户态的 `ecall`，咱们才调用 `system_call`。等以后碰上了时钟中断，咱们可没有一条已经办完的 `ecall` 要跳过去。即便都是用户程序里的指令，您看咱们用的 RV64IMAC 还有两字节的压缩指令呢。
:::

## 不启动 QEMU，咱们能看到准备好的返回值吗？

笔者想专门测测刚才那个 `&`。这回咱们故意在保存的 `a0` 里塞一个不相干的 99，再假装用户程序问了一次自己的编号，紧接着又请求让出了处理器。您敲 `nano ~/cppos-lab/lab/yield.cpp`，把下面的程序放在实验目录里，千万别把它加进内核的 CMake 配置。

```cpp
#include "kernel/core/dispatch.hpp"
#include "kernel/drivers/console.hpp"
#include "kernel/drivers/output.hpp"
#include <cstdio>
#include <cstdlib>

void Processes::finish(Process&) { std::abort(); }
long WriteConsole(const Space&, uintptr_t, size_t) { std::abort(); }

void Kernel::run(const char*) {
    Process a{};
    a.pid = 1;
    a.state = State::kRunning;
    a.context.pc = 0x2000;
    a.context.args.first = 99;
    a.context.args.call = Call::kGetPid;
    system_call(a);
    std::printf("running=%d pc=%#lx a0=%lu\n", a.state == State::kRunning,
                a.context.pc, a.context.args.first);
    a.context.args.call = Call::kYield;
    system_call(a);
    std::printf("ready=%d pc=%#lx a0=%lu\n", a.state == State::kReady,
                a.context.pc, a.context.args.first);
}

int main() {
    Kernel{}.run("");
}
```

咱们借用了还没在工程里实现的 `Kernel::run`，这样就能从成员函数里调私有的 `system_call`，不用把它改成公开的。这里的 `0x2000` 是笔者挑的试验数字，咱们没有在那个地址真的放两条指令。您看开头的两个 `abort`，咱们这回既不退出也不打印用户交来的文字，所以 `finish` 和 `WriteConsole` 都不该有人调用。笔者临时给它俩各写了个一调用就中止的实现，万一走错了分支就能当场停下来。

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined \
  ~/cppos-lab/lab/yield.cpp kernel/core/dispatch.cpp \
  kernel/memory/{pages,space}.cpp test/poison.cpp -o ~/cppos-lab/lab/yield
~/cppos-lab/lab/yield
```

```text
running=1 pc=0x2004 a0=1
ready=1 pc=0x2008 a0=0
```

头一行的 1 有两个意思。您看最左边，咱们问的是还在运行吗？打印出来的 1 表示条件成立。最右边才是 `GetPid` 交回的 1 号。第二行咱们换了个问法，眼下就绪了吗？这回状态也改对了，寄存器里还给自己留好了 0。您可以只在实验文件里把 `a.pid` 改成 17，重新编译以后看看是哪一个 1 跟着变了。

## 故意把引用写成一份副本

刚才笔者说漏了 `&`，咱们不一定看得出来。这回您不用改正在写的内核，把眼下的处理函数另外存到实验目录去。咱们重编的时候也只换掉命令里的一个文件名，编出来的程序另取名字，这样您可以把前后两个版本挨着跑。

```bash
cd ~/cppos-lab/mine
cp kernel/core/dispatch.cpp ~/cppos-lab/lab/by-value.cpp
nano ~/cppos-lab/lab/by-value.cpp
```

您用 `Ctrl+W` 搜 `caller.context.args`，在等号左边只删掉 `auto` 后面的 `&`。别把函数参数 `Process& caller` 也改掉了，咱们还得靠它直接改到进程记录。保存以后您照着下面编译：

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined \
  ~/cppos-lab/lab/yield.cpp ~/cppos-lab/lab/by-value.cpp \
  kernel/memory/{pages,space}.cpp test/poison.cpp -o ~/cppos-lab/lab/by-value
~/cppos-lab/lab/by-value
```

```text
running=1 pc=0x2004 a0=99
ready=1 pc=0x2008 a0=99
```

您把两份结果摆到一起，左边的状态对了，中间的指令地址也对了，偏偏右边两个数都成了 99。咱们顺着赋值的左边读读，改指令地址用的是 `caller.context.pc`，改状态用的是 `caller.state`。这两句仍然沿着 `caller` 找到原来的对象。只有给返回值赋值的那几句换了条路，写进了局部变量 `args` 里。您要是在内核里给 `args.first` 赋值以后立刻把它打印出来，甚至还会看到正确的值。可咱们要查的是等函数返回，下一回恢复寄存器的时候，到底还能读到什么。所以笔者把打印放在了函数外面。

您还可以让这个试验更接近用户程序刚进来的样子。把 `yield.cpp` 里的 99 改成 0，重新编译错误的版本，第二行是不是看着又对了？咱们没修任何地方，只不过写错地方的返回值刚巧跟原来的值相等罢了。等您把 `yield.cpp` 改回去，出错的 `by-value.cpp` 就留在实验目录里，往后咱们的正式工程仍旧编译 `kernel/core/dispatch.cpp`。

您在 `yield.cpp` 里找找，刚才那个 99 是咱们写进 `a.context.args.first` 的。它就是此刻处理器里的 `a0` 吗？咱们眼下用的是 Ubuntu 上的普通 C++ 对象，连它存放的地址都跟将来 QEMU 里的内核无关。您可以把这个试验看成刚才汇编已经替咱们把寄存器存好以后，单独调用中间的 C++ 函数。它能查出咱们有没有改对内存里的数，至于汇编能不能按同样的位置把数装回来，还得等用户程序真的用上这个结果才知道。

## 真让每次打印都换人试试看

前面咱们猜了一回，把打印当作让出处理器的机会，字母会不会挤在一起？眼下的主机试验连 `WriteConsole` 都故意没实现，当然没法拿它来验证。笔者拿第七站跑通的内核做了一回，您等[有了独立的实验副本](./06-reap.md)以后也可以跟着改。

请您打开副本里的 `kernel/core/dispatch.cpp`。咱们找到 `kWrite` 分支，等 `WriteConsole` 返回了就把调用者改回就绪，原来给 `kYield` 写的几行都不动。

```cpp
case Call::kWrite:
    args.first = WriteConsole(caller.space, args.first, args.second);
    caller.state = State::kReady;
    return;
```

咱们在副本里重新跑一回，笔者这儿打出来的几行字有点奇怪：

```bash
cmake --build build-07 --target run
```

```text
AB: running
: running
AB: resumed
: resumed
all processes reaped, free pages: 256
```

您拿手遮住第一行的 B，后面是不是刚好拼出 A 原来要写的那句话？为了弄清它怎么挤进来的，咱们把正在发生的事再放慢一点。A 调用 `Print(args)` 的时候，内核拿到了一个字节，写完就把 A 改回了就绪。等 B 拿到了处理器，它也照着自己的参数写了一个字节。您看，两个进程传进来的参数都没有换错，内核也没少打哪个进程的字母。

可 A 交的头一串字符里没有换行。等 A 回来调用第二个 `Print` 的时候，冒号前面就已经有两个字母了。等 B 也要补上自己的后半句，A 的换行符已经让它从新的一行开始写。即便咱们让每一次 `Write` 都把整段写完才交出去，也不能保证相邻的两次 `Write` 中间不会插进别人。您以后要是打算靠这个办法让多行输出不互相打扰，还得想想怎样把本来就应该一起输出的字节一次交给内核。

这里笔者只给普通的 `Write` 添了一句改状态的代码，原来的 `Yield` 还是会照常让出处理器，您可别拿这次输出去对照原本的启动测试。试验做完了，您在副本里删掉刚加进 `kWrite` 的那一句就好，别把 `kYield` 里面相同的一行也删了。

如果您做到第四篇又回来重新编译模拟调用的程序，可能会看到链接器报 `Kernel::run` 重复定义的错误。因为咱们后面要给它写真的实现，这个小试验只适合眼下的工程。您把这回编好的 `~/cppos-lab/lab/yield` 留着就行，后面用真实的用户程序接着验证。

您再看咱们在 Ubuntu 里写的模拟程序，明明只建了一个 A，它也照样把状态改回了就绪。那咱们要是在进程表里也只放一个 A，接下来轮到谁跑？咱们让 `cursor_` [顺着空位绕一圈](./04-round-robin.md)，看看还能不能找到刚才让出处理器的 A。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="Linux man-pages" title="sched_yield(2)" url="https://man7.org/linux/man-pages/man2/sched_yield.2.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Machine-Level ISA: Environment Call and Breakpoint" url="https://docs.riscv.org/reference/isa/v20260120/priv/machine.html" />
</ReferenceCard>
