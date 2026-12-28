---
title: "ecall 一执行，处理器替咱们做了哪几件事？"
description: "陷入分异常和中断，scause 的最高位分开它们。这篇说清陷入那一刻硬件自动填的几个寄存器、sret 怎么还原，SBI 的 a7、a6、a0 约定和传统扩展的编号，再拿第 13 站的内核在 GDB 里停几次，看 putchar 的 a7 是 1、关机是 8、用户程序的 ecall 报 8 号、定时器报 0x8000000000000005。"
chapter: 0
order: 6
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# ecall 一执行，处理器替咱们做了哪几件事？

上一篇的表里，`sepc`、`scause`、`stval` 三项的"谁往里写"都是硬件。咱们从来没在代码里给它们赋过值，可第四站以后它们每回都有数。这些数是陷入那一刻处理器自己填的。这篇咱们说清陷入是什么、硬件替咱们做了哪几步，再说清咱们怎么主动请固件帮忙，也就是 SBI。

## 陷入是处理器的急刹车

处理器正执行着程序，遇到一件必须让更高特权级出面的事，它会停下当前的程序，记下现场，跳到一段处理代码去。这个过程叫陷入，英文 trap。第四站咱们把它翻译成陷入，就是这个意思。

陷入分两种。一种是由当前这条指令引起的，比如执行了没权限的指令、访问了不该访问的地址、主动执行 `ecall` 请求服务，这叫异常，它是同步的，同一段程序跑一百回，在同一处报一百回。另一种是外面来的，比如定时器到点了、键盘有输入了，这叫中断，它什么时候来和当前执行到哪条指令没有关系。 <RefLink :id="1" preview="scause 寄存器的最高位区分中断和异常，其余位是编号。" />

来了哪一种、具体是什么原因，都记在 `scause` 里。最高位是 1 就是中断，剩下的位是编号。最高位是 0 就是异常，剩下的位也是编号。咱们这个内核会碰到的编号不多，笔者列在下面。

| `scause` 的值 | 是哪种 | 什么时候出现 |
| --- | --- | --- |
| 8 | 异常 | 用户程序执行 `ecall`，第六站的系统调用 |
| 9 | 异常 | Supervisor 态执行 `ecall`，咱们请求固件帮忙 |
| 2 | 异常 | 非法指令，上一篇读 `mstatus` 的实验 |
| 5 | 异常 | 读内存时访问故障，第十三站读空地址 |
| 13 | 异常 | 读内存时页错误，页表里没有这一页 |
| 15 | 异常 | 写内存时页错误 |
| `0x8000000000000005` | 中断 | Supervisor 态定时器中断，第九站靠它换进程 |

第九站讲过，光看低位是不是 5 不够，异常里也有一个 5，得把最高位一起看。 <RefLink :id="1" preview="scause 的异常编号表和中断编号表。" />

## 硬件替咱们做的几步

假设用户程序正在跑，它执行了一条 `ecall`。处理器在 Supervisor 态接住这次陷入，接住之前它自己做了这么几步，咱们一行代码都没写。 <RefLink :id="1" preview="陷入时 sepc、scause、stval 和 sstatus 的 SPP、SPIE、SIE 位如何变化，以及 sret 的还原。" />

当前的 `pc` 存进 `sepc`。原因写进 `scause`，用户程序执行 `ecall` 就是 8。附加信息写进 `stval`，`ecall` 没有附加信息，填 0。`sstatus` 里动三位，`SPP` 记下陷入前的级别，从用户态来的就写 0，从 Supervisor 态来的就写 1。`SPIE` 记下陷入前的 `SIE`，再把 `SIE` 清成 0，意思是处理陷入的时候先不收 Supervisor 态的中断。最后 `pc` 跳到 `stvec` 指的地方，咱们第四站写的是 `from_user`。

`stvec` 的最低两位是模式，咱们写进去的地址本来就按 4 字节对齐，低两位是 0，叫直接模式，所有陷入一律跳到基址。要是低两位写 1，中断会跳到基址加 4 倍编号的地方，叫向量模式，咱们用不着。 <RefLink :id="1" preview="stvec 的直接模式和向量模式。" />

处理完了要回去，用的是 `sret`。它也替咱们做了几步，`pc` 从 `sepc` 取，级别按 `SPP` 还原，`SIE` 从 `SPIE` 取回来。第四站第一次进用户态，就是咱们自己往 `sepc` 里填一个入口地址、把 `SPP` 清成 0，再 `sret`，处理器就乖乖去了用户态。

::: warning
用户程序执行 `ecall` 陷入时，`sepc` 存的是 `ecall` 自己的地址，不是下一条。要是内核处理完系统调用原样 `sret`，用户程序就会再执行一遍同样的 `ecall`。第六站咱们会把 `sepc` 加上 4 再返回。可定时器中断打断的时候，`sepc` 指的是被打断的那条指令，回去了还得从它接着执行，一个字节都不能加。第九站会把这个差别再讲一遍。
:::

## 请固件帮忙：SBI

