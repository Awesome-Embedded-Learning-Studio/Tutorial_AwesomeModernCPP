---
title: "启动汇编：设栈、清零、调进 C++"
description: "给手写内核的 _start 补上关中断、设栈指针、清 .bss 和 call KernelMain 四件事，用 GDB 看栈指针对上了 stack_top、全局变量真的被清成 0，再说清内核为什么不要全局构造函数和 extern \"C\" 是干什么的。"
chapter: 1
order: 3
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 启动汇编：设栈、清零、调进 C++

[上回咱们用 GDB 停在了内核的第一条指令上](./02-cross-compile.md)。笔者还特地看了一眼栈指针 `sp`，读出来的是 `0x80045e30`。咱们明明在链接脚本里给栈留了 64 KiB，连栈顶 `stack_top` 的地址 `0x80410000` 都算出来了，处理器怎么还在用别的地址呢？

因为咱们还一行启动代码都没写。今天就把 `_start` 补完整：关掉中断，把栈指针指到 `stack_top`，把 `.bss` 清成零，再 `call KernelMain`。这四件事是每一个用 C++ 写的内核都得自己做的，普通程序由运行库替您做了，内核没有运行库。下一站的页池、进程表都是全局的，它们得从零开始数，今天就看清这个零是谁写的。

## 先给栈指针一个家

请您打开 `boot/kernel.cpp`，把全部内容换成下面这几行。咱们还用上回配置好的 Clang 按 C++23 编译。

```cpp
extern "C" void KernelMain() {
    volatile int answer = 42;
    (void)answer;
}
```

您可能觉得奇怪，写个普普通通的 `int answer = 42` 不行吗？笔者另外拿了一份代码试了试，只去掉了 `volatile`，编译的时候照旧开着 `-O2` 优化，函数就剩了末尾返回用的 `ret`。因为咱们算完了也没用这个数，编译器连写入 42 的指令也省了。所以笔者给这个 `int` 加了 `volatile`，让编译器保留对它的访问，待会儿在内存里找得到它。

现在就算咱们重新编译一遍，处理器能走到这两行代码吗？您还记得 `_start` 里写的 `j _start` 吧。处理器每回都跳回原地，链接器索性把没人用的 `KernelMain` 给去掉了。请您打开 `boot/boot.S`，把原来的四行全部换成下面的内容。要是把旧的 `j _start` 留在了 `_start:` 底下，咱们后面加多少行都没用了。

```asm
# OpenSBI会在初始化完成固件之后，跳到这里来。
# 这里，我们的代码放到了.text.boot段
.section .text.boot,"ax"
.equ SSTATUS_SIE, 1 << 1
.global _start
_start:
    csrw sie, zero
    csrci sstatus, SSTATUS_SIE
    la sp, stack_top
    call KernelMain
1:  wfi
    j 1b
```

一行一行我们聊。您要是了解过一点汇编，就知道，哦，这个地方我们把代码分类到了`.text.boot`这个段。这里的`ax`，含义是这样的：

| 字母 | 含义                                                                      | 英文      |
| ---- | ------------------------------------------------------------------------- | --------- |
| `a`  | **可分配**（allocatable）——该节在程序运行时需要占用内存，会被加载到内存中 | ALLOC     |
| `x`  | **可执行**（executable）——该节包含可执行的机器指令                        | EXECINSTR |

所以 `"ax"` 表示：**这是一个既需要加载到内存、又包含可执行代码的节**。

> 咱们写的内核还没法处理中断。比方说定时器到了约定的时间，处理器可以暂时放下手头的程序，转去执行处理这次中断的代码。可咱们连处理代码放在哪里都没告诉它，当然不希望刚进内核就让定时器把执行的程序打断了。OpenSBI 固件把控制权交给咱们的时候，处理器已经在 Supervisor 态（S 模式）了，咱们能在这个模式下读写一些专门的寄存器，它们叫控制与状态寄存器，指令开头的 `csr` 就是它们的缩写。<RefLink :id="1" preview="Supervisor 态的状态寄存器和中断使能寄存器" />

