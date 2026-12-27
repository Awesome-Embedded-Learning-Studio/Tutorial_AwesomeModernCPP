---
title: "父进程已经在等了，谁把 37 交回来？"
description: "让等待中的父进程退出轮转，等 worker 退出时，把退出码写进父进程保存的 a0，再从 ecall 后面继续运行。"
chapter: 8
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

# 父进程已经在等了，谁把 37 交回来？

上回咱们[把 hello 换成了 worker](./02-parent.md)，串口上出现了这么两行：

```text
parent: resumed
child: resumed
```

笔者倒想在 `parent` 里多调一回 `Yield`。`worker` 里面只写了一次，咱们在 `parent` 里写两次总行了吧？眼前的程序倒是可以试试。可笔者要是给 `worker` 又添了个循环，让它每跑完一轮就调用一回咱们写的 `Yield`，您得看完子进程的源码才敢写父进程。要是循环次数还得看用户输入了什么，写程序的时候咱们上哪儿去问呀？

咱们干脆让 `parent` 自己说明白要等的是哪个进程。至于子进程中途让出了多少回处理器，咱们写 `parent` 的时候不管了。等子进程真的退出了，内核再让 `parent` 从这次 `Wait` 里拿到它的退出码。

## 给 worker 换个返回值

请您回到 Ubuntu 终端，打开咱们上次写的 `worker`：

```bash
cd ~/cppos-lab/mine
nano user/diagnostics/worker.cpp
```

上次咱们检查进程编号有没有变过，检查失败的时候就返回 `1`。这个分支请您保留，只把最后的 `return 0;` 换成下面两行：

```cpp
    constexpr int kChildStatus = 37;
    return kChildStatus;
```

笔者选了 `37`，因为 `Yield` 成功了会返回零，这回 `worker` 用 `GetPid` 拿到的编号是 `2`，而检查失败的返回值又是 `1`。咱们特意选个和它们都不同的数，待会儿要是误把子进程的编号当成了退出码，就不至于碰巧也通过了检查。

请您把同一目录下的 `parent.cpp` 换成下面这段。上一回的两句 `Print` 这次就不用留了，咱们只在 `Wait` 真的返回了 `37` 的时候打印一句话。

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    constexpr long kChildStatus = 37;
    const long     kChild       = Spawn("worker", "child");
    if (kChild < 0 || Wait(kChild) != kChildStatus) {
        return 1;
    }
    Print("wait: status 37\n");
    return 0;
}
```

咱们给 `Wait` 传进去的是 `Spawn` 返回的编号，要取回来的是子进程传给 `Exit` 的数。如果 `Spawn` 已经失败了，那就没有可等的子进程。您看 `||` 左边的 `kChild < 0` 已经成立了，右边的调用也就不用做了。

咱们打开 `kernel/abi/syscall.hpp`，在上次给 `kSpawn` 分配了 4 号的地方接着往下写：

```cpp
    kWait = 5,
```

请您打开用户程序共用的头文件 `user/runtime/runtime.hpp`。咱们在 `Spawn` 的声明下面补上：

```cpp
long Wait(long pid);
```

接下来咱们打开 `user/runtime/runtime.cpp`，在 `Spawn` 的定义后面加上：

```cpp
long Wait(long pid) {
    return rv64::Invoke(Call::kWait, pid);
}
```

您可以在终端单独编译两份用户程序。咱们用的还是 C++23，下面的两个目标还用不着链接内核。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-08 --target kernel_app_parent kernel_app_worker
llvm-objdump -d build-08/kernel-programs/parent.elf | grep -A1 ecall
```

这回咱们又看见了 `ecall` 后面的 `ret`。您琢磨一下，刚进内核时 `a0` 里带的是 `2`，等到 `ret` 要执行的时候，咱们希望从同一个 `a0` 里读到 `37`。可眼下 `worker` 连自己的第一条指令都还没执行，内核现在从哪里得知它的退出码呢？

## 等待的时候，处理器给谁用？

