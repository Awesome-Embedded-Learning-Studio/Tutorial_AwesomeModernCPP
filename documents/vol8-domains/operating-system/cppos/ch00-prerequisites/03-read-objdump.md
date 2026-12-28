---
title: "反汇编里的地址、机器码和伪指令，怎么对着读？"
description: "llvm-objdump 的输出有四列，地址、机器码、指令和操作数。这篇拿第 13 站内核的 _start 对着 boot.S 读一遍，说清怎么从机器码的低两位分出 2 字节和 4 字节指令，la、call、ret 这些伪指令到底变成了什么，再用 llvm-mc 把机器码翻回指令。"
chapter: 0
order: 3
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 反汇编里的地址、机器码和伪指令，怎么对着读？

上一篇的反汇编里出现了 `li`、`mv`、`ret`，可您翻遍 RISC-V 的规范，指令表里一条都找不到。这不是规范漏了，它们是写汇编的人给常用组合起的 shorthand，叫伪指令。反汇编器认得它们，所以印出来的还是短名字。这篇咱们把反汇编的读法过一遍，先把四列分清，再说伪指令展开成了什么，最后给您一张后面十三站会用到的指令小抄。

## 四列各是什么

请您在终端里打开第 13 站那份内核，只看 `_start` 这一段，再把它的源文件 `boot/boot.S` 也翻出来。

```bash
cd ~/cppos-lab/reference13
llvm-objdump -d build/kernel.elf --disassemble-symbols=_start
```

```text
0000000080200000 <_start>:
80200000: 10401073     	csrw	sie, zero
80200004: 10017073     	csrci	sstatus, 0x2
80200008: 00311117     	auipc	sp, 0x311
8020000c: ff810113     	addi	sp, sp, -0x8
80200010: 00200297     	auipc	t0, 0x200
80200014: ff028293     	addi	t0, t0, -0x10
80200018: 00301317     	auipc	t1, 0x301
8020001c: fe830313     	addi	t1, t1, -0x18
80200020: 0062f663     	bgeu	t0, t1, 0x8020002c <_start+0x2c>
80200024: 0002b023     	sd	zero, 0x0(t0)
80200028: 02a1         	addi	t0, t0, 0x8
8020002a: bfdd         	j	0x80200020 <_start+0x20>
8020002c: 00002097     	auipc	ra, 0x2
80200030: ab2080e7     	jalr	-0x54e(ra) <KernelMain>
80200034: 10500073     	wfi
80200038: bff5         	j	0x80200034 <_start+0x34>
```

```asm
# OpenSBI 把控制权交给这里时，处理器已经进入 Supervisor 态。
.section .text.boot,"ax"
.equ SSTATUS_SIE, 1 << 1
.equ WORD_BYTES, 8
.global _start
_start:
    csrw sie, zero
    csrci sstatus, SSTATUS_SIE
    la sp, stack_top
    la t0, bss_begin
    la t1, bss_end
1:  bgeu t0, t1, 2f
    sd zero, 0(t0)
    addi t0, t0, WORD_BYTES
    j 1b
2:  call KernelMain
3:  wfi
    j 3b
```

第一列是地址，这条指令在内存里的哪个字节。第二列是机器码，处理器真正读到的 0 和 1，用十六进制印出来。第三列是指令的名字，第四列是操作数。咱们写的是右边那份，处理器执行的是中间那列数字，第一列告诉您它们被链接器放到了哪里。

尖括号里的是符号，`<_start>` 说这段从 `_start` 开始，`<_start+0x2c>` 说那个地址在 `_start` 后面 `0x2c` 个字节处。操作数里 `0x0(t0)` 的写法，读成 `t0` 里的地址再加 `0x0` 个字节，和 C++ 里 `*(t0 + 0)` 的意思差不多。

## 2 字节还是 4 字节，看低两位

请您盯着地址那一列往下数。前面九条每条隔 4 个字节，`80200024` 之后突然只隔了 2 个字节，再下一条又只隔 2 个，然后回到 4。机器码那一列也对得上，4 字节的指令印 8 个十六进制数字，2 字节的只印 4 个。

