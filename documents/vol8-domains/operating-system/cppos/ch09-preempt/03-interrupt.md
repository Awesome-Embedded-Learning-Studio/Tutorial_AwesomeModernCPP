---
title: "时间到了，内核正写着串口怎么办？"
description: "给 run_slice 接上定时器，在系统调用里故意多等二十毫秒，对照用户态恢复地址看主管态中断何时交付。"
chapter: 9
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

# 时间到了，内核正写着串口怎么办？

咱们[上回算出了十毫秒以后的读数](./02-deadline.md)，不过还没把它交给固件。笔者想请您琢磨一下，假定咱们已经给 `busy` 约好了十毫秒，过了九毫秒多它才调 `Write` 请内核打印 `busy: begin`。要是刚写了个 `b`，十毫秒就到了，剩下那几个字谁接着写呀？

您可能会想，前面好几站咱们都在保存寄存器，干脆连写到了第几个字也存起来。等下一回又轮到了它，恢复一下不就接着写了吗？请您打开 `kernel/device/rv64/trap.hpp`，找一找 `Context` 里面的栈指针。您能找到 `kernel_sp` 和 `sp` 吗？笔者想请您看看它们各是在哪儿存进去的。

## 两个栈指针，能不能让内核也停在半路？

咱们在 WSL 的 Ubuntu 里接着用上篇写好的 C++23 工程。这会儿还不用动原来的汇编，您在终端里把 `RunUser` 和 `from_user` 放到一起看看。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
sed -n '/^RunUser:/,/^supervisor_fault:/p' kernel/device/rv64/trap.S
```

咱们刚进 `RunUser` 时用的还是内核栈。请您看开头这几句，`a0` 指向当前进程的 `Context`，最前面留给 `kernel_sp` 的位置正好就是 `0(a0)`。

```asm
    addi sp, sp, -KERNEL_FRAME
    kernel_registers sd
    sd sp, 0(a0)
    la t0, from_user
    csrw stvec, t0
    csrw sscratch, a0
```

咱们给内核要留的寄存器腾了一块地方，等寄存器都存好了才记下这时的 `sp`。等用户程序陷入内核的时候，咱们拿着这个数就能找到原来那块地方，恢复好寄存器也就能从 `RunUser` 返回了。您留意一下保存 `sp` 的时机，这时候内核连用户要写的字节数都不知道，更谈不上已经走到了 `WriteConsole` 的第几轮。

您再往下看，咱们把 `a0` 里面的指针留在了 `sscratch` 里面。等到了 `from_user`，第一条指令就拿用户的 `t6` 跟它交换。咱们手上既有了存寄存器的地址，又没有把原来 `t6` 里面的东西弄丢。

```asm
    csrrw t6, sscratch, t6
    beqz t6, supervisor_fault
    user_registers sd
    csrr t0, sstatus
    andi t0, t0, SSTATUS_SPP
    bnez t0, supervisor_fault
    csrrw t0, sscratch, zero
    sd t0, CTX_T6(t6)
    csrr t0, sepc
    sd t0, CTX_PC(t6)
```

您把 `user_registers sd` 展开看看，咱们把 `x1` 到 `x30` 逐个存好，里面的 `x2` 就是用户自己的 `sp`。等咱们再用 `csrrw` 取回用户的 `t6`，顺手还给 `sscratch` 写了个零。您想想，要是咱们已经回到了内核，正在 `WriteConsole` 里面写串口的时候，处理器又从同一个 `from_user` 进来了，第一条指令会换出什么？

这回换出来的指针是零，第二条指令就把咱们送到 `supervisor_fault` 了。即便换出来的指针碰巧不为零，下面还要读 `sstatus` 里的 `SPP`，看陷入以前运行的是不是主管态。您去文件末尾看，到了 `supervisor_fault`，咱们只往串口上写个叹号，接着就请固件关机了。咱们从一开始就没给调度器留过一份执行到半路的内核现场。

所以笔者这次选个简单些的办法，内核自己运行的时候，咱们不让主管态定时器中断进来换人。哪怕已经到了约定的时刻，也得等内核把手上的调用处理完。这样一来 `mark` 还得多等多久？咱们一会儿故意让内核慢一点试试。

## 明明开了中断，怎么还能等？

请您翻到上回写的 `EnableInterrupt`，看看咱们打开定时器中断时改的是哪个寄存器：

```asm
    csrs sie, a0
```

咱们再回到 `RunUser`，看它在返回用户态以前写了什么。您可别把 `sie` 和 `sstatus.SIE` 看成了同一个东西。

```asm
    li t0, SSTATUS_SPIE
    csrw sstatus, t0