您可能想在内核里写个 `while`，在里面一遍一遍地查 `worker` 退出了没有。可咱们在 `cmake/qemu.cmake` 里给 QEMU 配的是 `-smp 1`，只有一个处理器呀。请您再看一眼 `Kernel::run`，要是咱们一直留在 `system_call` 里查表，什么时候才能回到外面执行 `tasks_.next()`？连运行的机会都轮不到 `worker`，更别说退出了。

咱们得让这次处理系统调用的 C++ 函数返回到调度循环里，用户程序里的 `Wait` 却还不能返回。乍一听挺别扭的，笔者建议您把 `Kernel::run_slice` 翻出来放在旁边：

```cpp
void Kernel::run_slice(Process& current) {
    while (current.state == State::kRunning) {
        const auto kTrap = RunUser(&current.context, current.space.satp());
        Require(kTrap.cause == rv64::kUserEcall, "unexpected user trap");
        system_call(current);
    }
}
```

您看，`system_call` 返回的时候，咱们得再判断一次 `current.state`。只要父进程的状态不再是 `kRunning`，咱们就不会立刻执行 `RunUser`，父进程的寄存器还保存在 `current.context` 里。可到了外层，`Processes::next()` 挑的是 `kReady`。咱们要是像 `Yield` 那样改成 `kReady`，刚才的问题又回来了。

请您打开 `kernel/process/process.hpp`，找到咱们写过的 `State` 枚举。咱们紧跟在 `kRunning` 下面添个专门表示等待的状态：

```cpp
    kWaiting,
```

调度器找就绪进程的时候自然就跳过它了。平时您听到的进程阻塞，在这个实验里就能看到这么个具体的例子。咱们要是给父进程创建了好几个子进程，还得知道等的是哪一个，于是在 `Process` 的 `parent` 后面再加一行：

```cpp
    long waiting_for = 0;
```

请您接着找到 `Processes` 里的 `finish` 声明，连上方的旧注释一起换成下面的两个声明。退出的时候，咱们也得把那个 `37` 传给进程表了。

```cpp
    void wait(Process& caller, long child);
    void finish(Process& caller, long code);
```

请您打开 `kernel/process/process.cpp`，把原来的 `Processes::finish` 换成接下来的两个函数。这一回咱们只试父进程已经在等的情形，下一篇再把子进程提早退出的情况补齐。

```cpp
void Processes::wait(Process& caller, long child) {
    auto* target = find(child);
    if (!target || target->parent != caller.pid) {
        caller.context.args.first = UINTPTR_MAX;
        return;
    }
    caller.waiting_for = child;
    caller.state       = State::kWaiting;
}
```

咱们拿传进来的编号去查表。要是表里压根儿没有对应的进程，或者找到了却不是调用者的子进程，咱们都要让 `Wait` 立即报错。您拿 `Wait(GetPid())` 来试，进程表里明明有 `parent` 自己的编号 `1`，可它的父进程编号是 `0`，跟它自己的 `1` 不相等。要是您只检查 `find` 有没有找到，`parent` 就得等自己退出了才能接着跑，偏偏退出的代码又得等它恢复运行以后才有机会执行。

您再看成功的分支，咱们连 `args.first` 都没碰。因为要交给父进程的退出码还没有着落，咱们只把要等的编号留在了 `waiting_for` 里。等轮到子进程调用 `Exit` 的时候，下面这个函数里的 `caller` 就换成了 `worker`。

```cpp
void Processes::finish(Process& caller, long code) {
    caller.space.reset();
    auto* parent = find(caller.parent);
    if (parent && parent->state == State::kWaiting && parent->waiting_for == caller.pid) {
        parent->context.args.first = code;
        parent->waiting_for        = 0;
        parent->state              = State::kReady;
    }
    caller.state = State::kFree;
}
```

笔者想请您把手指停在给 `code` 找去处的那一行。等 `Wait` 返回的时候，要从 `a0` 里读出 `37` 的是谁？咱们刚从 `worker` 陷入内核，它保存的 `a0` 里本来就装着退出码。下面是个写错了的例子，您别把它写进工程里：

```cpp
caller.context.args.first = code;
```