这不是排版技巧，RISC-V 的指令长度就写在机器码的最低两位里。低两位是 `11`，这条指令是 4 字节，剩下三种情况都是 2 字节。<RefLink :id="1" preview="RISC-V 指令编码用低两位区分 16 位和 32 位指令。" /> 有了这条，处理器取到头两个字节就知道该再取几个。

`02a1` 的二进制是 `0000 0010 1010 0001`，低两位是 `01`，2 字节。`0062f663` 的最后一个数字 `3` 是 `0011`，低两位 `11`，4 字节。反汇编器就是这么切的，咱们照着这个办法数，反汇编里哪条是压缩指令一眼就能看出来。第一站咱们说过编译选项里那个 `c` 允许压缩指令，现在您看到它省下来的字节了。

机器码在内存里是从低地址往高地址排的，十六进制那列是把它当成一个整数印出来的。`ret` 的机器码印成 `8082`，内存里实际是先 `82` 后 `80`。知道了这个，您就能把机器码反过来翻译成汇编，LLVM 自带的 `llvm-mc` 干的就是这个活。

```bash
mkdir -p ~/cppos-lab/lab/prereq-03
cd ~/cppos-lab/lab/prereq-03
echo "0x82 0x80" | llvm-mc -disassemble -triple=riscv64 -mattr=+c
echo "0x73 0x00 0x00 0x00" | llvm-mc -disassemble -triple=riscv64 -mattr=+c
echo "0x13 0x05 0xa0 0x02" | llvm-mc -disassemble -triple=riscv64 -mattr=+c
```

```text
	ret
	ecall
	li	a0, 42
```

`-mattr=+c` 是告诉它这位客人吃得下压缩指令，少了这一项，16 位的编码它就不认了。`0x82 0x80` 翻回来是 `ret`，`0x73 0x00 0x00 0x00` 是 `ecall`，`0x13 0x05 0xa0 0x02` 是第四站用户程序开头那句 `li a0, 42`。第五篇咱们会让处理器报出一条非法指令的机器码，到那时候就用得上这个工具。

## 伪指令展开成了什么

现在回头看 `_start` 的源文件和反汇编，两边对不上的地方就是伪指令。咱们一条一条对。

源文件里 `la sp, stack_top` 是一行，反汇编里变成了 `auipc sp, 0x311` 加 `addi sp, sp, -0x8`。`la` 是 load address，把一个符号的地址装进寄存器。上一篇说过 `medany` 的拼法是从当前指令出发算距离，`auipc` 把 `pc` 加上它后面那个数再左移 12 位的结果放进 `sp`，`addi` 再补上低 12 位。您拿计算器按一下，`0x80200008` 加 `0x311000`，再减 8，得到 `0x80511000`。咱们用 `llvm-nm` 查一下，`stack_top` 果然就在那儿。

`call KernelMain` 变成了 `auipc ra, 0x2` 加 `jalr -0x54e(ra)`，也是一对。`call` 要做两件事，跳到 `KernelMain`，同时把返回地址留在 `ra`。`auipc` 先算出离当前位置多远，`jalr` 再按这个距离跳，顺手把返回地址写进 `ra`。反汇编器把 `jalr` 的目标印成了 `<KernelMain>`，它从符号表里查到了这个地址对应的名字。

再往下，`ret` 和 `j 1b` 在源文件里就是伪指令。`ret` 的真身是 `jalr x0, 0(ra)`，跳到 `ra` 指的地址，返回地址写进 `x0` 等于扔掉。`j` 的真身是 `jal x0, ...`，同样是跳转，不留返回地址。反汇编器认得出这两种组合，所以印的还是 `ret` 和 `j`。还有 `nop`，真身是 `addi x0, x0, 0`，下一篇咱们会在 `trap.S` 的末尾看到它被拿来凑对齐。