好！所以我们看第一个：`csrw sie, zero`。如果您了解其他架构的操作系统的启动的话，我们都是一样的，起手关闭掉终端，我们这里的意思就是往 Supervisor 态的中断使能寄存器 `sie` 里写 0，把分项的使能位都关了。`zero` 是通用寄存器 `x0` 的别名，从它读到的永远是 0。下一句 `csrci sstatus, SSTATUS_SIE` 清的是 `sstatus` 里的总开关 `SIE` 位，`c` 取的是清除，`i` 表示用指令里直接给出的数。

> `.equ SSTATUS_SIE, 1 << 1`！，我们在开头 `.equ` 给 `1 << 1` 起了名字 `SSTATUS_SIE`，第 1 位是唯一为 1 的位，正好选中它。分项的使能和总的使能都清了，Supervisor 态的中断就进不来。这样写管不到更高一级的机器态，等第四站咱们真的要接定时器中断了，再回来把这两位打开。

您看 `la sp, stack_top`，`la` 是 load address 的缩写。咱们要把 `stack_top` 这个符号代表的地址放进 `sp`，可没让处理器跑到那个地址去读一个数。上回链接脚本刚好把 `stack_top` 定在了留给栈的那段内存的末尾，它指向的已经是栈外的第一个字节了。那咱们让栈指针指到末尾，头一次往栈里写会不会就写出去了？这就得看编译器跟写汇编的人是怎么约定的了。按 RISC-V 的 psABI，栈向低地址增长，进函数时还得让 `sp` 按 16 字节对齐。您看看 `0x80410000` 的末尾，十六进制的最后一位是 0，正好是 16 的整数倍。<RefLink :id="2" preview="RISC-V psABI 的整数调用约定与栈对齐要求" />

剩下的 `call KernelMain` 您大概一眼就看懂了。不过笔者还有个问题，您在 C++ 里写完这个函数就直接打了个右花括号，处理器怎么知道该回到汇编的哪一行呢？`call` 会把返回地址存进 `ra` 寄存器，函数末尾的 `ret` 就跳回 `ra` 指的地方。咱们编译出来看看。

```bash
cd ~/cppos-lab/mine
cmake -S . -B build -G Ninja
cmake --build build
llvm-nm -n build/kernel.elf
llvm-objdump -d build/kernel.elf
```

笔者从 `llvm-nm` 的输出里摘了末尾几行。这回您找得到 `KernelMain` 了吧？大写的 `T` 表示链接器把它放进了代码段。您记下自己编译出来的地址，尤其别拿开篇跑过的参考工程来对，那个内核比咱们现在写的大多了。

```text
0000000080200000 T _start
0000000080200000 A kKernelText
000000008020001e T KernelMain
0000000080400000 B bss_begin
0000000080400000 B bss_end
0000000080400000 A kKernelData
0000000080410000 B stack_top
```

您到 `llvm-objdump` 的输出里找 `_start`，笔者读到的是下面几行。中间那列数字是指令的机器码，咱们看左边的地址和右边的汇编就好。

```text
0000000080200000 <_start>:
80200000: 10401073     	csrw	sie, zero
80200004: 10017073     	csrci	sstatus, 0x2
80200008: 00210117     	auipc	sp, 0x210
8020000c: ff810113     	addi	sp, sp, -0x8
80200010: 00000097     	auipc	ra, 0x0
80200014: 00e080e7     	jalr	0xe(ra) <KernelMain>
80200018: 10500073     	wfi
8020001c: bff5         	j	0x80200018 <_start+0x18>
```

咱们刚写的 `la` 和 `call` 怎么都不见了？您在汇编里可以把常用的操作写成一句，汇编器会替咱们换成一条或多条机器指令，这样的写法叫伪指令。`la sp, stack_top` 变成了 `auipc` 加 `addi`：前者把 20 位立即数左边补 12 个零再加到 `pc` 上，后者再减 8，算出来正好是 `0x80410000`。`call` 变成了 `auipc` 加 `jalr`，跳到 `KernelMain` 的同时把 `0x80200018` 写进了 `ra`，您在反汇编里找这个地址，函数回来就该执行 `wfi` 了。<RefLink :id="3" preview="RISC-V 汇编手册里的地址装载、函数调用和伪指令" />

