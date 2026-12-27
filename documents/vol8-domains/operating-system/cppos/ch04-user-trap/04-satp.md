---
title: "写好 satp，页表从这一刻开始管地址翻译"
description: "保存内核调用现场，布置陷入入口，在 GDB 里观察写 satp 之后处理器从哪里取下一条指令。"
chapter: 4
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

# 写好 satp，页表从这一刻开始管地址翻译

笔者想请您在动手以前猜一下，咱们用上页表以后，处理器拿着哪个地址去查这棵树？

要是您觉得是[刚填进去的用户入口](./03-context.md) `0x10000`，咱们在 `sret` 前面多放几条指令试试。等咱们写完 `satp`，紧挨着它的可还是内核里的指令。要是处理器连紧挨着的下一条指令都取不到，咱们后面准备得再好也没用了。

## 让内核来调用 RunUser

请您在 Ubuntu 终端里敲 `cd ~/cppos-lab/mine`，用 `nano kernel/device/rv64/cpu.hpp` 打开上回写的头文件。在原有的 `namespace rv64 {` 下面、`enum class Service` 上面加这一行：

```cpp
inline constexpr uintptr_t kUserEcall = 8;
```

这里咱们给用户态环境调用的异常编号起了个名字。您往下看几行还有个 `kShutdown = 8`，那个 8 是请求固件关机用的服务号。哪怕咱们把用户程序里的 `a7` 一直留成零，处理器仍然会为用户态的 `ecall` 报 8。

再请您打开 `boot/kernel.cpp`，在原来的 `trap.hpp` 前面包含 `cpu.hpp`，把上回打印地址的几行换成对 `RunUser` 的调用。咱们连返回以后检查结果的代码一起写好，下面是改完的整个文件。

```cpp
#include <stddef.h>
#include <stdint.h>

#include "kernel/device/rv64/cpu.hpp"
#include "kernel/device/rv64/trap.hpp"
#include "kernel/drivers/console.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "kernel/memory/space.hpp"

extern "C" const unsigned char kProbe[];
extern "C" const size_t kProbeSize;

extern "C" void KernelMain() {
    {
        constexpr uintptr_t kExpected = 42;
        Context context{};
        context.pc = memory::kImageBegin;
        context.sp = memory::kUserTop;
        Space space;
        Require(space.create() && space.map(context.pc, Access::kExecute, kProbe, kProbeSize),
                "code");
        Require(space.map(context.sp - memory::kPageSize, Access::kWrite), "stack");
        const auto kTrap = RunUser(&context, space.satp());
        Require(kTrap.cause == rv64::kUserEcall && context.args.first == kExpected, "user ecall");
        Print("U-mode ecall: ");
        Decimal(context.args.first);
        Print("\n");
    }
    Require(Pages::self().available() == memory::kPageCount, "leaked tree");
    Print("back in supervisor mode\n");
    Shutdown();
}
```

咱们暂时还走不到 `Require(kTrap.cause ...` 那一行。笔者想把切换页表和进入用户态分两回调试，为此还要在汇编里面给自己留一个能够随时关机的地方。

## 内核把返回地址留在哪儿？

咱们敲 `nano kernel/device/rv64/trap.S`，把下面的几段按顺序写进新文件。请您尤其留意汇编里的反斜杠，后面跟的是汇编器要替换的名字。

```asm
.text
.equ WORD_BYTES, 8
.equ SSTATUS_SPIE, 1 << 5
.equ SSTATUS_SPP, 1 << 8
.equ CTX_PC, 32 * WORD_BYTES
.equ CTX_T6, 31 * WORD_BYTES
.equ KERNEL_FRAME, 16 * WORD_BYTES
.equ SBI_PUTCHAR, 1
.equ SBI_SHUTDOWN, 8

.macro kernel_registers op
    .set offset, 0
    .irp reg,ra,gp,tp,s0,s1,s2,s3,s4,s5,s6,s7,s8,s9,s10,s11
        \op \reg, offset(sp)
        .set offset, offset + WORD_BYTES
    .endr
.endm
```

您可以把 `kernel_registers sd` 当作一行待展开的文字来读。`.macro` 给它取了名字，`op` 就是咱们传进去的 `sd`。`.irp` 每取出一个新的寄存器名替换 `reg`，汇编器就把里面的文字展开一次。头一回咱们得到了 `sd ra, 0(sp)`，再展开就成了 `sd gp, 8(sp)`。偏移每次加 8 也是汇编器算的，处理器执行的时候没有这个循环。等咱们要读回来，只要把传进去的 `sd` 换成 `ld`，寄存器和偏移的对应关系一处都不用改。

