---
title: "系统调用返回，程序从 ecall 的下一条指令接着跑"
description: "给 RunUser 加一个循环，在 QEMU 里对照忘改 pc 和丢失返回值时的寄存器记录。"
chapter: 6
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

# 系统调用返回，程序从 ecall 的下一条指令接着跑

笔者想让咱们的用户程序做一道很简单的判断题。咱们请内核写出 `OK` 和一个换行，如果 `Write` 回来告诉咱们写了三个字节，程序的退出值就是 0。您猜，假如咱们在终端上已经看到了 `OK`，这道题还有可能答错吗？

上回咱们[写好了 `WriteConsole`](./03-write.md)，打完了三个字节就能给调用它的函数返回一个 `long`。可调用它的是内核里的 C++ 函数。那个还在等结果的用户程序，连栈都跟咱们用的不是同一个。咱们怎样才能把这个 3 送回去？

## `RunUser` 返回时，哪一个函数还没返回

请您打开 `boot/kernel.cpp`，找到第五站的 `const auto kTrap = RunUser(&context, space.satp());`。咱们往下看，检查退出编号的 `Require` 明明写在 `RunUser` 返回以后。那它返回以前也查过一回吗？请您翻到 `kernel/device/rv64/trap.S`，从 `from_user` 一直看到末尾的 `ret`，里面哪一句检查了用户要退出？

您在里面找不到这样的检查。咱们只要从用户态陷入内核，走完这段保存现场的汇编，就会回到调用 `RunUser` 的地方。您在用户程序里写个字或者请求退出，甚至去读一个没有映射的地址，咱们都会回到这里。到底出了什么事，得看返回的 `Trap`。

咱们把执行 `ecall` 前后的几个动作接起来看。用户程序调用 `EnvironmentCall` 的时候，普通函数的返回地址已经在用户的 `ra` 里了。轮到 `ecall` 的时候，处理器把 **`ecall` 自己的地址**写进 `sepc`，又把异常的原因写进 `scause`，然后从咱们设置的入口进入 S 态。这里既没有执行紧跟着的 `ret`，也没有替咱们把用户寄存器存进 `Context`。<RefLink :id="1" preview="ECALL 保存的是引发异常的指令地址" />

请您在 `from_user` 里把 `user_registers sd` 和末尾这几句对起来读。汇编宏已经把用户的 `ra`、`sp` 和 `a0` 等寄存器存好了，下面这几句才可以放心使用同名的寄存器。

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

您看 `ld sp, 0(t6)`，咱们从 `Context` 开头取回了内核的栈指针。`kernel_registers ld` 又把内核自己的 `ra` 恢复了，所以这里的 `ret` 会回到内核。此时寄存器 `a0` 里已经放了 `scause`，可咱们还是能从 `context.args.first` 里读出刚才用户给的地址。一个是此时处理器正在用的寄存器，另一个是内存里保存的值。

笔者很喜欢这里的安排。咱们每调一次 `Put`，就得往 `a0` 里放一个要交给固件的字符。可您就算把 `a0` 用上几十回，内存里保存的用户地址也不会跟着变。那 `WriteConsole` 返回了 3，用户又怎么拿到它呢？咱们得亲自把这个数写到存放用户 `a0` 的地方。

## 让同一个程序再进一次 RunUser

请您打开 `kernel/device/rv64/cpu.hpp`，找到 `namespace rv64` 里的 `kUserEcall`。咱们紧跟着它的定义加上一行：

```cpp
inline constexpr uintptr_t kEcallBytes = 4;
```

这里的 4 是 `ecall` 指令占的字节数。咱们的编译选项允许压缩指令，您在反汇编里能碰见不少两字节的指令。这个常量只给确认过的 `ecall` 用，等会儿咱们就拿用户程序里的相邻地址验一下。

请您再打开 `boot/kernel.cpp`。咱们找到开头包含 `console.hpp` 的那一行，把声明 `WriteConsole` 的头文件加在它下面：

```cpp
#include "kernel/drivers/console.hpp"
#include "kernel/drivers/output.hpp"
```

外面的匿名命名空间和下面的 `KernelMain` 都留着，咱们只把 `run_image` 整个换成下面这样：

```cpp
void run_image() {
    Space   space;
    Context context{};
    Require(LoadUser(space, context, kPrograms[0].image, ""), "ELF load");
    for (;;) {
        const auto kTrap = RunUser(&context, space.satp());
        Require(kTrap.cause == rv64::kUserEcall, "unexpected trap");
        auto& args = context.args;
        if (args.call == Call::kExit) {
            Require(args.first == 0, "user exit");
            return;
        }
        context.pc += rv64::kEcallBytes;
        args.first = args.call == Call::kWrite ? WriteConsole(space, args.first, args.second) : -1;
    }
}
```

