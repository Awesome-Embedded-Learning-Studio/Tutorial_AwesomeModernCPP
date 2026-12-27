---
title: "同一个退出码，咱们能收几回？"
description: "检查重复等待和等错进程时的返回值，让两个子进程按相反的顺序退出和回收，最后用六项测试核对第八站的内核。"
chapter: 8
order: 5
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 同一个退出码，咱们能收几回？

咱们[上回数空闲页](./04-zombie.md)的时候，`hello` 已经退出了，`parent` 还能拿着编号问出它的退出码。那要是 `parent` 不小心多问了一次呢？笔者想请您翻到 `finish` 的末尾看看，咱们到底给退出码找了几个存放的地方。

`worker` 退出的时候，咱们把 `37` 写进了父进程保存的 `a0`。等父进程又调了一回 `Wait`，它得往 `a0` 里面填要找的进程编号，刚才那个 `37` 早就用不着了。可您再看看 `hello` 的表项，咱们把退出码留在了 `status` 里面。哪怕父进程取过一次了，咱们也没写过一句 `status = 0` 来清理它。

咱们能不能靠清零表示已经收过了？您想想刚才 `hello` 返回的是什么。父进程还没来取退出码的时候，这里的数就已经是零了。要想知道结果是不是已经交出去了，咱们得看原来的进程编号还能不能查到。

## 让父进程把第二次的结果也查一下

如果您刚做完数页的实验，请回到 Ubuntu 的终端里敲下面几行。咱们要改回 `mine` 里的 C++23 工程了，别把实验目录里临时加的打印也带到下一站去。

```bash
cd ~/cppos-lab/mine
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano user/diagnostics/parent.cpp
```

请您把这个文件换成下面的样子。笔者把打印 `parent: got zero` 的地方换了一句话。您再数数两个 `if` 里的 `Wait`，每回等到了想要的退出码，咱们就拿着同一个编号再等一回。

```cpp
#include "user/runtime/runtime.hpp"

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
    return 0;
}
```

咱们拿第一个 `if` 读一遍。创建成功了，左边的条件不成立，接着求 `Wait(kChild)` 的值。这次咱们要求它等到 `37`，拿到别的数就进 `if` 返回 `1`。只有它确实等到了 `37`，才会求最后一个 `Wait(kChild)` 的值。要是这次没有立即得到咱们要的 `-1`，您也看不到下面那句 `Print` 的输出。

您再往下看 `hello`。咱们特地保留了头一回 `Wait` 前面的 `Yield`，好让 `hello` 赶在父进程来等之前就退出了。咱们第一次要取到 `0`，第二次等的结果一样得是 `-1`。以后您在手册里见到 reap 这个词，说的就是父进程取走退出结果、内核把留着的进程记录收回去这件事。咱们在串口打出 `reaped once`，意思就是同一个进程的结果只收到了一次。

```bash
cmake --build build-08 --target run
```

```text
child: running
child: resumed
wait: status 37
hello from user
wait: reaped once
all processes reaped, free pages: 256
```

您要是正对着串口找 `-1`，可别忘了咱们还没把数值格式化出来。上面的 `37` 也是字符串里写好的。咱们能据此判断返回值，是因为刚才写了那几个条件，把要打印的话放在了检查通过之后。

笔者想请您找出第二次等 `hello` 的地方。咱们不动头一次 `Wait`，只把最右边的 `-1` 改成 `0`。这回咱们偏要两次都取到零：

```cpp
if (kHello < 0 || Yield() != 0 || Wait(kHello) != 0 || Wait(kHello) != 0) {
    return 1;
}
```

您再跑一次 `run`，看看串口的末尾：

```text
hello from user
panic: initial process failed
```

咱们连 `wait: reaped once` 都没机会打印了。试完请您把最右边的比较改回 `Wait(kHello) != -1`。

## 内核哪里写了负一？

咱们刚才第二回等 `hello`，内核是在哪儿给 `Wait` 填返回值的？您翻到 `Processes::wait`，找不到目标的分支只写了这么一句：

```cpp
caller.context.args.first = UINTPTR_MAX;
```

明明是个无符号整数能表示的最大值呀，怎么咱们回到用户程序里一看，`long` 类型的结果就成了 `-1` 呢？

请您到 `kernel/device/rv64` 目录里，找出 `cpu.S` 里紧跟着 `ecall` 的 `ret`。咱们在这个 RV64 工程里用 `uintptr_t` 保存寄存器的内容，`UINTPTR_MAX` 写进去的是 64 个 `1`。恢复寄存器的时候，汇编又把这 64 个 `1` 放回了 `a0`。