```

上篇咱们改的是 `sie` 这个寄存器，它的第 5 位叫 `STIE`，管的是主管态定时器中断这一项。上面这两句改的是另一个寄存器 `sstatus`。咱们在主管态运行的时候，能不能接受主管态中断还得看它里面的 `SIE` 位。您把 `sie` 里的 `STIE` 打开了，内核运行时的 `sstatus.SIE` 仍然可以是零。<RefLink :id="1" preview="sstatus.SIE 及 SPIE、SPP 的含义，sip 和 sie 的中断条件。" />

还有件挺巧的事，两个地方咱们都用了 `1 << 5`。您翻回 `trap.S` 开头看看，`sstatus` 的第 5 位叫 `SPIE`，存的是以前的中断使能状态。这里写进去的值只把 `SPIE` 设成了一，而 `SIE` 和 `SPP` 都是零。等执行了 `sret`，处理器按 `SPP` 的值回到用户态，同时把 `SPIE` 的值送回 `SIE`。

可您千万别据此以为，用户程序之所以能让主管态中断打断，全靠这句把 `SIE` 恢复成了一。咱们现在跑的是权限更低的用户态，处理器判断要不要接收主管态中断的时候，并不看 `sstatus.SIE` 的值。只要这个中断交给了主管态，相应的一项也已经打开，又有待处理的请求，就可以从用户态陷入了。

您要是想确认开机时有没有把这一项交给主管态，就在 Ubuntu 终端里查一查上回留下的开机记录：

```bash
grep -a MIDELEG build-09/coop.log
```

笔者这里打印的是 `0x0000000000001666`。咱们只看最低两位十六进制数 `66`，拿它跟刚才的 `0x20` 按位与，结果还是 `0x20`，说明第 5 位确实已经置成了一。这个 `mideleg` 由更高一级的机器态管理，咱们在主管态内核里不用自己去写它。<RefLink :id="2" preview="机器态的中断委托，以及陷入和返回时中断使能位的变化。" />

等处理器真的从用户态进了主管态，硬件会把原来 `SIE` 的值存进 `SPIE`，同时把 `SIE` 清成了零。后面咱们在 C++ 里调 `WriteConsole` 的时候也没再把它打开。所以在里面就算定时器到期了，中断请求也得等咱们写完串口。您在手册里看到的 `sip.STIP` 就表示主管态定时器中断正在等待处理。

::: warning
请您别在 `StartSlice` 里顺手把 `sstatus.SIE` 也打开。咱们只安排了从用户态回来的入口，也没给每个进程另存一套执行到一半的内核调用。笔者说内核不受抢占，指的是咱们不靠这类中断在主管态中途换进程。您可别由此推断机器态也不会介入，或者内核执行出错了不会有异常。
:::

## 从 RunUser 回来的，未必是系统调用

请您打开 `kernel/core/dispatch.cpp`，在原来包含 `output.hpp` 的地方往下加一行。咱们还得把 `Kernel::run_slice` 换成下面的写法，等两处都改好了再运行。

```cpp
#include "kernel/drivers/timer.hpp"
```

```cpp
void Kernel::run_slice(Process& current) {
    StartSlice();
    while (current.state == State::kRunning) {
        const auto kTrap = RunUser(&current.context, current.space.satp());
        if (kTrap.cause == rv64::kTimerInterrupt) {
            current.state = State::kReady;
            return;
        }
        Require(kTrap.cause == rv64::kUserEcall, "unexpected user trap");
        system_call(current);
    }
}
```

请您看 `RunUser` 的返回值。汇编末尾读的是 `scause` 和 `stval`，咱们在 `Trap` 里分别用 `cause` 和 `value` 收着。RV64 上 `scause` 的最高位为一，表示这次来的是中断，余下的位才告诉咱们是哪一种。主管态定时器中断的编号是 5，所以咱们要找的是 `0x8000000000000005`。这就是上篇的 `kInterruptBit | kTimerCause`。

要是您光检查低位是不是 5，麻烦就大了。翻一下 `scause` 的表，您会发现最高位为零的那一栏也有个 5，表示加载数据时发生了访问故障。咱们要是把加载数据的故障也当成时间到了，等调度器下一回又选中了这个程序，它很可能在同一个地方再错一次。笔者宁愿让下面那句 `Require` 当场报错，也不想让这个程序一轮一轮地出错又回来。

咱们再看 `system_call` 的开头。您还记得为什么要改用户程序的返回地址吗？

```cpp
caller.context.pc += rv64::kEcallBytes;
```

用户执行 `ecall` 进来的时候，`sepc` 指着的正是 `ecall` 自己。要是咱们原样返回，用户程序就又发了一遍相同的请求。所以咱们加上 `ecall` 占的四个字节，回去就能接着执行后面的指令了。<RefLink :id="2" preview="ECALL 触发异常时保存的是 ECALL 自己的地址。" />

可要是定时器打断了循环，咱们手里这个地址就是要接着执行的地方。请您看[上回反汇编出来的循环](./01-busy.md)，假定保存的是 `0x1009e`，那儿的 `sw` 正要往栈里写数。加四以后成了 `0x100a2`，中间 `0x100a0` 处的加一也给跳过去了！所以咱们在定时器的分支里原样保留 `pc`，也不往用户的 `a0` 里填个“调用成功”的零。用户程序这回压根儿就没请求咱们做什么，`a0` 里面还可能装着循环正要用的数。

笔者为什么不把 `StartSlice()` 写进 `while` 里面呢？您想想，要是咱们这么写了，`Write` 正常回来时的 `current` 还在运行，下一趟 `while` 就又约了十毫秒。要是有个程序隔几毫秒就来问一次自己的进程编号，岂不是每问一回就又多了十毫秒？咱们把这句话放在循环外面，同一次调度里接连几次系统调用就共用原来的截止时间。

```bash
cd ~/cppos-lab/mine
cmake --build build-09 --target kernel
llvm-nm -nC build-09/kernel.elf | grep -E 'ReadTime|EnableInterrupt|StartSlice'
```

笔者这回终于在链接好的内核里找到了这几个函数。您那儿地址哪怕不同，只要能找到下面的函数名，就可以接着做实验了。

```text
0000000080201850 T ReadTime
0000000080201856 T EnableInterrupt
0000000080201dac T StartSlice()
```

## 故意在内核里过完两个时间片

笔者想让您看看，时间到了却不能马上处理，等到能处理中断的时候用户程序执行到哪儿了？咱们在 `lab` 里单独开一个目录，原工程和副本的时间片都还是十毫秒。咱们只在副本里改一处让 `busy` 慢下来，每回它写串口的时候都让内核多耗上二十毫秒。

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/late-timer && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/late-timer/
cd ~/cppos-lab/lab/late-timer
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano kernel/core/dispatch.cpp
```

