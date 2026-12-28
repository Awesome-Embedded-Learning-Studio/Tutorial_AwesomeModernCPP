---
title: "一个 .S 文件从上到下：节、标签、宏，还有 sfence.vma"
description: "这是本站唯一一篇专门讲汇编语法的。对着第 4 站的 trap.S 认一遍 .section 的标志、.equ 常量、局部数字标签、.macro 和 .irp 怎么展开，再把它单独编一遍，数一数一个宏展开成了多少条指令，末尾说清换完页表以后为什么要跟 sfence.vma 和 fence.i。"
chapter: 0
order: 4
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 一个 .S 文件从上到下：节、标签、宏，还有 sfence.vma

第一站的启动代码是七行汇编，第四站的 `trap.S` 有七十多行。两份文件里都有一些以点开头的东西，`.section`、`.equ`、`.macro`、`.balign`，它们不是指令，处理器读不到它们，是写给汇编器看的。这篇咱们把这类写法认一遍，再把 `trap.S` 单独编出来，看看宏到底展开成了什么。写汇编的活儿还是留给后面各站，这里只教您读懂。

## 以点开头的，都是写给汇编器的

先看第一站 `boot.S` 的头两行。

```asm
.section .text.boot,"ax"
.equ SSTATUS_SIE, 1 << 1
```

`.section` 说的是接下来的东西放进哪个节。ELF 文件把代码和数据分成一个个节，链接脚本再按节名把它们摆到内存里。`.text.boot` 是咱们自己起的名字，链接脚本里有一句专门把它放在最前面，处理器一开机就从那里取指令。引号里的 `ax` 是节的标志，`a` 是可分配，`x` 是可执行。往后您还会碰到 `w`，可写，`.data` 和 `.bss` 都带着它。

咱们把 `boot.S` 单独编一下，用 `llvm-readelf` 看节的标志。

```bash
mkdir -p ~/cppos-lab/lab/prereq-04
cd ~/cppos-lab/reference13
clang --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 -mno-relax \
    -c boot/boot.S -o ~/cppos-lab/lab/prereq-04/boot.o
llvm-readelf -S ~/cppos-lab/lab/prereq-04/boot.o | grep -E "Name|text"
```

```text
  [Nr] Name              Type            Address          Off    Size   ES Flg Lk Inf Al
  [ 2] .text             PROGBITS        0000000000000000 000040 000000 00  AX  0   0  2
  [ 3] .text.boot        PROGBITS        0000000000000000 000040 00003a 00  AX  0   0  1
```

`Flg` 那一列的 `AX` 就是引号里那两个字母。`.text` 是空的，因为咱们没往默认的代码节里放东西，全部进了 `.text.boot`。

`.equ` 给一个数起名字，和 C++ 里的 `constexpr` 常量是一回事，`SSTATUS_SIE` 就是 `2`。它不占内存，编出来的目标文件里只会多一个绝对符号。`.global` 把一个符号声明成全局的，别的文件才能引用它。咱们把 `trap.S` 也单独编出来，用 `llvm-nm` 看一眼。

```bash
clang --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 -mno-relax \
    -c kernel/device/rv64/trap.S -o ~/cppos-lab/lab/prereq-04/trap.o
llvm-nm -n ~/cppos-lab/lab/prereq-04/trap.o
```

```text
0000000000000000 T RunUser
0000000000000001 a SBI_PUTCHAR
0000000000000008 a SBI_SHUTDOWN
0000000000000008 a WORD_BYTES
0000000000000020 a SSTATUS_SPIE
0000000000000078 a offset
0000000000000080 a KERNEL_FRAME
00000000000000d4 t from_user
00000000000000f8 a CTX_T6
0000000000000100 a CTX_PC
```

大写的 `T` 是全局的代码符号，`RunUser` 带着 `.global`，C++ 那边声明的 `extern "C" Trap RunUser(...)` 找的就是它。小写的 `t` 是局部的代码符号，`from_user` 只有这一份文件里认得，它是陷入入口，不需要外面的谁来调用。小写的 `a` 是绝对符号，全是 `.equ` 起的名字，右边那列就是它们的值。您看 `SBI_PUTCHAR` 是 1，`SBI_SHUTDOWN` 是 8，第六篇咱们会用到这两个数。

## 标签和注释

`_start:` 这种写法叫标签，它就是接下来那条指令的地址。名字前面加了 `.global`，全工程都找得到，没加的只有本文件认得。

