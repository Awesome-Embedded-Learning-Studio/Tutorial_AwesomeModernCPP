---
title: "三个特权级，各自的寄存器谁能动？"
description: "RISC-V 有三个特权级，OpenSBI 住在机器态，咱们的内核住在 Supervisor 态，用户程序住在用户态。这篇说清 CSR 是什么、地址怎么编进指令里，把内核会碰的 Supervisor 态寄存器列成一张带地址的表，对着横幅算一遍 medeleg 和 mideleg，再故意在 Supervisor 态读一次 mstatus，看处理器怎么反应。"
chapter: 0
order: 5
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 三个特权级，各自的寄存器谁能动？

第一站开机的时候，咱们看到 OpenSBI 打出了一行 `Domain0 Next Mode : S-mode`，当时说这是固件准备让内核运行在 Supervisor 态。可 Supervisor 态到底比机器态少了什么？用户程序又比 Supervisor 态少什么？这些差别有一个很具体的样子，就是每个级别能碰的寄存器不一样。这篇咱们把三个级别数一遍，再把它们的寄存器列成表。

## 三层楼，各住着谁

RISC-V 的特权级有三个，权限从高到低是机器态、Supervisor 态、用户态，规范里写成 M、S、U。 <RefLink :id="1" preview="RISC-V 特权架构的三个特权级 M、S、U。" /> 您可以这样理解，级别决定了当前执行的代码能做哪些事。有的指令只有高级别才能执行，低级别的代码执行了它，处理器不会照办，而是报告一次异常，把执行权交给更高级别的代码去处理。

咱们这台虚拟机上的三层楼，住户是这样的。

| 级别 | 谁住在里面 | 能碰哪些寄存器 |
| --- | --- | --- |
| 机器态 M | OpenSBI 固件 | 全部，包括 `mstatus`、`mepc`、`medeleg` 这些 M 态的 |
| Supervisor 态 S | 咱们的 cppos 内核 | Supervisor 态的 `sstatus`、`satp`、`sepc` 这些，碰不到 M 态的 |
| 用户态 U | `hello`、`shell` 这些用户程序 | 几乎什么都碰不到，想读写 CSR 也是非法指令 |

第一站的 `csrw sie, zero` 是在 Supervisor 态关中断，第四站的 `sret` 是从 Supervisor 态回到用户态，第九站的 `csrs sie, a0` 是在 Supervisor 态打开定时器中断。咱们写的内核一辈子都住在 Supervisor 态，M 态的寄存器一个都碰不到，这不是 OpenSBI 小气，是处理器硬件不答应。这篇末尾笔者会让您亲手试一次。

## CSR 不在内存里

`status`、`satp` 这些东西叫控制与状态寄存器，英文是 Control and Status Register，缩写 CSR。它们不在内存里的某个地址上，处理器另外给它们编了一套号，12 位，和内存地址不是一回事。读写它们用的是专门的指令，`csrr` 是读，`csrw` 是写，`csrs` 是把某几位置 1，`csrc` 是把某几位清 0。名字里 `csr` 后面那个字母就是操作，`r` 读、`w` 写、`s` 置位、`c` 清位。 <RefLink :id="2" preview="Zicsr 扩展定义的六条 CSR 指令。" />

还有两条一次干两件事的，`csrrw` 是读出旧值的同时写入新值，`csrrs` 是读出旧值的同时把某几位置 1。第四站的陷入入口第一句就是 `csrrw t6, sscratch, t6`，一条指令把上下文的指针换进 `t6`，用户的 `t6` 一个字节都没丢。

每条指令后面再带一个 `i`，像第一站那句 `csrci sstatus, SSTATUS_SIE`，意思是源操作数不走寄存器，直接写在指令里，只有 5 位。

CSR 的编号就编在指令里。咱们把第一站的两句拿 `llvm-mc` 翻一下，第三篇教过的办法。

```bash
echo "0x73 0x10 0x40 0x10" | llvm-mc -disassemble -triple=riscv64
echo "0x73 0x00 0x20 0x10" | llvm-mc -disassemble -triple=riscv64
```

```text
	csrw	sie, zero
	sret
```

第一条的机器码是 `10401073`，中间那几位 `104` 就是 `sie` 的编号。您再回头看第四篇 `RunUser` 的反汇编，`csrw stvec, t0` 的机器码是 `10529073`，`csrw sscratch, a0` 是 `14051073`，`csrw sepc, t0` 是 `14129073`，`csrw satp, a1` 是 `18059073`。每条的高 20 位里都藏着目标寄存器的编号，反汇编器就是靠它印出 `stvec`、`sscratch` 这些名字的。

## 内核会碰的寄存器，一张表

Supervisor 态的寄存器不少，咱们这个内核用到的就下面这些。笔者把编号也列上，您在反汇编里看到机器码，可以对着查。