把这几条整理成一张表，后面各站碰到新的伪指令，咱们再往里添。

| 伪指令 | 真身 | 干什么 |
| --- | --- | --- |
| `li rd, imm` | `addi rd, x0, imm`，数大时前面多一条 `lui` | 把一个常数装进寄存器 |
| `mv rd, rs` | `addi rd, rs, 0` | 把一个寄存器的值复制到另一个 |
| `la rd, symbol` | `auipc rd, hi` 加 `addi rd, rd, lo` | 把一个符号的地址装进寄存器 |
| `call symbol` | `auipc ra, hi` 加 `jalr ra, lo(ra)` | 调用函数，返回地址留在 `ra` |
| `ret` | `jalr x0, 0(ra)` | 按 `ra` 返回 |
| `j label` | `jal x0, label` | 无条件跳转 |
| `beqz rs, label` | `beq rs, x0, label` | 寄存器为零就跳 |
| `bnez rs, label` | `bne rs, x0, label` | 寄存器不为零就跳 |
| `nop` | `addi x0, x0, 0` | 什么也不做 |

这些 shorthand 在汇编程序员手册里有一张完整的表，<RefLink :id="3" preview="汇编手册里的伪指令表，每条伪指令对应的真指令。" /> 您碰到不认识的，先去表里查一下它是不是伪指令，再去规范里找真身的编码。

## 一张够用的小抄

后面十三站翻来覆去用的指令就这几类，笔者把它们列在一起，您读到不认识的指令可以回来查。每条只写它在咱们这个内核里干什么，细的编码和边界情况去手册里看。

| 类别 | 指令 | 在咱们这儿干什么 |
| --- | --- | --- |
| 算术 | `addi`、`add`、`sub`、`slli`、`srli`、`andi`、`ori` | 加减、移位、按位与或，`i` 结尾的带一个立即数 |
| 比较 | `sltu`、`sltiu` | 前者比两个寄存器，后者比寄存器和立即数，小于就写 1，否则写 0 |
| 读内存 | `ld`、`lw`、`lwu`、`lb`、`lbu` | 从 `offset(base)` 读 8、4、4、1、1 个字节，`u` 表示不符号扩展 |
| 写内存 | `sd`、`sw`、`sb` | 往 `offset(base)` 写 8、4、1 个字节 |
| 分支 | `beq`、`bne`、`blt`、`bge`、`bltu`、`bgeu` | 比较，带 `u` 的把操作数当无符号数，`bgeu` 是第一站清零循环用的那条 |
| 跳转 | `jal`、`jalr` | 跳转并把返回地址写进 `rd`，`call`、`ret`、`j` 都是它们的伪装 |
| 读写寄存器 | `csrr`、`csrw`、`csrs`、`csrc`、`csrrw`、`csrrs` | 读写控制与状态寄存器，带 `i` 后缀的用立即数当源操作数，第五篇细说 |
| 同步 | `fence.i`、`sfence.vma` | 让刚写进去的指令和页表生效，第四篇细说 |
| 系统 | `ecall`、`sret`、`wfi` | 请求更高特权级、从陷入返回、等中断，第六篇细说 |

反汇编的读法就这些。源文件那一侧还有几样东西没讲，`.section` 引号里的 `ax`，`1b` 和 `2f` 这种数字标签，还有 `.macro` 和 `.irp`。[下一篇咱们专门看一个 .S 文件从上到下都写了什么](./04-asm-file.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="RISC-V International" title="RV64I Base Integer Instruction Set: Instruction Encoding" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/rv64.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="C Extension for Compressed Instructions: Compressed Instruction Formats" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/c-st-ext.html" />
  <ReferenceItem :id="3" author="RISC-V Assembly Programmer’s Manual contributors" title="RISC-V Assembly Programmer’s Manual: Pseudo-Instructions" url="https://github.com/riscv-non-isa/riscv-asm-manual/blob/c9cf23dbf1e543cefc8e155239dc6bebb8876e08/src/asm-manual.adoc" />
</ReferenceCard>