咱们把 `RunUser` 放进了循环，装入程序的 `LoadUser` 却留在了外面。咱们刚装完 ELF 的时候，`context.pc` 是文件头指定的入口，用户栈上还放了一个空字符串。等用户程序跑了一会儿，它用过的栈和写过的数据还留在原来的页里。您要是每轮都拿新的 `Space` 重新装一遍，就会丢掉用户程序做过的修改。而要是您不换 `Space`，眼下的 `LoadUser` 又会因 `space.satp() != 0` 拒绝往已有映射的地址空间装第二次。

每回从 `RunUser` 回来的时候，咱们都要核对 `cause`。假如您看到 `panic: unexpected trap`，不妨在 `Require` 的上一行临时加上 `Decimal(kTrap.cause);` 和 `Print("\n");`。您再运行一次看看，打印出来的数字是多少？要是读到了 13，用户程序遇到的就是加载页面故障。咱们该把 `kTrap.value` 和用户访存的指令对着看，不能光凭 `a7` 里的零就把它当作写请求处理。查完请您去掉临时打印。<RefLink :id="2" preview="scause 异常编号、stval 和 sepc" />

您再看退出分支。这回咱们要求应用正常退出时交回零，交回别的值就让实验报错。调用 `Exit` 的用户程序不会再得到处理器，所以这里用 `return` 离开 `run_image`，连 `pc` 也用不着改了。等咱们回到 `KernelMain`，局部变量 `space` 已经释放了它管理的页，咱们原来的页池检查恰好还能用。

只要用户请求的不是退出，咱们就得给它一个答复。碰到写请求的时候，咱们把原来 `args.first` 里的地址和 `args.second` 里的长度交给 `WriteConsole`。等它算出了结果，咱们再拿结果覆盖 `args.first`。如果用户给了个咱们没实现的编号，填回去的就是 -1。不管填的是哪一个值，咱们都得给 `pc` 加 4，否则用户程序连收到错误的机会都没有。

有个类型上的小问题，您可能已经发现了。`args.first` 用的是 `uintptr_t`，怎么存 -1？咱们这里用 RV64 的 LP64 配置，写进去的是 64 位无符号整数的最大值，也就是每一位都填了 1。咱们恢复寄存器时把这 64 位原样装回去，用户那边的 `EnvironmentCall` 声明返回 `long`，在这个目标上就读成了 -1。您要是在内核里用 `Decimal` 打印保存的无符号值，看到的会是个很大的正数。<RefLink :id="3" preview="C++ 的整数转换按目标类型的位宽取模" />

## 这回 sret 要去哪里

您顺着循环回到 `trap.S` 里的 `RunUser`，看看下面几行是怎么用 `context.pc` 的。咱们把内存里的 `context.pc` 又写回了 `sepc`，下一条要执行的用户指令这才有了着落。

```asm
    ld t0, CTX_PC(a0)
    csrw sepc, t0
    li t0, SSTATUS_SPIE
    csrw sstatus, t0
    csrw satp, a1
    sfence.vma
    fence.i
    mv t6, a0
    user_registers ld
    ld t6, CTX_T6(t6)
    sret
```

这里咱们只在写给 `sstatus` 的值里设置了 `SPIE`，用来选择返回特权级的 `SPP` 位是零，所以执行 `sret` 时回到 U 态。等用户页表重新生效了，`user_registers ld` 会把咱们改好的返回值装进 `a0`。您再看 `sret`，它从 `sepc` 指定的地址恢复执行，没有替咱们给地址再加一次 4。<RefLink :id="2" preview="SPP 为零时 SRET 返回用户态" />

咱们回到用户程序里，紧接着才会执行 `EnvironmentCall` 末尾的 `ret`。这次 `ret` 用的是恢复出来的用户 `ra`，所以写 `Write(...) == 3` 的那段用户代码终于有机会做比较了。

## 让 probe 把结果告诉咱们

到这儿请您暂时保留原来的 `probe`，在 WSL2 的 Bash 里跑一次。因为测试里要找的文字还没换，咱们这回只跑 `run`。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-06 --target run
```

```text
panic: user exit
```

您看，刚改完退出分支就报错了。咱们给 `LoadUser` 的参数从 `"2"` 改成了 `""`，原来的 `probe` 检查 `args[0]` 时就返回了 1。请您把这个小程序备份到工程外面，然后把 `user/diagnostics/probe.cpp` 全文临时换成下面的试验程序。

```bash
cd ~/cppos-lab/mine
mkdir -p ~/cppos-lab/lab/ch06
cp -n user/diagnostics/probe.cpp ~/cppos-lab/lab/ch06/probe-original.cpp
```

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    return Write("OK\n", 3) == 3 ? 0 : 1;
}
```