`wfi` 取的是 Wait for Interrupt 的首字母，写到这里咱们暂时没事可做了，所以笔者允许处理器停下来等中断。可您不能指望它一直停在这里，RISC-V 规范甚至允许处理器把 `wfi` 当作一条什么也不做的指令。所以末尾的 `j 1b` 往回跳到 `wfi`，哪怕处理器醒了，也还是回到等待。要是少了这个跳转，您看看 `0x8020001c` 后面紧挨着谁？刚刚返回的 `KernelMain` 可就又要执行了。

## 用 GDB 看一眼栈

请您在第一个窗口启动 QEMU，让它停下来等第二个窗口里的调试器。

```bash
cd ~/cppos-lab/mine
cmake --build build --target debug
```

您在第二个终端窗口的 Bash 里打开同一份内核文件。

```bash
cd ~/cppos-lab/mine
gdb -q build/kernel.elf
```

等您看到 `(gdb)` 提示符，就可以逐行输入下面的调试命令了。咱们把临时断点放在 `KernelMain` 的入口处，请您保留名字前面的星号，因为咱们要从函数的第一条机器指令开始看。

```text
target remote 127.0.0.1:1234
tbreak *KernelMain
continue
info registers pc sp ra
x/6i $pc
```

笔者这里最后两条命令的输出是这样的：

```text
pc             0x8020001e	0x8020001e <KernelMain()>
sp             0x80410000	0x80410000
ra             0x80200018	0x80200018 <_start+24>
=> 0x8020001e <KernelMain()>:	addi	sp,sp,-16
   0x80200020 <KernelMain()+2>:	li	a0,42
   0x80200024 <KernelMain()+6>:	sw	a0,12(sp)
   0x80200026 <KernelMain()+8>:	lw	zero,12(sp)
   0x8020002a <KernelMain()+12>:	addi	sp,sp,16
   0x8020002c <KernelMain()+14>:	ret
```

这回 `sp` 对上了。`pc` 里放的是咱们要去的地方，`ra` 里放的是咱们要回来的地方。函数一进来先把 `sp` 减掉 16，给局部变量腾地方，编译器给 `answer` 挑的位置在 `sw a0,12(sp)` 那一行，往 `sp` 往上数 12 字节的地方写下 42。函数为了本次调用在栈上用的这块空间叫栈帧，函数返回时 `addi sp,sp,16` 又把 `sp` 加回去，局部变量就没了。咱们编译时允许使用 RISC-V 的压缩指令，所以您会看到有些指令只占两个字节。

笔者把这段反汇编做成了一个逐步演示，从 `call KernelMain` 刚执行完的地方开始。您可以点几次“下一步”，看 `sp` 怎么变、42 写到了哪里。演示用的是上面列出的指令和地址，您点按钮不会让另一个窗口里的 GDB 跟着走。栈帧里每一格放什么，等到第四站咱们保存陷入时的寄存器，再回头细看。

<CpposBootWalk scene="stack" />

请您在第二个窗口的 GDB 里敲 `kill`，询问是否确认的时候敲 `y` 回车，等提示符回来了再敲 `quit`。第一个窗口里的 QEMU 退出后，咱们就可以改代码了。

## 全局变量得从零开始

上回那个 42 是 `KernelMain` 自己写到栈上的。要是笔者把变量挪到函数外面，连 `= 42` 也去掉了，您在 `KernelMain` 里头一回读它的时候，谁来保证读到的是 0 呢？按 C++23 的规定，没写初值的全局整数要做零初始化。至于它放在哪个节里、这个零是谁写进去的，那就是咱们选用的工具链和启动环境要解决的事情了。<RefLink :id="4" preview="有静态存储期且未做常量初始化的变量如何零初始化。" /> 这件事对内核特别要紧，下一站的页池、再往后的进程表，都是靠全局变量从零开始数的。