可您再翻开同一目录里的 `cpu.hpp`，看看 `EnvironmentCall` 声明的返回类型，怎么成了 `long`？咱们用的 `lp64` 下这个有符号整数也占 64 位，这样的一串位对应的就是 `-1`。所以您在内核那边的测试里看到的 `UINTPTR_MAX`，跟用户程序拿到的 `-1` 其实是同一份返回值。

上回咱们把正常退出码限制在了 `0` 到 `255`，所以哪怕子进程真的执行了 `Exit(-1)`，内核取的也只是低八位，交给父进程的就是 `255`。您可以把 `worker` 返回的常量改成 `-1`，把 `parent` 期望的 `kChildStatus` 改成 `255`，顺手把打印的 `37` 改成 `255`，再跑一遍刚才的 `run`。做完请您记得两处常量和打印的字都改回 `37`。

> 咱们这个 `Wait` 只等指定的子进程退出，成功时拿到的就是退出码。您要是去查 POSIX 的 `waitpid`，会发现等到子进程后它返回的是子进程编号。咱们得从另一个参数里取状态，还得判断子进程是不是正常退出的。别把咱们眼前这个接口直接搬到 Linux 程序里去。<RefLink :id="1" preview="对照 waitpid 的返回值、状态参数和 ECHILD。" />

## 父进程在等 b，a 却提早退出了

您可能已经发现，刚才的 `parent` 总得收完一个子进程的结果才去创建下一个。要是父进程有了两个孩子，咱们怎么知道这回退出的恰好是它在等的那个？请您看看 `finish` 里唤醒父进程前做的最后一次比较：

```cpp
parent->waiting_for == caller.pid
```

假如笔者现在把这个条件去掉，只要看见等着的父进程就叫醒它，上面的程序还真查不出来。因为每回咱们都只留了一个子进程给它等，哪里有机会叫错人呢？

咱们把进程表单独拿到 Ubuntu 上试试。上一站的 `test/process.cpp` 已经准备好了从 ELF 读映像的代码。请您对照一下新版的测试，下面的 `diff` 只给您看差别，发现两边的内容不同时会以 `1` 退出。要是您自己加过练习，请按差别合并原有的测试，别用后面的 `cp` 覆盖了自己的改动。

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch08-wait"
diff -u test/process.cpp "$ref/test/process.cpp"
```

如果您用的是上一站原有的测试，没有额外的改动，就可以在 Ubuntu 的终端里执行这一句。咱们只换这个长测试，前面手写的进程表和内核代码都不动。

```bash
cp ~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch08-wait/test/process.cpp test/process.cpp
```

请您找到里面的 `wait_order`。咱们把同一份映像用了两次，创建了 `a` 以后又创建了 `b`，可是父进程要等的偏偏是 `b`。这里拿到的 `Image` 来自 `hello.elf`，测试不会在 Ubuntu 上执行里面的 RISC-V 指令，咱们自己调 `next()` 和 `finish()` 来安排谁更早退出。

```cpp
    tasks.wait(*parent, kSecond);
    auto* first = tasks.next();
    Check(first->pid == kFirst);
    tasks.finish(*first, 11);
    Check(parent->state == State::kWaiting && first->state == State::kZombie);
    auto* second = tasks.next();
    Check(second->pid == kSecond);
    tasks.finish(*second, 22);
    Check(tasks.next() == parent && parent->context.args.first == 22);
    tasks.wait(*parent, kFirst);
    Check(parent->context.args.first == 11);
```

这里最容易写错的地方，笔者觉得是 `11` 已经出来以后。父进程明明就在等了，退出的也确实是它的子进程，可咱们得让它继续等着。因为它要的是 `b`，所以 `a` 的 `11` 得留在 `a` 那个位置上。等 `b` 也退出了，咱们才把 `22` 写进父进程的 `a0`。您看最后那次 `wait`，咱们已经收到了 `22`，回过头来才取走了早就到了的 `11`。

您再往下看几行，咱们又创建了一个叫 `new` 的进程。您看看 `spawn` 从哪里开始找空位，`a` 原来的位置已经空出来了，这回正好就给了 `new`。可 `new` 拿走的编号比 `b` 还要大。咱们再拿旧的 `kFirst` 去问，内核就得立即把 `UINTPTR_MAX` 写进父进程保存的 `a0`。而且父进程还得在运行，绝不能糊里糊涂地开始等 `new`。

## 让一个进程去等别人的子进程

刚才咱们试的是父进程等着 `b`，`a` 却提早退出了。笔者还想试一个不同的错误，明明有这么个进程，可它压根儿就不是调用者的子进程。您回到 `wait_order`，找找咱们刚选中 `a` 的地方。再往下就要让它带着 `11` 退出了：

```cpp
    Check(first->pid == kFirst);
    tasks.finish(*first, 11);