请您确认目录末尾是 `lab/late-timer`。要是刚才 `mkdir` 提示已经有了这个目录，请您给副本换个新名字再做。咱们在副本的 `dispatch.cpp` 开头添上配置头：

```cpp
#include "kernel/drivers/timer_config.h"
```

请您再找到 `system_call` 里处理写串口的分支。从下面第一行的 `case` 开始，一直换到这个分支的 `return` 为止。

```cpp
    case Call::kWrite:
        args.first = WriteConsole(caller.space, args.first, args.second);
        if (caller.name[0] == 'b') {
            const auto kStart = rv64::ReadTime();
            Print("inside write\n");
            while (rv64::ReadTime() - kStart < 2 * timer::kSliceTicks) {
            }
            Print("leaving write, pc=");
            Decimal(caller.context.pc);
            Print("\n");
        }
        return;
```

咱们这里碰巧只有 `busy` 以 `b` 开头，所以拿第一个字母挑出它来。咱们调用的 `Print` 是内核自己的打印函数，不会绕回用户的 `Write` 再调一遍。您别看循环体是空的，咱们每判断一回条件都得去读一次计时器，等够两个时间片的长度才离开，临走把准备回去执行的用户地址打出来。

接着请您在同一个文件里找到 `run_slice`。咱们要看的是定时器中断进来时的用户地址，所以咱们找到定时器分支里改进程状态的这一行：

```cpp
current.state = State::kReady;
```

请您在这一行前面插入下面几行。咱们只看头一次，免得一亿轮循环还没跑完串口就打满了屏幕。

```cpp
            static unsigned samples = 0;
            if (samples < 1) {
                ++samples;
                Print("timer, pc=");
                Decimal(current.context.pc);
                Print("\n");
            }
```

```bash
cmake -S . -B build-09 -G Ninja -DBUILD_TESTING=ON
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tail -n 10
```

```text
busy: begin
inside write
leaving write, pc=65660
timer, pc=65660
mark: running
busy: end
inside write
leaving write, pc=65660
test: both children exited
all processes reaped, free pages: 256
```

您看，临走打印的地址跟中断时保存的地址居然一样。咱们用 `printf '0x%x\n' 65660` 换成十六进制，得到的是 `0x1007c`。请您在副本里敲下面这句，对照自己打印出来的地址。笔者这边找到的正是用户程序里的 `ret`。

```bash
llvm-objdump -d --no-show-raw-insn build-09/kernel-programs/busy.elf | grep -A 1 ecall
```

```text
10078:       ecall
1007c:       ret
```