请您打开 `boot/kernel.cpp`，把整个文件换成下面的代码。

```cpp
#include <stdint.h>

volatile uint64_t witness;

extern "C" void KernelMain() {
    (void)witness;
}
```

笔者管这个全局变量叫 `witness`，让它给咱们的清零循环作个见证。`<stdint.h>` 给咱们提供了 `uint64_t`，也就是正好占 64 位的无符号整数类型。这里沿用了 `volatile`，让编译器保留 `(void)witness` 对这个整数的读取。您看函数里连个等号都没有，写 0 的事得另找人来做了。

咱们重新构建一次。笔者给 `llvm-nm` 多加了个大写的 `-S`，这回地址右边还会多出一列符号的大小。

```bash
cd ~/cppos-lab/mine
cmake --build build
llvm-nm -nS build/kernel.elf
```

笔者把末尾几行摘了出来。

```text
0000000080400000 0000000000000000 B bss_begin
0000000080400000 0000000000000008 B witness
0000000080400010 0000000000000000 B bss_end
0000000080400010 0000000000000000 A kKernelData
0000000080410010 0000000000000000 B stack_top
```

`witness` 排在了 `bss_begin` 和 `bss_end` 中间，大小是 8 字节。可 `bss_end` 怎么在 `0x8040010`，不是 `0x80400008` 呢？您回去翻一翻[写链接脚本时给栈留地方的那几行](./02-cross-compile.md)，`bss_end` 前面有一句 `. = ALIGN(kStackAlignment)`，链接器把当前位置往上凑到了 16 的整数倍，中间空出的 8 字节叫填充。所以咱们要清的范围是从 `bss_begin` 到 `bss_end`，写成数学上的区间就是 `[bss_begin, bss_end)`，到了 `bss_end` 就停，它指的那个字节也不写。

请您打开 `boot/boot.S`，在 `la sp, stack_top` 和 `call KernelMain` 中间添上清零的循环。下面是改完的整个文件。