咱们把 `ra`、`gp`、`tp` 和 `s0` 到 `s11` 数了一遍，明明只用了 15 个位置。怎么 `KERNEL_FRAME` 给了 16 个？因为咱们得给调用 `RunUser` 的内核保留栈的 16 字节对齐。假如只减掉寄存器占的 120 字节，原本对齐的 `sp` 反倒差了 8 个字节。所以笔者干脆多留 8 个字节，凑成了 128 字节的栈帧。<RefLink :id="1" preview="标准 RV64 调用约定要求栈指针按 128 位对齐。" />

请您在宏定义后面写上函数入口。这里 `a0` 里装的是 `&context`，`a1` 则是 `space.satp()` 的返回值。

```asm
.balign 4
.global RunUser
RunUser:
    addi sp, sp, -KERNEL_FRAME
    kernel_registers sd
    sd sp, 0(a0)
    la t0, from_user
    csrw stvec, t0
    csrw sscratch, a0
    ld t0, CTX_PC(a0)
    csrw sepc, t0
    li t0, SSTATUS_SPIE
    csrw sstatus, t0
    csrw satp, a1
    sfence.vma
    fence.i
    j supervisor_fault
```

咱们减完 `sp` 才执行 `sd sp, 0(a0)`。所以上一回留给 `kernel_sp` 的头八个字节里面，存的是已经腾出了 128 字节以后的栈指针。您要是存了减以前的值，回来以后用 `ld ra, 0(sp)` 取到的就不是刚才存的那个返回地址了。

## 还没去用户态，怎么就得写回来的地址了？

咱们把 `stvec`、`sscratch` 这一类寄存器叫作控制与状态寄存器，您常见到的英文缩写是 CSR。`csrw` 用右边的整数寄存器去写左边的 CSR。请您找出上面往 CSR 里写地址的几行，地址各不相同。

`la t0, from_user` 把标号的地址交给 `t0`，咱们再把它写进 `stvec`。这是将来陷入主管态时处理器要去的地方。下面咱们让标号按四字节对齐，地址的低两位自然都是零，正好选了直接模式，交给主管态的陷入都从这里开始。哪怕第一条用户指令就取失败了，也得有个地方让处理器报告这件事呀。

还记得咱们上回想找个地方存 `&context` 吗？笔者用的就是 `sscratch`。哪怕用户程序改了所有可写的通用寄存器，咱们回到主管态还可以从这里取回指针。处理器并不知道咱们放了个指针进去，更不会替咱们顺着它保存寄存器。

您再看 `csrw sepc, t0` 前面的 `ld`，它拿的是 `Context` 末尾的 `pc`，也就是将来 `sret` 要去执行的 `0x10000`。<RefLink :id="2" preview="stvec 的直接模式、主管态暂存寄存器与异常程序计数器。" />

咱们给 `sstatus` 写入的数只有第 5 位 `SPIE` 是一。那第 8 位 `SPP` 自然就是零了，所以执行 `sret` 时咱们会回到用户态。`SPIE` 留给返回时恢复主管态的中断使能位 `SIE` 用。您别把这句理解成只改第 5 位，`csrw` 写的是整个寄存器，其他可写位也跟着受了影响。这里是刚启动的单核实验，还没有要保留的其他任务状态。读回来的值也可能含有硬件固定的位。

请您把下面这段接到文件末尾。上面暂时多写的 `j supervisor_fault` 就跳到这里，打完一个叹号就请机器态的 OpenSBI 关机。因为咱们还没写处理陷入的指令，所以 `from_user` 和 `supervisor_fault` 暂时指向同一条指令。

```asm
.balign 4
from_user:
supervisor_fault:
    li a0, '!'
    li a7, SBI_PUTCHAR
    ecall
    li a7, SBI_SHUTDOWN
    ecall
    j supervisor_fault
```

笔者特意没在这里调用 C++ 的 `Print`。您看这几行连栈都没碰过，哪怕进来的时候栈指针不可靠，咱们起码还可以试着通知固件打个字符。要是处理器连这里的指令都取不到，当然也就看不到叹号了。

## 写完 satp，下一条指令在哪儿？

请您用 `nano cmake/rv64.cmake` 打开构建配置。咱们在 `cppos_image` 里找到原来编译 `cpu.S` 的那一行，把刚写的 `trap.S` 添到它上面。您改完了应该能看到这两行：

```cmake
        kernel/device/rv64/trap.S
        kernel/device/rv64/cpu.S
```