为了看清咱们进了几次用户态，请您在 `run_image` 的 `for (;;)` 正上方加上 `unsigned count = 0;`，循环体的第一行加上 `Require(++count <= 2, "third entry");`。照咱们刚才的写法，头一次进去是为了写 `OK`，第二次进去就该比较结果然后退出了。所以一到第三次，咱们就让内核停下来。请您再在 `auto& args = context.args;` 下面加上这几句：

```cpp
        Print("pc=");
        Decimal(context.pc);
        Print(" call=");
        Decimal(static_cast<uintptr_t>(args.call));
        Print(" a0=");
        Decimal(args.first);
        Print("\n");
```

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-06 --target run
llvm-objdump -d build-06/kernel-programs/probe.elf
```

笔者这里的串口输出是：

```text
pc=65598 call=0 a0=65638
OK
pc=65598 call=1 a0=0
user image released
```

怎么两回的 `pc` 一模一样，咱们不是刚加过 4 吗？请您用 Bash 的 `printf '%x\n' 65598` 把十进制换成十六进制，笔者在反汇编里找到了 `0x1003e`。您编译出来的位置可能有变化，请按自己的输出找。

```text
   1003a: 88b6         mv a7, a3
   1003c: 4801         li a6, 0x0
   1003e: 00000073     ecall
   10042: 8082         ret
```

这就有意思了。第一次咱们从 `0x1003e` 陷入，给保存的地址加 4，回去执行 `0x10042` 的 `ret`。等 `Main` 比较完结果返回了零，`UserStart` 又调用了 `Exit`。您看 `Exit` 走的也是同一个 `EnvironmentCall`，咱们自然又从 `0x1003e` 陷入了。可这回 `call` 已经变成了 1，您看到了用户程序做完比较才交回来的零。

## 把位置和结果分别改错一次

::: warning 请保留刚才限制次数的 Require
下面咱们故意让用户程序回到原来的指令。要是少了次数限制，程序就会不停地陷入内核。假如您忘记加限制又已经运行，请在另一个 WSL 终端里用 `pgrep -af qemu-system-riscv64` 核对本次 `build-06/kernel.elf` 对应的进程号。您只对核实过的进程执行 `kill`，补上限制以后咱们再试。
:::

请您只注释掉 `context.pc += rv64::kEcallBytes;`，用刚才的 `cmake --build build-06 --target run` 再跑。笔者这回只看到了一次 `OK`：

```text
pc=65598 call=0 a0=65638
OK
pc=65598 call=0 a0=3
panic: third entry
```

您看看第二行记录里的 3。咱们已经把第一次的写入结果填回了 `a0`，可用户程序没能走到后面的 `ret`，反倒原地又执行了 `ecall`，于是内核把 3 当作了下一次要读的地址。咱们没给第零页做映射，第二回写入当然失败了。假如您只数 `OK` 打印了几次，还真发现不了 `pc` 没改。

请您恢复加 4 的那一行。这回咱们只去掉 `auto& args = context.args;` 里的引用符号，改完就是 `auto args = context.args;` 了。这次笔者读到的是：

```text
pc=65598 call=0 a0=65638
OK
pc=65598 call=1 a0=1
panic: user exit
```

咱们这回确实回到了用户程序，连退出请求都发出来了，可退出值变成了 1。因为咱们把 3 写进了一份局部副本，`RunUser` 恢复的仍然是 `context` 里的旧地址。用户程序拿来跟 3 比的是地址 65638，当然不相等。这就是开头那道题答错的情形。

请您把 `auto&` 恢复，去掉 `count` 的声明、限制次数的 `Require` 和七行打印。再跑一次 `run` 的时候，您应该能看到 `OK` 后面跟着 `user image released`。

## 两个地址，哪一个管咱们回到 Main

笔者还想请您看看 `probe.elf` 里调用 `Write` 的那几行。咱们明明要回 `Main` 做比较，内核却只把 `pc` 改到了 `0x10042`，那 `Main` 里等着比较的指令地址是从哪儿来的？

```text
   10048: 00000517     auipc a0, 0x0
   1004c: 01e50513     addi a0, a0, 0x1e
   10050: 458d         li a1, 0x3
   10052: 00000097     auipc ra, 0x0
   10056: fc2080e7     jalr -0x3e(ra) <.text+0x14>
   1005a: 1575         addi a0, a0, -0x3
   1005c: 00a03533     snez a0, a0