您看，咱们不过是往子进程的寄存器副本里又写了一回 `37`。等咱们执行到函数末尾，这个位置就空出来了。父进程那边呢？恢复的时候读到的还会是它最初传进来的 `2`。所以咱们要改的是 `parent->context.args.first`。

咱们找到父进程以后，还特地比较了一次 `waiting_for`。要是父进程等的是编号为 `3` 的子进程，编号为 `2` 的却提早退出了，您总不能因为它们有同一个父进程，就把 `2` 的退出码交给正在等 `3` 的那次 `Wait`。至于这个暂时没人要的退出码放在哪里，咱们还没写相应的代码，所以下一篇得回来改这里。

## 从哪一条指令接着跑？

请您回到 `kernel/core/dispatch.cpp`。这一次笔者把改好的 `Kernel::system_call` 放全了，您可以只改 `kExit`，再在 `kSpawn` 后面补上处理 `kWait` 的分支。尤其别漏掉原来写在 `switch` 前面的那句 `pc +=`。

```cpp
void Kernel::system_call(Process& caller) {
    auto&               args      = caller.context.args;
    constexpr uintptr_t kExitMask = UINT8_MAX;
    caller.context.pc += rv64::kEcallBytes;
    switch (args.call) {
    case Call::kExit:
        Require(caller.pid != process::kInitPid || (args.first & kExitMask) == 0,
                "initial process failed");
        tasks_.finish(caller, static_cast<long>(args.first & kExitMask));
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
    case Call::kSpawn:
        args.first = spawn(caller);
        return;
    case Call::kWait:
        tasks_.wait(caller, static_cast<long>(args.first));
        return;
    case Call::kInvalid:
        break;
    }
    args.first = UINTPTR_MAX;
}
```

咱们拿[刚写好 Spawn 时](./01-spawn.md)反汇编里看到的地址做个例子。笔者当时的 `ecall` 在 `0x10094`，后面的 `ret` 在 `0x10098`。用户态的 `ecall` 陷入 S 态时，`sepc` 记下的是引起异常的指令地址。咱们在陷阱入口把它保存下来，又在这里加上 `ecall` 的长度 `4`，所以下次恢复父进程才会从 `ret` 继续。您编出来的地址可能不同，咱们关心的是两条指令之间的距离。<RefLink :id="1" preview="ECALL 保存自身的地址，而非下一条指令的地址。" />

要是您让其他系统调用照常往后走，唯独在处理 `kWait` 的时候忘了给 `pc` 加四，父进程醒过来执行的就又是 `ecall`。这回咱们刚给 `a0` 填进去的 `37`，可就变成了下一次要等的进程编号。可咱们也别在 `finish` 里再加一次，父进程刚进内核时已经加过了。

那 `kExit` 里为什么还要做一次按位与？咱们约定只把低八位当退出码，`UINT8_MAX` 的值是 `255`，拿它当掩码就只保留了低八位，留下来的数就在 `0` 到 `255` 之间。您再看那句 `Require`，现在只有开机启动的 `parent` 必须以零结束。要是还沿用上一站的写法，内核一看 `worker` 返回了 `37` 就会报错，哪里还轮得到父进程检查呢？

## worker 让出了处理器，怎么又轮到了自己？

请您在 Ubuntu 终端运行下面的命令。要是刚才单独编译了用户程序，咱们这里还要把它们重新装进内核映像里，直接构建 `run` 就会连这一步也做了。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-08 --target run
```

```text
child: running
child: resumed
wait: status 37
all processes reaped, free pages: 256
```

这回您看，`worker` 明明也调用了一次 `Yield`，怎么接着跑的还是它自己？咱们让 `parent` 留在了 `kWaiting`，调度器绕了一圈，找到的就绪进程只有 `worker`。等它退出了，咱们才把 `parent` 改成 `kReady`。这时 `parent` 已经在运行了吗？还得等调度器的 `next()` 选中它才行。

## 在父进程还没醒来的时候看一眼 a0

咱们说了这么久寄存器的副本，到底在什么地方能看到它从 `2` 变成 `37` 呢？笔者想请您在 `Kernel::run` 里临时加几行。趁着 `run_slice` 刚返回、调度器还没选出下个进程的工夫，咱们有机会看到子进程已经退出、父进程还没恢复运行时的样子。

请您打开 `kernel/core/dispatch.cpp`，把下面这段放到 `run_slice(*current);` 的下一行，注意还在 `while` 的花括号里面。咱们只观察编号为 `1` 的进程，免得把 `worker` 自己的 `a0` 也打印出来了。

```cpp
        for (const auto& slot : tasks_.entries()) {
            if (slot.pid == process::kInitPid && slot.state != State::kFree) {
                Print(slot.state == State::kWaiting ? "waiting" : "ready");
                Print(", target ");
                Decimal(slot.waiting_for);
                Print(", saved a0 ");
                Decimal(slot.context.args.first);
                Print("\n");
            }
        }