```asm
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

笔者借了两个临时寄存器 `t0` 和 `t1`，`t0` 里放的是咱们接下来要写的地址，`t1` 里放的则是清零区间的终点。汇编里的 `1:`、`2:`、`3:` 叫局部数字标签，`2f` 让汇编器顺着往下找最近的 `2:`，`1b` 则是回头往上找，您把它们当成几个就近用的名字就好。<RefLink :id="5" preview="局部数字标签可以复用，向前和向后各找哪一个定义。" />

咱们顺着 `1:` 读下去。`bgeu` 把两个寄存器的内容当成无符号整数来比较。只要 `t0` 里的地址大于或等于 `t1` 里的地址，咱们就跳到 `2:` 那行去调用 `KernelMain`。如果 `t0` 里的地址还小些，咱们就接着往下走。到了 `sd zero, 0(t0)` 才有写内存的动作，您把 `0(t0)` 读成“`t0` 里的地址再加上 0 个字节”，要写进去的数来自恒为 0 的 `zero` 寄存器。`sd` 是 store doubleword，一次写 8 字节。写完了靠 `addi` 给 `t0` 加上常数 8，再用 `j 1b` 跳回比较的地方。<RefLink :id="6" preview="RV64I 的 SD 写入 64 位。" />

起点已经按 4096 字节的页大小对齐，终点又是 16 的整数倍，所以咱们每回写 8 字节，写到最后也没有零头。等 `call KernelMain` 调用的函数返回，处理器就该执行 `3:` 旁边的 `wfi` 等待中断了。

## 在 GDB 里看它真的清了

咱们重新启动调试。请您在第一个窗口执行下面的命令。

```bash
cd ~/cppos-lab/mine
cmake --build build --target debug
```

第二个窗口里也请您重新打开刚刚生成的 ELF 文件。

```bash
cd ~/cppos-lab/mine
gdb -q build/kernel.elf
```

这回咱们到 `_start` 就看看内存里的内容，别让处理器走过清零的循环。`&witness` 取的是全局变量的地址。`x/2gx` 里开头的 `x` 是查看内存，`2g` 让 GDB 连着读两个 8 字节的数，末尾的 `x` 指定用十六进制显示。<RefLink :id="7" preview="GDB 的 x 命令如何选取个数、显示格式和每次读取的字节数。" />

```text
target remote 127.0.0.1:1234
tbreak *_start
continue
x/2gx &witness
```

笔者这里的输出多少有点扫兴，咱们内核的头一条指令都还没执行，两个数就都是 0 了。

```text
0x80400000 <witness>:	0x0000000000000000	0x0000000000000000
```

要是咱们就让它这么跑下去，等到了 `KernelMain` 又读到两个 0，您能凭这个断定清零的代码写对了吗？笔者可不敢。咱们只能说这回用 QEMU 装载这个 ELF，停在 `_start` 的时候读到的这 16 字节恰好都是 0。换了装载办法或者换了开发板，您得重新确认内核接手时那段内存的内容。

咱们自己给它写个数进去。下面是 GDB 的命令，`set` 后面的大括号让调试器把指定地址处的内存当成某个类型来写。这里的 `unsigned long long` 占 8 字节，刚好跟 `witness` 的大小一样。咱们把地址转成 `char *`，这样在 GDB 的表达式里加 8，才是往后挪了 8 个字节，写到填充区里。

```text
set {unsigned long long}&witness = 0x1122334455667788
set {unsigned long long}((char *)&witness + 8) = 0xaabbccddeeff0011
x/2gx &witness
```

```text
0x80400000 <witness>:	0x1122334455667788	0xaabbccddeeff0011
```

咱们让处理器停在调用 C++ 之前。笔者这回直接把临时断点设在了 `call KernelMain` 所在的第 16 行，要是您那边的行号不同，记得换成您文件里 `call` 的行号。

```text
tbreak boot.S:16
continue
x/2i $pc
info registers sp t0 t1
x/2gx &witness
```

您看 `t0` 和 `t1` 对上了，内存里的两个数也都清成了 0。

```text
16	2:  call KernelMain
=> 0x8020002c <_start+44>:	auipc	ra,0x0
   0x80200030 <_start+48>:	jalr	14(ra)