| 寄存器 | 编号 | 谁往里写 | 咱们拿它干什么 |
| --- | --- | --- | --- |
| `sstatus` | `0x100` | 咱们和硬件都写 | Supervisor 态的总状态，`SIE` 位管 Supervisor 态要不要收中断，`SPP` 位记着陷入前是哪个级别，`SPIE` 位存陷入前的 `SIE` |
| `sie` | `0x104` | 咱们写 | 中断的分项开关，第 5 位 `STIE` 管定时器中断 |
| `sip` | `0x144` | 硬件写，咱们只读 | 中断的排队情况，第 5 位 `STIP` 为 1 表示定时器中断在等 |
| `stvec` | `0x105` | 咱们写 | 陷入入口的地址，陷入一来 `pc` 就跳到这里 |
| `sepc` | `0x141` | 硬件写 | 陷入那一刻的 `pc`，`sret` 回去就靠它 |
| `scause` | `0x142` | 硬件写 | 这次陷入的原因，最高位区分中断和异常 |
| `stval` | `0x143` | 硬件写 | 附加信息，访问出错时是出错的地址，非法指令时是指令的机器码 |
| `satp` | `0x180` | 咱们写 | 选页表，第三站整站在讲它 |
| `sscratch` | `0x140` | 咱们写 | 一个便签，咱们拿来放上下文的指针 |

每一项的位定义都在特权规范的 Supervisor 态一章里，<RefLink :id="3" preview="Supervisor 态的 sstatus、sie、sip、stvec、sepc、scause、stval、satp 和 sscratch 寄存器。" /> 咱们用到哪一位讲哪一位，第六篇讲陷入的时候会把 `sstatus` 的三位和 `sepc`、`scause`、`stval` 串起来。

机器态也有一套，`mstatus`、`mie`、`mip`、`mtvec`、`mepc`、`mcause`、`mtval`，名字前面换成 `m`，意思和 Supervisor 态的一一对应。咱们在 Supervisor 态一个都读写不了，认个脸就行，GDB 倒是能替咱们看一眼。

## 用 GDB 看一眼这些寄存器

第二篇您在 `_start` 停过一次，这回咱们多看几样。第一个窗口还是 `cmake --build build --target debug`，第二个窗口 GDB 连上以后，停在 `_start` 再读。

```text
target remote 127.0.0.1:1234
tbreak *_start
continue
info registers sstatus sie sip stvec sepc scause stval satp sscratch
info registers medeleg mideleg
```

```text
sstatus        0x8000000200006000	-9223372028264816640
sie            0x0	0
sip            0x20	32
stvec          0x80200000	2149580800
sepc           0x0	0
scause         0x0	0
stval          0x0	0
satp           0x0	0
sscratch       0x0	0
medeleg        0xf4b509	16037129
mideleg        0x1666	5734
```

咱们一行一行看。`satp` 是 0，处理器还没在用任何页表，第三站开头咱们还会读到这个 0。`sip` 是 `0x20`，第 5 位是 1，定时器中断已经在排队了，可 `sie` 是 0，分项开关没开，它进不来。`stvec` 里已经是 `0x80200000`，正是咱们内核的入口，这是固件留下的值。最后两行是 M 态的委托寄存器，GDB 走的是调试通道，不受特权级的限制，咱们自己的代码可读不到它们。

## 固件把哪些事交给了咱们

`medeleg` 和 `mideleg` 两个寄存器管的是委托。机器态可以把某些异常、某些中断直接交给 Supervisor 态处理，不用先经过固件。`medeleg` 管异常，`mideleg` 管中断，第几位是 1，编号为几的那件事就交给 Supervisor 态。 <RefLink :id="4" preview="机器态的异常委托寄存器 medeleg 和中断委托寄存器 mideleg，第 i 位对应编号为 i 的异常或中断。" />

咱们把刚才读到的两个数按位算一下。`0x0f4b509` 是异常，先看第 8 位和第 9 位。

```bash
mask=0x0f4b509
echo $(( (mask >> 8) & 1 ))
echo $(( (mask >> 9) & 1 ))
echo $(( (mask >> 2) & 1 ))
echo $(( (mask >> 13) & 1 ))
echo $(( (mask >> 15) & 1 ))
```

```text
1
0
0
1
1
```

第 8 位是 1，用户态执行 `ecall` 报的是 8 号异常，固件把它交给了咱们，所以第四站的内核能在 Supervisor 态接住用户程序的请求。第 9 位是 0，Supervisor 态自己执行 `ecall` 报的是 9 号，这一位没交出来，所以咱们请求固件帮忙的时候，处理的是 OpenSBI。第 2 位是 0，非法指令也不交给咱们，等一下的实验就看它。第 13 位和第 15 位都是 1，读页和写页的页错误交给了咱们，第十三站用户程序读空地址，内核才能接住。