```

请您保存文件后再跑一回普通内核。笔者这里看到的是：

```bash
cmake --build build-08 --target run
```

```text
waiting, target 2, saved a0 2
child: running
waiting, target 2, saved a0 2
child: resumed
ready, target 0, saved a0 37
wait: status 37
all processes reaped, free pages: 256
```

头一回 `run_slice` 返回的时候，咱们刚处理完 `parent` 的 `Wait`。别看 `target` 和 `saved a0` 的数一样，它们在 `Process` 里用的是两个不同的成员。您把 `wait` 往回翻一下，咱们明确写入了 `waiting_for`，可 `a0` 里面的 `2` 是用户态传进来的参数，咱们暂时还没有动它。

为什么跟着 `child: running` 又打印了一回一模一样的内容？因为这次 `run_slice` 运行的是 `worker`，它刚刚调用了 `Yield`。咱们改动的是 `worker` 的状态和它保存的返回值，隔壁 `parent` 当然还在等着。您要是这时看到 `saved a0` 变成了零，就得检查给 `Yield` 写返回值的时候用的是谁的 `Context` 了。

最有意思的是 `ready` 那一行。咱们已经在内核里读到了 `37`，可父进程里的 `wait: status 37` 还没打印。哪怕又有别的就绪进程排在前面，父进程也用不着再调一回 `Wait` 了。轮到它的时候，咱们把它保存的寄存器恢复回去就好了。

做完请您撤下刚加进去的整个 `for` 循环，保留原来的 `run_slice(*current);`。笔者在打印里只分了等待和就绪，因为咱们观察的正是这回 `run_slice` 返回到 `next` 之间的开机进程。您要是以后想放到别处继续用，还得把运行中的进程也分辨出来。

## 把 37 改大一点试试

笔者撤掉了刚才的打印，又给 `worker.cpp` 里的 `37` 加了 `256`，把返回值改成了 `293`。等咱们重新跑了 `run`，父进程打印的居然还是 `wait: status 37`。您再把它换成 `38`，串口末尾就成了：

```text
child: running
child: resumed
panic: initial process failed
```

咱们没有在内核里写任何比较 `37` 的代码。是 `parent` 拿到了不合预期的返回值，自己返回了 `1`，这才触发开机进程的检查。请您把 `worker` 的常量恢复成 `37`，重新跑一遍刚才的 `run`，等串口又打出了 `wait: status 37` 再往下走。

::: warning
如果您看到 `panic: unreaped process`，说明调度器已经找不到就绪进程了，可进程表里还有没空出来的位置。请您从 `finish` 的判断开始查，尤其是 `parent->waiting_for` 比较的得是退出者的 `pid`，别拿退出者的 `parent` 去比。如果您连 `child: running` 都没看到，就回头看看 `wait` 把父进程改成 `kWaiting` 以后做了什么。咱们得马上回到调度循环里去。
:::

笔者现在想给 `parent` 添一点别的活儿，等它忙完了再来调 `Wait`。要是咱们回头再来等的时候，子进程已经退出了，刚写好的 `find` 还能找着它吗？咱们去[让 hello 赶在 Wait 前面退出](./04-zombie.md)。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="RISC-V International" title="Machine-Level ISA: Environment Call and Breakpoint" url="https://docs.riscv.org/reference/isa/v20250508/priv/machine.html" />
</ReferenceCard>