sp             0x80410010	0x80410010
t0             0x80400010	2151677968
t1             0x80400010	2151677968
0x80400000 <witness>:	0x0000000000000000	0x0000000000000000
```

栈顶还在 `0x80410010` 的位置，那 64 KiB 咱们一点儿也没动。笔者把从 `la t1, bss_end` 到跳出循环的过程放在了下面，您点“下一步”能看到两次写入各清了哪 8 字节，取消“加入 witness”就能看到空区间的情形。

<CpposBootWalk scene="bss" />

要是咱们把 `sd zero, 0(t0)` 换成什么都不做的 `nop`，您猜猜停在 `call` 的时候内存里是什么？两个数都还在。可您在 `KernelMain` 里读 `witness` 的时候，QEMU 装载时留下的 0 还在那儿，光看读出来的结果发现不了问题。[第六篇](./06-boot-lab.md)咱们就来做这个实验，看看启动测试能不能抓住它。

请您照旧输入 `kill`，等它来问的时候输入 `y` 确认，再敲 `quit` 就退出调试器了。

## 内核里不要有看不见的启动代码

现在 `witness` 进函数时是 0 了。可要是笔者想要的不是 0，是一个全局对象的成员里放着 42 呢？您要是写过 C++ 的构造函数，恐怕已经有主意了，给构造函数传个 42 不就行了。可惜笔者还没来得及打开 GDB，链接器就报错了：

```text
ld.lld: error: kernel requires constant initialization
```

报错的是[链接脚本](./02-cross-compile.md)里 `.init_array` 后面那句 `ASSERT`。咱们平常写的 C++ 程序，运行库的启动代码会在进 `main` 以前替咱们调一遍全局对象的构造函数，这些函数的地址就收在 `.init_array` 里。咱们写的内核没有链接运行库，`boot.S` 里也没人去调这张表。要是让它留在内核里，哪天您在别的文件里定义了一个全局对象，开机时就多跑一段咱们在 `boot.S` 里看不见的代码，万一这段代码出了错，咱们连往串口打一个字的本事都还没有。所以笔者让链接器把这些条目都留下来，只要占了空间，链接的时候就报错。<RefLink :id="8" preview="ELF 对 .init_array 中存放初始化函数指针数组的说明。" />

这是操作系统和普通程序的一个区别，内核里不能有开机时看不见的代码。那初值怎么办？能在编译期确定的，咱们写上 `constinit` 让编译器直接备好放进 `.data`，装载内核的时候就从文件里搬进来了。非得等到运行时才能做的事，咱们在 `KernelMain` 里明明白白地写出来。<RefLink :id="9" preview="constinit 保证变量的初始化是常量初始化。" /> 后面咱们写页池和进程表，都按这个办法来。

## extern "C" 是干什么的

还有个地方笔者一直没解释。明明咱们写的是 C++ 函数，怎么函数名前面还带着个 `extern "C"`？您还记得链接器报 `undefined symbol: KernelMain` 是什么样子吗？咱们把副本里的这一行改成 `void KernelMain() {`，重新链接就能看到。您再用 `llvm-nm` 分别看一下汇编和 C++ 的目标文件，汇编的目标文件里 `U KernelMain` 等着链接器去找定义，C++ 的目标文件里却只有 `_Z10KernelMainv`。

您在 C++ 里可以给两个函数取相同的名字，只要它们的参数列表足以区分彼此就行了。可要是交给链接器的名字也一模一样，链接器怎么知道咱们要调哪一个呢？

Clang 按 C++ 的约定把参数类型等信息也编进了符号名，咱们管这个过程叫名字修饰。咱们用 `extern "C"` 给函数指定 C 语言链接，Clang 就会给出汇编要找的 `KernelMain`。函数体里您照样可以写 C++，咱们并没有把整个文件交给 C 编译器。<RefLink :id="10" preview="C++ 的语言链接说明与函数名" /> 往后凡是要从汇编里调用的 C++ 函数，咱们都在前面加上它。

现在您的 `mine` 里有一个能启动、能设栈、能清零、能调进 C++ 的内核了。可它还一个字都不会说。[下一篇咱们给内核添上往串口打印字符的本事](./04-console.md)，让它自己跟您打个招呼。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA: Supervisor CSRs" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="RISC-V psABI: Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
  <ReferenceItem :id="3" author="RISC-V Assembly Programmer’s Manual contributors" title="RISC-V Assembly Programmer’s Manual" url="https://github.com/riscv-non-isa/riscv-asm-manual/blob/c9cf23dbf1e543cefc8e155239dc6bebb8876e08/src/asm-manual.adoc" />
  <ReferenceItem :id="4" author="cppreference" title="Zero-initialization" url="https://en.cppreference.com/w/cpp/language/zero_initialization.html" />
  <ReferenceItem :id="5" author="GNU Binutils" title="Using as: Numeric Local Labels" url="https://sourceware.org/binutils/docs/as/Symbol-Names.html#Numeric-Local-Labels" />
  <ReferenceItem :id="6" author="RISC-V International" title="RV64I Base Integer Instruction Set: Load and Store Instructions" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/rv64.html" />
  <ReferenceItem :id="7" author="GNU GDB" title="Debugging with GDB: Examining Memory" url="https://sourceware.org/gdb/current/onlinedocs/gdb.html/Memory.html" />
  <ReferenceItem :id="8" author="Xinuos" title="ELF Object File Format: Sections" url="https://gabi.xinuos.com/elf/03-sheader.html" />
  <ReferenceItem :id="9" author="cppreference" title="constinit specifier (since C++20)" url="https://en.cppreference.com/w/cpp/language/constinit.html" />
  <ReferenceItem :id="10" author="cppreference" title="Language linkage" url="https://en.cppreference.com/w/cpp/language/language_linkage.html" />
</ReferenceCard>
