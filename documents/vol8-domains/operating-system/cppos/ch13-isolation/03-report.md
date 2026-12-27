---
title: "究竟是谁访问了哪个地址？让内核把出错的缘由打出来"
description: "沿着 RV64 的异常入口找回 scause、stval 和 sepc，分别运行三次 fault，核对原因号 13、15 和出错的地址。"
chapter: 13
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

# 究竟是谁访问了哪个地址？让内核把出错的缘由打出来

上回咱们敲了一句 `fault`，内核丢下一句 `panic: unexpected user trap` 就关了机。笔者知道自己想让那个程序去读地址零，可这句话里哪里说它真的去读了地址零呀？万一咱们把用户程序的入口填错了，处理器连 `Main` 的第一条指令都没取到，内核会不会也只打印这么一句？

咱们得看看处理器留下的记录。您要是还记得第四站写的汇编，可能已经发现了，笔者当时特意让 `RunUser` 在返回的结构体里带回两个数。咱们其实一直在取，后来却只拿其中一个去跟几个常量比了一下，就把剩下的内容丢掉了。

## 处理器从哪里回到咱们的 C++ 代码

请您在 WSL 的 Ubuntu 24.04 里打开 `kernel/device/rv64/trap.S`。这回咱们不用改汇编，不过有几条指令得认清，省得待会儿把出错的指令地址当成它想读的地址。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
grep -nE 'stvec|from_user|supervisor_fault|sepc|scause|stval|satp' kernel/device/rv64/trap.S
less kernel/device/rv64/trap.S
```

请您看 `RunUser:` 底下的 `la t0, from_user` 和 `csrw stvec, t0`。咱们还没进入用户程序，就把接下来处理陷入的入口地址交给了处理器。这里的陷入说的是，处理器要把执行的地方从当前程序转到处理异常或中断的代码。上回 `fault` 没能读到数据的时候，处理器就转到了 `from_user`，咱们可没有在 `ProbeLoad` 里面另外写一句“如果读不到就调用内核”。

咱们顺着 `from_user:` 看下去。`sscratch` 里存的是咱们交给 `RunUser` 的 `Context` 地址，等 `csrrw` 把它换进了 `t6`，`user_registers sd` 就有地方保存用户的寄存器了。您再找找 `andi t0, t0, SSTATUS_SPP`，这里查的是陷入以前处理器处在哪一级权限。要是取到的 `Context` 地址为零，或者 `SPP` 表明刚才已经在主管态了，咱们就转去文件末尾的 `supervisor_fault`。那里打的是一个 `!`，打完了就向固件请求关机。

您拿刚才在用户态出错的 `fault` 走一遍。咱们交进去的 `Context` 地址不为零，从 `SPP` 读到的又是零，所以两回都没跳到 `supervisor_fault`。您顺着 `from_user` 走到末尾的 `ret`，就回到了调用 `RunUser` 的 `Kernel::run_slice`。到了这里，咱们待会儿添的 C++ 代码才有机会处理这次异常。您如果在内核里面犯了错，连自己保存的现场都未必还好好的，咱们可不能随手挑一个用户进程，把它结束掉就当作什么事也没发生。

请您把注意力挪到 `from_user` 最后几句。笔者从读 `sepc` 的地方开始摘，咱们对着它看看处理器留下的东西各自去了哪里。

```asm
    csrr t0, sepc
    sd t0, CTX_PC(t6)
    csrw satp, zero
    sfence.vma
    ld sp, 0(t6)
    kernel_registers ld
    addi sp, sp, KERNEL_FRAME
    csrr a0, scause
    csrr a1, stval
    ret