```

请您把下面四行插在上面两句之间，咱们就趁 `a` 还在运行的时候让它去等 `b`：

```cpp
    tasks.wait(*first, kSecond);
    Check(first->state == State::kRunning);
    Check(first->context.args.first == UINTPTR_MAX);
    Check(parent->state == State::kWaiting && parent->waiting_for == kSecond);
```

您看，这回调 `wait` 的是 `a`，它和 `b` 的父进程都是 `1`。咱们用 `find(kSecond)` 确实找得到 `b`，可 `b` 的 `parent` 跟 `a` 自己的 `pid` 不一样，咱们必须当场拒绝。咱们不能让 `a` 进入等待，更不能把原来等着 `b` 的父进程给改了。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-08 --target host_process
ctest --test-dir build-08 -R '^host\.process$' --output-on-failure
```

这里咱们编出了 `host_process`，再让 CTest 只跑名字叫 `host.process` 的测试。要是您改过测试却只敲最后一行，跑到的可能还是旧程序。等看到这项通过了，咱们不妨再做一次对照。<RefLink :id="2" preview="CTest 的 --test-dir、-R 和 --output-on-failure 选项。" />

## 都是等错了，怎么知道该修哪一处？

笔者想请您留意报错的行号。哪怕出错的都是 `wait_order`，咱们也得问一句，报错的时候 `a` 退出了没有？您就拿刚才让 `a` 带着 `11` 退出的那行做个记号：

```cpp
    tasks.finish(*first, 11);
```