咱们在 Supervisor 态，固件在机器态，咱们想关机、想往串口打一个字，自己都做不到，得请固件代劳。请求的办法就是执行一条 `ecall`，这正是上一节说的 9 号异常。它没交给 Supervisor 态，于是固件在机器态接住，按约定看看寄存器里是什么，办完了再 `mret` 回来。

这套约定叫 SBI，Supervisor 态二进制接口。 <RefLink :id="2" preview="SBI 的二进制编码，a7 放扩展号，a6 放功能号，a0 到 a5 放参数，a0 带回错误码，a1 带回结果。" /> 咱们把想办的事用编号填进 `a7`，规范里叫扩展号。同一个扩展底下有好几个功能的话，功能的编号填 `a6`。参数放在 `a0` 到 `a5`。固件办完，`a0` 里是错误码，0 表示成功，负数是各种失败，`a1` 里是结果。

第一站用的几个服务都属于最老的一批，叫传统扩展，它们的编号都小于 16，`a6` 不用填。 <RefLink :id="3" preview="SBI 传统扩展的编号表，0x01 是控制台输出字符，0x02 是读字符，0x08 是关机。" />

| `a7` 里的扩展号 | 干什么 | `a0` 里传什么 |
| --- | --- | --- |
| 1 | 往调试控制台写一个字符 | 字符的编码 |
| 2 | 从调试控制台读一个字符 | 不用传，读到什么放在 `a0` 里回来，没字符就回 -1 |
| 8 | 关机 | 不用传，这个调用不会返回 |

关机以前还有一个设定时器的 0 号，现在搬到了 TIME 扩展，扩展号是 `0x54494d45`，您把它按 ASCII 码翻过来就是 TIME 四个字母。它只有一个功能，`a6` 填 0，`a0` 里放下一次定时器中断的时刻。第九站咱们每换一次进程就调它一次。 <RefLink :id="4" preview="TIME 扩展，扩展号 0x54494D45，功能 0 是 Set Timer。" /> 咱们这台机器的横幅里有一个 `sstc`，意思是处理器自带一个叫 `stimecmp` 的寄存器，不经过固件也能设定时器，参考工程为了兼容还是走了 SBI，第九站再说。

咱们自己调固件的函数只有四行，在 `kernel/device/rv64/cpu.S` 里。它的反汇编是这样的。

```text
0000000080201da2 <EnvironmentCall>:
80201da2: 88b6         	mv	a7, a3
80201da4: 4801         	li	a6, 0x0
80201da6: 00000073     	ecall
80201daa: 8082         	ret
```

C++ 那边调用它的时候按的是咱们自己的约定，前三个参数放 `a0` 到 `a2`，第四个放 `a3`。进来以后先把 `a3` 挪到 `a7`，这就是扩展号，再把 `a6` 清 0，最后 `ecall`。所以您在 GDB 里停在 `EnvironmentCall` 的第一句时，`a7` 还是个旧值，得走过 `mv` 再看。

## 在 GDB 里看三次 SBI 调用

咱们还是拿 `reference13` 做实验。第一个窗口 `cmake --build build --target debug`，第二个窗口进 GDB 连上。这回断点下在 `EnvironmentCall`，还加了个条件，`a3` 等于 1 才停，也就是只在打字符的时候停。

```text
target remote 127.0.0.1:1234
break EnvironmentCall if $a3 == 1
continue
stepi 2
info registers a7 a6 a0
p/c $a0
```

```text
a7             0x1	1
a6             0x0	0
a0             0x63	99
$1 = 99 'c'
```

`stepi 2` 走过 `mv` 和 `li`，停在 `ecall` 上。`a7` 是 1，写字符。`a6` 是 0，传统扩展不看它。`a0` 是 `0x63`，按字符印出来是小写的 `c`，内核启动后打的第一个字。您把断点条件换成 `$a3 == 8` 再 `continue`，一路等到关机，停在 `ecall` 上时 `a7` 是 8，`a0` 是 0，和表里对得上。

要是您把条件去掉，断在开机后的第一次 `EnvironmentCall`，看到的是另一个扩展号。

```text
a7             0x54494d45	1414090053
a6             0x0	0
a0             0x5fbb6	392118
```

`a7` 就是 TIME 四个字母的 ASCII 码，`a0` 里的 `0x5fbb6` 是内核算出来的截止时刻，也就是 `rdtime` 读到的数再加十毫秒对应的滴答数。这是内核第一次换进程之前调的，走的是 TIME 扩展而不是传统的 0 号。

再往前走一步，`stepi` 一下，处理器进固件转一圈回来，停在 `ret` 上。咱们顺便读一下机器态的两个寄存器，GDB 走调试通道，看得见。

```text
stepi
info registers pc a0 mepc mcause
```

```text
pc             0x80201daa	0x80201daa <EnvironmentCall+8>
a0             0x0	0
mepc           0x80201daa	2149588394
mcause         0x9	9
```

`a0` 是 0，写字符成功。`mcause` 是 9，Supervisor 态的 `ecall`，这次陷入走的是机器态，所以记在 `mepc` 和 `mcause` 里，Supervisor 态的 `sepc` 和 `scause` 一动都没动。`mepc` 已经是 `ecall` 后面那条 `ret` 的地址，固件返回前把它加了 4，省得咱们再请求一遍。