```

拿上回 `fault text` 的 `sb` 来说，处理器要记下哪条指令出了问题，就把 `sb` 的地址放到 `sepc`。咱们把它写进了 `Context` 的 `pc`，至于还要不要执行刚才的 `sb`，就得看内核接下来的安排了。您再往下看，咱们切回不做地址翻译的状态，恢复了内核的栈和寄存器，临到 `ret` 才把 `scause` 和 `stval` 分别读进了 `a0` 和 `a1`。

咱们按 `q` 回到终端，再对照一下 `kernel/device/rv64/trap.hpp` 里面的声明：

```cpp
struct Trap {
    uintptr_t cause;
    uintptr_t value;
};

extern "C" Trap RunUser(Context* context, uintptr_t satp);
```

您看 `Trap`，里面是两个能装下地址的整数。在咱们这套 RV64 的调用约定下，返回这样的结构可以用两个整数寄存器。于是刚才写到 `a0` 里的 `scause` 成了 `cause`，写进 `a1` 的 `stval` 成了 `value`。反倒是 `sepc`，咱们得另外从 `current.context.pc` 里面找。<RefLink :id="1" preview="RISC-V 整数调用约定及返回值使用的寄存器。" />

## 内核原来认识哪几种情况

请您再翻到 `kernel/device/rv64/cpu.hpp`。上回咱们给用户程序加了两个函数声明，在它们上面还有第九站留的一组常量：

```cpp
inline constexpr uintptr_t kUserEcall      = 8;
inline constexpr uintptr_t kEcallBytes     = 4;
inline constexpr uintptr_t kTimerCause     = 5;
inline constexpr uintptr_t kInterruptBit   = 1ULL << 63U;
inline constexpr uintptr_t kTimerInterrupt = kInterruptBit | kTimerCause;
```

咱们当时干嘛非要把最高位也带上，直接比较 5 不就好了吗？因为 RV64 的 `scause` 拿最高位区分中断和同步异常。定时器到了时间就能打断当前程序，咱们看见的是最高位为 1、其余部分为 5 的主管态定时器中断。您把最高位换成零再去查表，下面的数字还是 5，读到的却是装载访问故障。两个原因只看低位可就分不开了。<RefLink :id="2" preview="scause 的中断位、异常编号和 stval 的取值条件。" />

最高位为零的情况咱们倒是天天遇见。比方说 `hello` 要打印咱们写的那句话，或者 Shell 要等自己的孩子回来，用的都是系统调用。用户程序执行了 `ecall`，处理器就会报告编号为 8 的同步异常。所以您可不能一见到最高位为零，就说用户程序肯定写错了。

笔者打算保留 `Kernel::run_slice` 里定时器和系统调用的处理。其余从用户态返回的事件，咱们把收到的数打出来。至于出了错的孩子该怎么退、父进程还等不等得到它，咱们等看过实际的原因号再来改。眼下仍然沿用上一版遇到意外就关机的做法，这样您很容易看出新增的这行字是谁打印的。

## 暂时让每次开机只试一回

请您敲 `nano kernel/core/dispatch.cpp`，把里面的 `void Kernel::run_slice(Process& current)` 改成下面这样。咱们还是在内核的 C++23 代码里用 `Print` 和 `Decimal`，用户程序这边就用不着增加系统调用了。

```cpp
void Kernel::run_slice(Process& current) {
    StartSlice();
    while (current.state == State::kRunning) {
        const auto kTrap = RunUser(&current.context, current.space.satp());
        if (kTrap.cause == rv64::kTimerInterrupt) {
            current.state = State::kReady;
            return;
        }
        if (kTrap.cause == rv64::kUserEcall) {
            system_call(current);
        } else {
            Print("fault: pid ");
            Decimal(current.pid);
            Print(" cause ");
            Decimal(kTrap.cause);
            Print(" address ");
            Decimal(kTrap.value);
            Print("\n");
            Require(false, "unexpected user trap");
            return;
        }
    }
}
```

您看 `current` 是谁。调度器刚挑出了这个进程，咱们就把它保存寄存器的地方和它的 `satp` 一起交给 `RunUser`。等这次调用返回了，手头的引用还指着刚才那个进程。所以打印编号只要读 `current.pid`，不用靠访问的地址去猜。上一回咱们刚试过，同一个虚拟地址在好多进程里面都可以出现，靠地址哪找得出是谁呢？

这里笔者特意把定时器分支里的 `return` 也写全了。要是您只把进程改成 `kReady` 却接着往下走，定时器的原因号当然跟 `kUserEcall` 不相等，接着就进了底下报故障的 `else`。您要是还没敲 `fault`，内核就打出一个特别大的 `cause`，咱们就得回头看看最高位和这句 `return` 了。

```bash
cd ~/cppos-lab/mine
cmake --build build-13 --target run
```

请您等 `cppos>` 出来再敲 `fault`。等回到了 Ubuntu，咱们得**重新执行上面的 `run` 命令**，才能在新出现的 `cppos>` 后面敲 `fault kernel`。第三回您也得重新开机，这回敲的是 `fault text`。笔者把三次启动末尾的记录放在一起，中间省去了 OpenSBI 的横幅。

```text
cppos> fault
fault: pid 3 cause 13 address 0
panic: unexpected user trap