```

请您顺手把前两句算一遍，`0x10048 + 0x1e` 得到的地址是 `0x10066`，换成十进制恰好是咱们刚才读到的 65638。再下一句还给 `a1` 装了个 3。这里咱们看到了 `Write` 的两个实参，那段文字的地址和要写的字节数。

您再看 `0x10056` 的 `jalr`。它把下一条指令的地址 `0x1005a` 留在 `ra` 里，然后咱们才跳到 `0x10014`。请您跟着笔者翻回前面一点的位置：

```text
   10014: 4601         li a2, 0x0
   10016: 4681         li a3, 0x0
   10018: 00000317     auipc t1, 0x0
   1001c: 02230067     jr 0x22(t1) <.text+0x3a>
```

咱们还得准备第三个参数和编号，`a2` 和 `a3` 都装了零。可这回编译器用 `t1` 算跳转地址，您在最后看见的也是 `jr`，没有重新给 `ra` 写返回地址。因为 `Write` 只打算把调用的结果原样交出去，笔者这次编译得到的代码干脆让 `EnvironmentCall` 直接回到 `Main`，省得再回 `Write` 里走一趟了。您换一组编译选项，哪怕看到中间多了几次普通函数调用也不要紧，咱们这里算的是上面这个文件。

等用户程序执行了 `ecall`，咱们保存的 `context.ra` 里还是 `0x1005a`，而 `context.pc` 里是 `0x1003e`。请您把 `ra` 和 `pc` 的值都写到纸上，只给 `pc` 的值加 4 就得到了 `0x10042`。`sret` 把咱们送到 `0x10042`，紧接着用户程序自己的 `ret` 才按 `ra` 回到 `0x1005a`。咱们的内核根本不用去反汇编 `Main`，也不用挨个数用户到底调用了多少层函数。

您再回头看 `0x1005a`，咱们从返回值里减去 3，`snez` 则在差不为零的时候把 `a0` 置为 1，差为零的时候就置为零。还记得咱们去掉引用以后读到的退出值 1 吗？用户程序当时算的是 65638 减去 3，结果当然不等于零。

## 用户程序要是报了个咱们没见过的编号

前面咱们试了正常的写入和退出。要是您故意往 `a7` 里放一个咱们没有分配的编号呢？您看 `run_image` 的条件表达式，没有找到 `kWrite` 时咱们只填了个 -1。给一个从没实现过的调用也改 `pc`，是不是有些多余了？

请您确认已经去掉上面的次数限制，再把 `user/diagnostics/probe.cpp` 临时换成下面的程序。咱们这回得进三次用户态，您要是忘了去掉限制，还没等第三次进去就会看到熟悉的 `panic: third entry`。

```cpp
#include "user/runtime/runtime.hpp"
#include "kernel/device/rv64/cpu.hpp"

int Main([[maybe_unused]] const char* args) {
    if (rv64::Invoke(Call::kInvalid) != -1) {
        return 1;
    }
    if (Write("OK\n", 3) != 3) {
        return 2;
    }
    return 0;
}
```

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-06 --target run
```

```text
OK
user image released
```

咱们把输出安排在检查错误码之后，所以您一看到 `OK` 就知道，头一次的请求虽然没办成，用户程序还是拿到了 -1，而且能继续发起正常请求。假如只给认识的请求加 4，这个程序连后面的 `Write` 都没机会调用。这里请您不要去掉加 4 的代码重试，咱们已经拿掉了次数限制。

笔者想把未知编号和 `unexpected trap` 再区分一下。前者的用户程序执行了咱们认识的 `ecall`，只有它请求的服务咱们没有提供，所以能按约定给它报错。后者连引起异常的指令都未必是 `ecall`。您要是遇到了一次读内存的异常，随手给保存的地址加上 4，既不一定跳到了下一条指令，也没有给等待读取结果的寄存器一个有意义的值。咱们这个小内核暂时选择报错停机。

您可以把 `probe` 留在刚刚验证过错误返回的状态。下一篇咱们就让这个临时的 `probe` 退场，[换上正式的 hello](./05-hello.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="RISC-V International" title="Machine-Level ISA: Environment Call and Breakpoint, Trap-Return Instructions" url="https://docs.riscv.org/reference/isa/v20250508/priv/machine.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA: sstatus, sepc, scause and stval" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="3" author="ISO C++ Working Group" title="C++ working draft: Integral conversions" url="https://eel.is/c++draft/conv.integral" />
</ReferenceCard>