第一个 `65660` 是咱们处理 `Write` 时已经加过四的地址。等内核终于准备回到用户态的时候，定时器的请求早就等在那里了。这回 `busy` 连 `ecall` 后面的 `ret` 都还没来得及执行，处理器就又进了主管态，所以第二个 `65660` 指的还是 `ret`。您要是换了模拟器或者固件，第一次中断的位置未必也在这儿，得对着自己这回的反汇编看。咱们在这次记录里还看到了个挺有意思的现象，`mark` 都打印完了，`busy` 可能连循环的开头都还没走到！

再看第二回的 `inside write`。您大概会问，`busy: end` 也是咱们让它多等了二十毫秒，怎么后面没了 `timer, pc=`？笔者在代码里面给打印次数加了限制呀。咱们不能从没看见打印，就推断定时器没有再来过了。要是您把 `samples < 1` 改成 `samples < 2`，第二回看到的也未必就是写 `end` 回来时的地址。中间还有咱们写的一亿轮循环，足够咱们收到好多次中断了。

## 只给固件报时间，却不开 STIE 会怎么样？

刚才咱们看了半天 `sstatus` 的开关，笔者还想反过来试一次。假定 `sret` 和进入用户态的汇编全照旧，咱们也给固件报了时间，唯独把打开 `sie.STIE` 的那句去掉。您猜 `Require` 会不会报错？

您也许想直接把 `kTimerInterrupt` 改掉，看看还能不能进咱们刚写的 `if`。咱们这样试倒是能让判断不成立，可原来打开的中断仍然会把处理器送到 `from_user`。等咱们把寄存器存好，回到 C++ 里面发现读出来的原因对不上，后面的 `Require` 就会报错。笔者想试的是让 `busy` 一直算到末尾，中间一次也不因为定时器的请求进入 `from_user`。所以这回咱们只动使能位，认中断原因的地方原样留着。万一还有定时器中断进来了，咱们仍然有机会看见 `mark` 提早打印。

这回请您从原工程另外取一个副本。上回加的延时会影响咱们观察 `busy` 的循环，笔者打算把它留在 `late-timer` 里。要是您用过 `timer-mask` 了，记得给下面的副本另外起个名字。

```bash
cd ~/cppos-lab
mkdir lab/timer-mask && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/timer-mask/
cd ~/cppos-lab/lab/timer-mask
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano kernel/drivers/timer.cpp
```

请您找到 `StartSlice` 的最后一行调用，给它加上注释就行了。您在 `rv64::EnableTimer();` 前面写上 `//`。上面读计时器的部分，还有检查 `Firmware` 返回值的那一句都保留。咱们重新启动一次 QEMU，这样就能保证在 `busy` 运行之前的每一次调度里，内核都没执行过刚才注释掉的语句。

```bash
cmake -S . -B build-09 -G Ninja -DBUILD_TESTING=ON
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tail -n 5
```

```text
busy: begin
busy: end
mark: running
test: both children exited
all processes reaped, free pages: 256
```

笔者这里没看到 `panic: SBI TIME`，用户程序也确实跑完了。咱们回头看 `Require` 检查的东西，固件把下一次的时刻设好了就能返回成功。至于主管态愿不愿意接收定时器的中断请求，咱们还没有打开它的开关呢。即便 `busy` 已经在用户态跑了很久，处理器也不会因为咱们写过一个截止时间，就绕过 `sie.STIE` 把中断交给咱们。

您有没有留意到笔者特地让整个系统重新启动了一遍？假定咱们每回都检查 `current.name`，要是轮到了 `busy` 就跳过 `EnableTimer`。那您往前想想，头一个运行的 `parent` 不就已经让内核把第 5 位设成一了吗？轮到 `busy` 的时候，处理器用的还是同一个 `sie`，咱们又没在哪儿把它清回零。少做一次置位的操作，跟主动把原来的一清掉，效果可就差远了。

既然头一回就打开了，后面为什么还一直调呢？您看 `csrs` 的写法，已经是一的位再设一次仍然是一。咱们把开始一轮调度要满足的条件都写进 `StartSlice`，这样您只看这个函数就知道开关在哪里，不用另外去翻开机时的代码。至于写给固件的截止时间，每一回的数都不一样，您可不能因为使能位没变，就连上面的 `Firmware` 也一起省掉。

请您留在 `timer-mask` 副本里，去掉 `EnableTimer` 前面刚加的 `//`。咱们重新敲一遍上面的构建和运行命令，看看这回 `mark` 是不是又赶在 `end` 前面打印了。然后咱们敲 `cd ~/cppos-lab/mine` 回到原工程，下一篇再[拿原来的一亿轮循环试一遍](./04-round-robin.md)，把定时器打断的指令也找出来。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA: sstatus, sip, sie, sepc and scause" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Machine-Level ISA: trap delegation, ECALL and trap return" url="https://docs.riscv.org/reference/isa/v20240411/priv/machine.html" />
</ReferenceCard>