## 用户程序的 ecall 长什么样

换一个断点。用户程序陷入的时候都从 `from_user` 进来，咱们停在那儿，看硬件填的几个寄存器，再看用户程序自己留在寄存器里的请求。

```text
delete
break from_user
continue
info registers sepc scause a7 a0 a1 a2
continue
info registers sepc scause a7 a0 a1 a2
```

```text
sepc           0x10092	65682
scause         0x8	8
a7             0x4	4
a0             0x1013b	65851
a1             0x10120	65824
a2             0x0	0
```

```text
sepc           0x10092	65682
scause         0x8	8
a7             0x5	5
a0             0x2	2
a1             0x0	0
a2             0x0	0
```

两次都是 8 号，用户程序执行 `ecall`。`sepc` 是 `0x10000` 往上一点，用户程序的代码就映射在那儿。`sstatus` 咱们没印，这会儿它的第 8 位 `SPP` 是 0，第 5 位 `SPIE` 是 1，和上一节说的对得上。

用户程序也用 `a7` 传编号，不过它传的不是 SBI 的扩展号，是咱们内核自己的系统调用号。表在 `kernel/abi/syscall.hpp` 里，第一次 `a7` 是 4，`kSpawn`，`a0` 和 `a1` 是程序名和参数的地址，这是 `init` 在启动别的进程。第二次 `a7` 是 5，`kWait`，`a0` 是 2，它在等 2 号进程。第四站咱们会把 `a7` 存进上下文的 `call` 那一格，第六站内核就靠它分发。

## 让定时器来一次

定时器中断是另一副样子。咱们在第三个终端窗口里往虚拟机敲一个 `busy`，让一个死循环程序跑起来，内核每十毫秒就得换一次进程。GDB 这边把 `from_user` 的断点留着，多 `continue` 几次，等 `busy` 跑起来，您就会看到 `scause` 变了。笔者把 `printf` 缩成一行，连着记了六十次，摘出定时器那几次。

```text
sepc=0x1009e scause=0x8000000000000005 stval=0x0 sstatus=0x200000020 sip=0x20
sepc=0x1009e scause=0x8000000000000005 stval=0x0 sstatus=0x200000020 sip=0x20
```

`scause` 的最高位是 1，低位的 5 说的是 Supervisor 态定时器，合起来就是 `0x8000000000000005`。`sip` 是 `0x20`，第 5 位，定时器中断在排队。`sstatus` 是 `0x200000020`，第 5 位 `SPIE` 是 1，第 8 位 `SPP` 是 0，从用户态来的，回去的时候还能收中断。`sepc` 是 `0x1009e`，`busy` 的循环体里某一条指令，第九站咱们会算出它正是往栈里写数的那条 `sw`。

## QEMU 替咱们记一份日志

最后请您关掉 GDB，让 QEMU 自己把每一次陷入都记下来。`-d int` 是 QEMU 的调试选项，`-D` 后面是日志文件。咱们让内核在提示符上停四秒，不敲任何东西。

```bash
cd ~/cppos-lab/reference13
timeout 4 qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -kernel build/kernel.elf -d int -D traps.log < /dev/null
grep -oE "cause:[0-9a-f]+" traps.log | sort | uniq -c | sort -rn
```

```text
    777 cause:0000000000000009
     18 cause:0000000000000002
      4 cause:0000000000000008
      1 cause:0000000000000003
```

四秒钟 800 次陷入。9 号有 777 次，全是咱们请固件办的，打一个字一次，问一次键盘有没有字符又一次，第 12 站的 shell 就是这样一遍一遍轮询的。8 号有 4 次，`init` 进程刚启动时的几个系统调用。还有 18 次非法指令和 1 次断点，`epc` 都在 `0x8000` 开头的固件区里，笔者猜是 OpenSBI 开机时故意执行几条指令，探测处理器支持哪些扩展，靠的就是非法指令陷入。

您看，一个 `cppos>` 提示符停在那儿什么都没干，底下也在一秒几百次地陷入。陷入不是出了事才有，它是这套系统里最日常的动作。到这里第 0 站就走完了，寄存器、指令、特权级、陷入，后面十三站要用的东西都在手里了。接下来该写代码了，[第 1 站从空目录开始](../ch01-boot/index.md)，咱们从一个加法函数编起。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA: sstatus, stvec, sepc, scause, stval and Trap Return" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="RISC-V SBI Specification: Chapter 3 Binary Encoding" url="https://docs.riscv.org/reference/sbi/v3.0/binary-encoding.html" />
  <ReferenceItem :id="3" author="RISC-V International" title="RISC-V SBI Specification: Chapter 5 Legacy Extensions" url="https://docs.riscv.org/reference/sbi/v3.0/ext-legacy.html" />
  <ReferenceItem :id="4" author="RISC-V International" title="RISC-V SBI Specification: Chapter 6 Timer Extension (EID #0x54494D45 \"TIME\")" url="https://docs.riscv.org/reference/sbi/v3.0/ext-time.html" />
</ReferenceCard>