刚才加进测试的四行请您一直留着。咱们到实验目录里另外留个副本，免得试到一半关了终端，回来忘了自己到底改过什么。要是您已经建过 `wait-errors`，请给下面的副本换个名字。

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/wait-errors && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/wait-errors/
cd ~/cppos-lab/lab/wait-errors
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-08 -G Ninja -DBUILD_TESTING=ON
```

请您确认目录末尾是 `lab/wait-errors`，打开副本的 `kernel/process/process.cpp`。咱们找到 `Processes::wait` 里紧跟着 `find` 的判断，暂时只查要等的进程在不在。请您把 `if` 开头那行换成这样：

```cpp
if (!target) {
```

这样只要是进程表里查得到的编号，调用者就能拿来等了。咱们重新编译副本里的测试再跑一回：

```bash
cmake --build build-08 --target host_process
ctest --test-dir build-08 -R '^host\.process$' --output-on-failure
```

笔者这次看到的报错里有下面几个字。您那里的行号得看自己在测试里加了多少行，咱们找的是报错指向的 `Check`。

```text
check failed in void (anonymous namespace)::wait_order(Image)
```

您按行号回到副本的测试里，咱们找到的是刚加进去的第二行：

```cpp
Check(first->state == State::kRunning);
```

这时 `a` 刚发出了等 `b` 的请求，咱们连让 `a` 退出的那句都没执行到，怎么可能是 `finish` 把它改错了呢？您在测试里沿着 `first` 往上找，最后一个拿到它的函数正是刚改过的 `wait`。因为少了核对父进程的条件，内核一看 `b` 还活着就让 `a` 也开始等了。可 `b` 退出的时候只知道去找它的父进程，根本不会去唤醒同辈的 `a`。

请您从测试回到副本里的 `kernel/process/process.cpp`，把 `wait` 里核对父进程的条件补回来：

```cpp
if (!target || target->parent != caller.pid) {
```

咱们重新敲一遍上面的构建和测试命令。等 `host.process` 通过了，您再往下找到 `finish` 里准备唤醒父进程的地方。这回咱们只查父进程还在不在、是不是正在等，偏偏不问它等的是谁。把原来的判断换成下面这行，您再编译运行一次测试：

```cpp
if (parent && parent->state == State::kWaiting) {
```

这一回报错的还是 `wait_order`，可笔者找到的已经是让 `a` 退出之后的那一行了：

```cpp
Check(parent->state == State::kWaiting && first->state == State::kZombie);
```

您看，`a` 没有误入等待的分支，已经带着 `11` 正常退出了。这回是 `finish` 看到父进程的状态是 `kWaiting`，就把 `11` 写进了父进程的 `a0`，还把 `a` 改成了空闲。父进程明明要的是 `b` 的结果，咱们却连 `a` 的结果也没给它留住。

请您把 `finish` 里比较进程编号的条件也恢复，再跑一回刚才的测试：

```cpp
if (parent && parent->state == State::kWaiting && parent->waiting_for == caller.pid) {
```

笔者在 Arch 上用 CMake 4.5.2 看到的是 `100% tests passed out of 1`。确认 `host.process` 通过了，咱们就回到原工程，比较两边的实现：

```bash
cd ~/cppos-lab/mine
diff -u kernel/process/process.cpp ../lab/wait-errors/kernel/process/process.cpp
```

如果两个文件的内容完全相同，您的终端里就不会多打印一个字。咱们改回来的是副本里的进程表实现，原工程的 `test/process.cpp` 里还留着让 `a` 去等 `b` 的四行。

咱们回到 `test/process.cpp` 看看 `lifecycle`，它反复创建和回收了 100 次子进程。循环变量的初值是零。您看偶数轮的 `wait`，这时子进程还没来得及运行就已经有父进程等着它了，奇数轮则等到子进程退出了才来取结果。每次取过了结果，空闲页数都得回到只剩父进程时记下的数值。这里您不能直接跟 `256` 比，父进程自己还在用它的页。

等循环跑完了，咱们又让父进程在还有子进程处于就绪状态的时候退出。您看 `orphan->parent == 0` 这句，检查的就是上一回特地给还活着的子进程改的父进程编号。至于已经成为僵尸的子进程，咱们在函数末尾逐个检查 `slot.state == State::kFree` 的时候也没放过它。

## 把串口测试也改回来

请您打开 `test/boot.cmake`，把顶部从 `set(expected` 到配对的右括号这一段换掉，下面启动 QEMU 和逐个查找输出的代码照旧。

```cmake
set(expected
    "child: running"
    "child: resumed"
    "wait: status 37"
    "hello from user"
    "wait: reaped once"
    "all processes reaped, free pages: 256")
```

咱们在 Ubuntu 终端跑一回全部测试，再从串口日志里看一次打印的内容。第一次单独用 `run` 看到的字直接去了终端，下面的日志是跑 `check` 时另外生成的。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-08 --target check
tail -n 6 build-08/kernel.elf.serial.log
```

笔者这边 `host.pages`、`host.space`、`host.elf` 和 `host.process` 都通过了，接着 QEMU 又跑了普通内核和带未定义行为检查的内核。笔者在同一个 Arch Linux（WSL2）环境里换了两套工具。下面这回用的是从 Ubuntu 24.04 软件包里单独解出来的 CMake 3.28.3，咱们看到的汇总是：

```text
100% tests passed, 0 tests failed out of 6
```

要是您用的是 Arch 的 CMake 4.5.2，看到的会是 `100% tests passed out of 6`，少了中间那句 `0 tests failed`。

::: warning
如果您只看到两项 `rv64` 测试，请检查是不是在 Linux 里给整个工程指定了交叉编译工具链。咱们只给 RV64 目标单独指定了处理器，Linux 测试还得用本机的编译器。要是 `host.process` 已经过了，您再看看串口测试的报错里有没有这几个字：

```text
Missing or out-of-order event
```

咱们顺着报错带出的日志路径看看实际输出，尤其请您确认旧测试里的 `A: running` 已经换掉了。
:::

咱们这一路让 `parent` 主动停下来等，又让 `worker` 自己调用了 `Yield`。可要是 `parent` 已经在等了，排在前面的子进程偏偏埋头算个没完，后面的子进程还有机会运行吗？下一站笔者想请您[让处理器到时间就换一个进程](../ch09-preempt/index.md)，试着把另一个程序的输出插到长循环中间去。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="The Open Group" title="POSIX: wait, waitpid" url="https://pubs.opengroup.org/onlinepubs/9699919799/functions/waitpid.html" />
<ReferenceItem :id="2" author="Kitware" title="CTest command-line reference" url="https://cmake.org/cmake/help/latest/manual/ctest.1.html" />
</ReferenceCard>