中断那边是 `0x1666`，咱们只看第 5 位。

```bash
echo $(( (0x1666 >> 5) & 1 ))
```

```text
1
```

定时器中断交给了 Supervisor 态，第九站咱们打开 `sie` 的第 5 位就能收到它。要是您的固件没打印 `MEDELEG` 和 `MIDELEG`，也别急，刚才 GDB 那两行就是答案。

## 在 Supervisor 态读一次 mstatus，会怎样

说了这么久碰不到，咱们就碰一次试试。请您把 `reference13` 复制一份到实验目录，别动原件。

```bash
cp -r ~/cppos-lab/reference13 ~/cppos-lab/lab/prereq-05
cd ~/cppos-lab/lab/prereq-05
sed -i 's/^_start:$/_start:\n    csrr t0, mstatus/' boot/boot.S
head -9 boot/boot.S
```

```asm
# OpenSBI 把控制权交给这里时，处理器已经进入 Supervisor 态。
.section .text.boot,"ax"
.equ SSTATUS_SIE, 1 << 1
.equ WORD_BYTES, 8
.global _start
_start:
    csrr t0, mstatus
    csrw sie, zero
```

`csrr t0, mstatus` 插在了入口的第一句，别的没动。咱们重新编一遍，再启动它。这回不用 `run` 目标，笔者多加了 `-d int -D traps.log`，让 QEMU 把每一次陷入都记到文件里，`timeout 5` 负责在五秒以后把它停掉。

```bash
rm -rf build
cmake -S . -B build -G Ninja -DBUILD_TESTING=OFF
cmake --build build --target kernel
timeout 5 qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -kernel build/kernel.elf -d int -D traps.log | tail -3
```

```text
Boot HART MIDELEG           : 0x0000000000001666
Boot HART MEDELEG           : 0x0000000000f4b509
qemu-system-riscv64: terminating on signal 15 from pid ... (timeout)
```

横幅打完了，`cppos>` 没有出来，一个字都没有。固件也没报错，机器就那么停着，直到 `timeout` 把它杀掉。咱们看看 QEMU 记了什么。

```bash
grep -c illegal_instruction traps.log
tail -2 traps.log
```

```text
1355034
riscv_cpu_do_interrupt: hart:0, async:0, cause:0000000000000002, epc:0x80200000, tval:0x00000000300022f3, desc=illegal_instruction
riscv_cpu_do_interrupt: hart:0, async:0, cause:0000000000000002, epc:0x80200000, tval:0x00000000300022f3, desc=illegal_instruction
```

五秒里 135 万次同样的陷入。`cause` 是 2，非法指令。`epc` 是 `0x80200000`，咱们插的那句就在入口第一个字节。`tval` 是 `0x300022f3`，您拿 `llvm-mc` 翻一下 `0xf3 0x22 0x00 0x30`，翻回来正是 `csrr t0, mstatus`，前两位 `300` 就是 `mstatus` 的编号。

```bash
echo "0xf3 0x22 0x00 0x30" | llvm-mc -disassemble -triple=riscv64
```

```text
	csrr	t0, mstatus
```

事情是这样的。处理器在 Supervisor 态看到这条指令，编号 `0x300` 落在只有机器态才能碰的范围里，它不执行，报一次 2 号异常。刚才算过 `medeleg` 的第 2 位是 0，2 号异常没交给 Supervisor 态，于是固件接住了。固件处理完，把执行权送回 `epc` 指着的地方，也就是咱们这句话，处理器再读一遍，再报一次。咱们连串口都还没碰，自然一个字都打不出来。

::: warning
请您别在 `reference13` 里做这个实验，做完记得 `lab/prereq-05` 整个目录可以删掉。您要是想在真实的内核里读机器态的寄存器，唯一的办法是请固件代劳，第六篇讲的 SBI 就是这条路。
:::

三级寄存器认完了。可咱们写内核的时候从来没直接写过 `scause` 和 `sepc`，它们是谁、在什么时候填上的？[下一篇咱们讲陷入](./06-trap-sbi.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="RISC-V International" title="RISC-V Privileged Architecture: Introduction, Privilege Levels" url="https://docs.riscv.org/reference/isa/v20260120/priv/priv-intro.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="Zicsr Extension for Control and Status Register Instructions, Version 2.0" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/zicsr.html" />
  <ReferenceItem :id="3" author="RISC-V International" title="Supervisor-Level ISA: Supervisor CSRs" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="4" author="RISC-V International" title="Machine-Level ISA: Machine Trap Delegation Registers medeleg and mideleg" url="https://docs.riscv.org/reference/isa/v20260120/priv/machine.html" />
</ReferenceCard>