还有一类标签只有数字，`1:`、`2:`、`3:`。数字标签可以重复用，引用的时候写 `1b` 是往回找最近的一个 `1:`，`1f` 是往前找。第一站清零循环里 `j 1b` 跳回循环开头，`bgeu t0, t1, 2f` 跳到循环后面的 `2:`，用的就是这个办法。 <RefLink :id="1" preview="数字局部标签可以重复定义，b 往后找，f 往前找。" /> 这样写省得给每个跳转目标起名字。

`#` 后面到行尾是注释，和 C++ 的 `//` 一样。`trap.S` 的第一行就是一句注释，告诉读的人寄存器的排法要和 `trap.hpp` 对得上。

## 宏是给汇编器看的循环

`trap.S` 里最显眼的是两个宏。咱们先看第一个。

```asm
.macro kernel_registers op
    .set offset, 0
    .irp reg,ra,gp,tp,s0,s1,s2,s3,s4,s5,s6,s7,s8,s9,s10,s11
        \op \reg, offset(sp)
        .set offset, offset + WORD_BYTES
    .endr
.endm
```

`.macro` 到 `.endm` 之间是一段模板，`kernel_registers` 是名字，`op` 是参数。模板里 `\op` 和 `\reg` 是占位符，汇编器会把实参填进去。`.irp` 到 `.endr` 是一个循环，`reg` 依次取后面那串寄存器名，每取一个，就把中间那行展开一次。`.set` 定义一个汇编时的变量，`offset` 从 0 开始，每展开一次加 8。

所以 `kernel_registers sd` 这一句，就是把 `sd` 填进 `\op`，把 15 个寄存器名依次填进 `\reg`，展开成 15 条 `sd`。等咱们要读回来，把 `sd` 换成 `ld` 就行，寄存器名和偏移一个字都不用改。 <RefLink :id="2" preview=".macro 定义宏，.irp 按列表重复展开，.set 设置汇编时的符号。" />

第二个宏换了个花样，列表里放的是编号。

```asm
# Register x31 (t6) holds the context pointer until the last access.
.macro user_registers op
    .irp index,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30
        \op x\index, (\index * WORD_BYTES)(t6)
    .endr
.endm
```

`x\index` 拼出来的是 `x1`、`x2` 这样的编号名，和上一篇的 `ra`、`sp` 指的是同一个寄存器，源文件里写编号，反汇编里印别名。这里用编号是因为编号乘 8 正好是它在 `Context` 里的偏移，第四站排结构的时候就是照这个算的。

宏是汇编器的活儿，处理器执行的时候没有这个循环。您把刚才编出来的 `trap.o` 反汇编，就能看到展开的结果。咱们只截 `RunUser` 到 `from_user` 之间的一段，用 `grep` 数一数 `sd` 和 `ld` 各有几条。

```bash
llvm-objdump -d ~/cppos-lab/lab/prereq-04/trap.o | sed -n '/<RunUser>:/,/<from_user>:/p' > runuser.dis
grep -c "sd" runuser.dis
grep -c "ld" runuser.dis
head -20 runuser.dis
```

```text
16
32
0000000000000000 <RunUser>:
       0: 7119         	addi	sp, sp, -0x80
       2: e006         	sd	ra, 0x0(sp)
       4: e40e         	sd	gp, 0x8(sp)
       6: e812         	sd	tp, 0x10(sp)
       8: ec22         	sd	s0, 0x18(sp)
       a: f026         	sd	s1, 0x20(sp)
       c: f44a         	sd	s2, 0x28(sp)
       e: f84e         	sd	s3, 0x30(sp)
      10: fc52         	sd	s4, 0x38(sp)
      12: e0d6         	sd	s5, 0x40(sp)
      14: e4da         	sd	s6, 0x48(sp)
      16: e8de         	sd	s7, 0x50(sp)
      18: ece2         	sd	s8, 0x58(sp)
      1a: f0e6         	sd	s9, 0x60(sp)
      1c: f4ea         	sd	s10, 0x68(sp)
      1e: f8ee         	sd	s11, 0x70(sp)
      20: 00253023     	sd	sp, 0x0(a0)
```