cppos> fault kernel
fault: pid 3 cause 13 address 2149580800
panic: unexpected user trap

cppos> fault text
fault: pid 3 cause 15 address 65536
panic: unexpected user trap
```

您有没有发现三回的进程号都是 3？因为咱们每次都关了机，从头又创建了编号为 1 的 `init` 和编号为 2 的 `shell`，接下来的第一个外部命令自然又拿到了 3。您中间要是还敲了一次 `ls`，编号当然就得往后挪。等下篇咱们能在同一次开机里接着试了，您再看看这个数怎么变。

## 同样的 13 到底说了什么

请您在 Ubuntu 里面把串口读到的地址换个写法。咱们用的 `Decimal` 按十进制打印，可前面看页表时一直用的十六进制。

```bash
printf '0x%x\n' 0 2149580800 65536
```

```text
0x0
0x80200000
0x10000
```

咱们拿头两次的 13 去查 `scause` 的同步异常表，查到的是 `Load page fault`。处理器执行的是读数据的指令，翻译地址或者检查页权限的时候没能通过。这里可没说一定是因为没给这个地址分配物理页。您看第一次，咱们根本没给地址零建立映射。第二次的 `0x80200000` 却是咱们特地映射进去的内核代码，只是没给用户态读的资格。两回出错的都是装载指令，所以原因号都是 13。

到了第三次，您看明明是代码页出了问题，为什么得到的不是取指令的页故障 12？因为处理器已经取到了 `sb`，它接下来要做的事情是把一个字节写进 `0x10000`。咱们查到的 15 叫 `Store/AMO page fault`，其中 `Store` 就包括这次普通的存储指令。处理器按当时要做的访问分类，可不会看咱们把那一页叫代码页还是数据页。

::: warning
咱们把 `kTrap.value` 前面的字写成了 `address`，只因为正在看的几次页故障，在这套 QEMU 环境里 `stval` 给出了出错的虚拟地址。按 RISC-V 的规定，有的平台也可以在某些情况下把 `stval` 写成零，换一种异常它还可能有别的解释。您单独拿到零，不能断言程序肯定访问了地址零。这里咱们还知道 `fault` 实际传给 `ProbeLoad` 的就是零。
:::

要是您第三回读到的还是 13 和地址零，咱们回头看看 `fault` 后面有没有空格，参数的开头是不是小写的 `t`。如果三个原因号都对了，您却仍然看到了 `panic`，那正是笔者临时留下的 `Require(false, ...)` 在关机。咱们[下一篇把故障交给进程退出的代码](./04-status.md)，让等在那里的 Shell 有机会继续运行。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="RISC-V International" title="RISC-V ELF psABI: Procedure Calling Convention" url="https://riscv-non-isa.github.io/riscv-elf-psabi-doc/" />
<ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA: sepc, scause and stval" url="https://docs.riscv.org/reference/isa/v20250508/priv/supervisor.html" />
</ReferenceCard>