您可以在终端里拿参考工程的构建配置比一下。`diff` 没输出就说明文件的内容相同。要是有差别也别急着覆盖自己的文件，咱们要确认的是 `cppos_image` 编进了刚写的汇编文件。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
ref=~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch04-user-trap
diff -u "$ref/cmake/rv64.cmake" cmake/rv64.cmake
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-04 -G Ninja
cmake --build build-04 --target debug
```

请您在第二个 Ubuntu 窗口里查出写 `satp` 那一行的行号，咱们接着启动 GDB：

```bash
cd ~/cppos-lab/mine
grep -n 'csrw satp, a1' kernel/device/rv64/trap.S
gdb-multiarch -q build-04/kernel.elf
```

笔者把前面两段之间留了一行空行，下面用 `grep` 查出的行号下断点。您要是多写了几行注释，请按自己查到的行号替换冒号后面的数字。

```text
target remote 127.0.0.1:1234
tbreak *RunUser
continue
set $ctx = $a0
info registers sp a0 a1 satp
x/gx $ctx+16
x/gx $ctx+256
tbreak kernel/device/rv64/trap.S:32
continue
x/i $pc
```

如果 `x/i $pc` 显示的还没到 `csrw satp,a1`，请您用 `si` 一次走一条，每走一步都用 `x/i $pc` 看看走到了哪儿。咱们趁 `a0` 还没换掉，用 `set` 把指针存进调试器自己的变量 `$ctx`。用 `x/gx` 咱们一次按十六进制读出八个字节，刚才读的两个位置应该分别是 `0x800000` 和 `0x10000`。

```text
info registers satp stvec sscratch sepc sstatus sp
x/gx $ctx
si
info registers pc satp priv
x/i $pc
```

咱们拿笔者这次运行的数算一回。`RunUser` 刚进来的 `sp` 是 `0x80510ee0`，等走到了写 `satp` 的地方，`sp` 和 `$ctx` 指向的头八个字节都已经是 `0x80510e60`，正好少了 `0x80`。执行完写入的指令以后，笔者摘了下面几行。为了方便在网页上看，后面的调试器输出也都把制表符换成了空格。

```text
pc             0x80200684   0x80200684 <RunUser+72>
satp           0x8000000000080400   -9223372036854250496
priv           0x1  prv:1 [Supervisor]
```

您看 `satp` 左边的十六进制数就好。开头的 8 占了最高四位，选的是 Sv39，中间留给地址空间编号的位全是零，低 44 位的根页号是 `0x80400`。咱们把它左移 12 位，得到物理地址 `0x80400000`。上回写的 `Space::satp()` 就是把根页的地址反过来右移 12 位，再配上最高的那个 8。咱们从函数拿到的只是计算结果，执行了 `csrw satp, a1` 才用上它。

您再看 `pc`，咱们这会儿仍然在主管态，下一条要执行的 `sfence.vma` 在 `0x80200684`。翻到 `Space::create()` 就能找到从 `0x80200000` 开始的那项映射，咱们给整整 2 MiB 都开了主管态的执行权限，翻译出来的物理地址和虚拟地址一样。所以处理器还能接着执行咱们写的内核代码。

那咱们存进 `sscratch` 的指针还能用吗？从 `0x80400000` 开始还有一项可读写的恒等映射。您刚才看到的内核栈和栈上的 `context` 都落在里面，换了页表也能用原来的地址找回来。

咱们为什么紧跟着又写了两条带 `fence` 的指令呢？因为处理器可以把用过的翻译结果缓存起来，咱们下回访问同一页时就不用再从根页走起了。可是光写 `satp` 既不保证清掉缓存的旧记录，也不能保证处理器下次查表就能看到咱们刚写的表项。所以咱们在这颗核上用不带参数的 `sfence.vma` 同步地址翻译。<RefLink :id="2" preview="写 satp 与执行 SFENCE.VMA 的不同效果。" />

您再想想，前面咱们还往物理页里写了八个字节。哪怕查表找对了页面，接下来处理器取指的时候，能看见咱们刚才当作数据写进去的内容吗？咱们再补上 `fence.i`，让本核后面的取指也能看见它们。<RefLink :id="3" preview="FENCE.I 同步同一硬件线程上的指令写入和取指。" />

::: warning
咱们这个中间版本敲 `continue` 以后就应该看到一个 `!`。这是咱们自己在主管态跳过去打的，这会儿咱们还没写进入用户态的 `sret` 呢。如果您怀疑是出了异常才看到的叹号，咱们可以在继续之前加个临时断点 `tbreak *from_user`。等停下来了再用 `info registers scause sepc` 对照刚才的 `sepc`。若写完 `satp` 就取不到下一条指令了，连处理异常的入口也可能无法执行。请您中止调试，核对 `Space::create` 的内核代码映射和 `a1` 里的根页号。改完了得重新构建再启动调试，免得您调的还是旧镜像。
:::

请您让 GDB 执行 `continue`，等关机了再用 `quit` 退出调试器。咱们下一回要删掉临时加的跳转，[把用户的 sp 装进处理器](./05-sret.md)。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="RISC-V International" title="Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA: Supervisor CSRs and SFENCE.VMA" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
<ReferenceItem :id="3" author="RISC-V International" title="Zifencei Extension for Instruction-Fetch Fence" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/zifencei.html" />
</ReferenceCard>