`sd` 有 16 条，15 条来自宏，偏移从 `0x0` 一路排到 `0x70`，每条隔 8 个字节。多出来的那条是 `sd sp, 0x0(a0)`，咱们自己写的，把内核栈指针存进上下文的开头。`ld` 有 32 条，30 条来自 `user_registers ld`，把用户的 `x1` 到 `x30` 从上下文里装回来，另外两条是取 `pc` 和最后取 `t6`。

开头那句 `addi sp, sp, -0x80` 也顺便看一眼。`0x80` 是 `KERNEL_FRAME`，`trap.S` 里用 `.equ` 把它定成 16 个机器字，宏要存 15 个寄存器，留一格按 16 字节对齐，和第二篇讲的栈对齐是一回事。

## .balign 4 和那条凑数的 nop

`RunUser` 的末尾是 `sret`，反汇编里它在 `0xce`，占 2 字节，下一条本该是 `0xd0`。可 `from_user` 的标签却在 `0xd4`，中间的 `0xd2` 填了一条 `nop`。这是 `.balign 4` 干的，它要求接下来的内容从 4 的整数倍地址开始，差几个字节就用 `nop` 补几个。

```asm
    sret

.balign 4
from_user:
    csrrw t6, sscratch, t6
```

为什么非要 4 字节对齐？`from_user` 的地址要写进 `stvec` 寄存器，而 `stvec` 只存地址的高位，最低两位另作他用，所以规范要求它的基址必须按 4 字节对齐。<RefLink :id="3" preview="stvec 的 BASE 字段必须按 4 字节对齐，低两位存放模式。" /> 不补这一下，`csrw stvec, t0` 写进去的地址就少了两位的精度。

## 换完页表，为什么还要两条同步指令

`RunUser` 的中段有连续三条，前一条第四站会专门讲，后两条咱们在这里说清。

```text
      44: 18059073     	csrw	satp, a1
      48: 12000073     	sfence.vma
      4c: 0000100f     	fence.i
```

`csrw satp, a1` 把用户程序的页表交给处理器，从这一刻起，处理器取地址要先查页表。可处理器为了快，会把查过的结果记在一块缓存里。规范写得很清楚，往 `satp` 里写数并不会让这块缓存作废，页表换了、缓存里还是老结果，取指就可能取到别处去。`sfence.vma` 就是通知处理器，缓存里和页表有关的东西全部作废，下次老老实实重新查。<RefLink :id="4" preview="写 satp 不会自动让地址翻译缓存失效，需要 SFENCE.VMA。" />

`fence.i` 管的是另一件事。第四站咱们把用户程序的指令一个字节一个字节写进内存，然后才跳过去执行。写内存用的是 `sd`，取指令用的是另一条通路，两边不保证看到的是同一份东西。`fence.i` 让处理器丢掉之前取好的指令，重新从内存里读，这样跳过去执行的才是刚写进去的那几条。<RefLink :id="5" preview="fence.i 让后续的取指看到之前写入内存的指令。" />

::: warning
这两条指令在 QEMU 里省掉也多半看不出问题，因为模拟器没有真正的指令缓存和 TLB。换了真正的硬件，少了它们就是随机地执行到旧指令、取到旧页表，查起来非常费劲。请您按参考工程的写法把它们留着。
:::

一个 `.S` 文件的东西就这么几样。以点开头的写给汇编器，标签标地址，宏是汇编时的循环，剩下的才是处理器一条条执行的指令。汇编说完了，接下来回到硬件。[下一篇咱们进到三个特权级和它们的寄存器](./05-privilege-csr.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="GNU Binutils" title="Using as: Symbol Names, Numeric Local Labels" url="https://sourceware.org/binutils/docs/as/Symbol-Names.html#Numeric-Local-Labels" />
  <ReferenceItem :id="2" author="RISC-V Assembly Programmer’s Manual contributors" title="RISC-V Assembly Programmer’s Manual: Directives, Macros" url="https://github.com/riscv-non-isa/riscv-asm-manual/blob/c9cf23dbf1e543cefc8e155239dc6bebb8876e08/src/asm-manual.adoc" />
  <ReferenceItem :id="3" author="RISC-V International" title="Supervisor-Level ISA: Supervisor Trap Vector Base Address Register stvec" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="4" author="RISC-V International" title="Supervisor-Level ISA: satp Register and SFENCE.VMA" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="5" author="RISC-V International" title="Zifencei Extension for Instruction-Fetch Fence, Version 2.0" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/zifencei.html" />
</ReferenceCard>
