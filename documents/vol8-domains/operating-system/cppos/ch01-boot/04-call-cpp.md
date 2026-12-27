---
title: "从汇编调用 C++ 函数，找找栈上的 42"
description: "给手写内核设好栈指针，从 _start 调用 KernelMain，用 GDB 看局部变量写到了哪里，函数又是怎么返回的。"
chapter: 1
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

# 从汇编调用 C++ 函数，找找栈上的 42

[上回咱们用 GDB 停在了内核的第一条指令上](./03-link-kernel.md)。笔者还特地看了一眼栈指针 `sp`，读出来的是 `0x80045e30`。咱们明明在链接脚本里给栈留了 64 KiB，连栈顶 `stack_top` 的地址 `0x80410000` 都算出来了，处理器怎么还在用别的地址呢？

您在 C++ 里定义一个指针试试。哪怕旁边就有一个现成的数组，您不把数组的地址赋给指针，指针怎么知道该往哪里指呢？咱们还少写了这么一句赋值。至于少了这一句会怎么样，笔者想请您在那个空空如也的 `KernelMain` 里定义一个局部变量，咱们一起看看编译器打算往哪里写。

咱们接着用上回的两个 WSL 窗口。一个窗口里让 QEMU 模拟一台 64 位的 RISC-V 计算机，另一个窗口里咱们用 GDB 调试。您会写一个不带参数的 C++ 函数就够了。连打印的代码都用不着写，咱们直接去内存里读出函数刚写进去的 42。

## 给空函数添两行代码

如果您还停在上回的断点上，请在第二个窗口的 GDB 里敲 `kill`。等 GDB 问您是否结束调试时，您敲 `y` 回车确认后就可以用 `quit` 退出了。第一个窗口里的 QEMU 也就退出了，您可能会看到构建工具提示任务中断。上回做过改入口地址的小实验也没关系，咱们回到原来的手写工程里改代码。

```bash
cd ~/cppos-lab/mine
nano boot/kernel.cpp
```

上回咱们留在这里的函数已经有第一行和末尾的右花括号了。万一您打开的是个空文件，就按 `Ctrl+X` 退出去检查刚才敲的路径。如果 nano 问您是否保存，选 `N` 就可以放弃刚才的修改。

请您把 `boot/kernel.cpp` 的全部内容换成下面这几行。咱们还用上回配置好的 Clang 按 C++23 编译。

```cpp
extern "C" void KernelMain() {
    volatile int answer = 42;
    (void)answer;
}
```

您按 `Ctrl+O` 再回车就保存好了，接着就可以按 `Ctrl+X` 退出 nano 了。

您可能觉得奇怪，写个普普通通的 `int answer = 42` 不行吗？笔者另外拿了一份代码试了试，只去掉了 `volatile`，编译的时候照旧开着 `-O2` 优化。您猜函数还剩几条指令？就剩了末尾返回用的 `ret`。因为咱们算完了也没用这个数，编译器连写入 42 的指令也省了。

所以笔者给这个 `int` 加了 `volatile`，让编译器保留对它的访问。您再看下一行，咱们把 `answer` 转成了 `void`，明摆着连结果都不要了。那还读不读呢？这里咱们直接写的是带 `volatile` 限定的变量名，按 C++23 的规定仍然要读它的值，只是读出来的结果随即就丢了。您待会儿可以找一找，编译器把读出来的数放到哪个寄存器里去了。<RefLink :id="1" preview="C++ 表达式的结果被丢弃时，哪些情况仍然要读取对象" />

::: warning
咱们加 `volatile` 是为了观察这次读写。您要是让两个线程同时修改同一个整数，光加 `volatile` 可保证不了操作的原子性，也代替不了线程之间的同步。连今天这个 `int` 放在栈上的哪个位置，您也得看编译出来的指令才能知道。<RefLink :id="2" preview="volatile 对访问和线程同步分别有什么影响" />
:::

## 谁来调用 KernelMain

现在就算咱们重新编译一遍，处理器能走到这两行代码吗？您还记得 `_start` 里写的 `j _start` 吧。处理器每回都跳回原地，链接器索性把没人用的 `KernelMain` 给去掉了。咱们得把调用函数的那一行也写出来。

```bash
cd ~/cppos-lab/mine
nano boot/boot.S
```

请您把原来的四行汇编全部换成下面的内容，按刚才的办法保存退出。要是把旧的 `j _start` 留在了 `_start:` 底下，咱们后面加多少行都没用了。

```asm
# OpenSBI 把控制权交给这里时，处理器已经进入主管态。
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

### 两个 sie 指的是同一个东西吗

咱们写的内核还没法处理中断。比方说定时器到了约定的时间，处理器可以暂时放下手头的程序，转去执行处理这次中断的代码。可咱们连处理代码放在哪里都没告诉它，当然不希望刚进内核就让定时器把执行的程序打断了。

OpenSBI 固件把控制权交给咱们的时候，处理器已经在主管态（S 模式）了。咱们能在这个模式下读写一些专门的寄存器。它们的名字叫控制与状态寄存器，英文缩写就是指令开头的 `csr`。这里用到的两个寄存器叫 `sie` 和 `sstatus`。<RefLink :id="3" preview="主管态的状态寄存器和中断使能寄存器" />

您看 `csrw sie, zero`，末尾的 `w` 取的是写入（write）的意思。`zero` 是通用寄存器 `x0` 的别名，咱们从它读到的永远是 0。往哪儿写这个 0 呢？往主管态的中断使能寄存器 `sie` 里写。所谓使能就是允许相应的中断，譬如主管态的定时器中断和外部中断各有自己的一位。咱们往整个寄存器写 0，就把其中能关的各项中断都关了。

那下一句怎么还有个大写的 `SIE`？您往文件开头找一下 `.equ`。咱们让汇编器给 `1 << 1` 这个数起了个名字叫 `SSTATUS_SIE`。您从右往左数，最低的一位编作第 0 位。咱们把 1 向左挪一位就得到了二进制的 `10`，也就是十六进制的 `0x2`。这个数的第 1 位是唯一为 1 的位，正好选中了主管态状态寄存器 `sstatus` 里的 `SIE` 位。

咱们再读一遍 `csrci sstatus, SSTATUS_SIE`。`c` 取的是清除（clear）的意思，`i` 表示用指令里直接给出的数（立即数）。咱们把用来选择位的这个数叫掩码。您在掩码里把哪一位置成 1，处理器就把寄存器里对应的位清成 0。您要是把这里也写成 `csrw sstatus, zero`，连别的可写状态位也一块儿改了。

您拿定时器中断来想就清楚了。咱们在主管态运行的时候，哪怕 `sie` 里允许了主管态定时器中断，只要 `sstatus` 的 `SIE` 位还是 0，处理器就不会转去执行主管态的中断处理程序。咱们把分项的使能位和总的使能位都清了。这样写可管不到更高一级的机器态（M 模式）中断，也不能让一条本来就非法的指令变得合法。

### 栈顶的地址总算用上了

您看 `la sp, stack_top`，`la` 是 load address 的缩写。咱们要把 `stack_top` 这个符号代表的地址放进 `sp`，可没让处理器跑到那个地址去读一个数。上回链接脚本刚好把 `stack_top` 定在了留给栈的那段内存的末尾，它指向的已经是栈外的第一个字节了。

那咱们让栈指针指到末尾，头一次往栈里写会不会就写出去了？这就得看编译器跟写汇编的人是怎么约定的了。您翻开 RISC-V 的 psABI，也就是专门为 RISC-V 制定的应用二进制接口规范，开头就能找到寄存器的分工。咱们用 `x2` 当栈指针 `sp`，用 `x1` 存放函数的返回地址，后者的别名叫 `ra`。<RefLink :id="4" preview="RISC-V psABI 对整数寄存器用途的约定" />

咱们编译时选了 `-mabi=lp64`。按这里的标准调用约定，栈向低地址增长。您要在栈上用一段空间，就得把 `sp` 往小了减。咱们进函数时还得让 `sp` 按 128 位对齐，也就是让它的值是 16 字节的整数倍。函数执行期间也得保持这样的对齐。您看看 `0x80410000` 的末尾，十六进制的最后一位是 0，正好是 16 的整数倍。<RefLink :id="5" preview="RISC-V psABI 的整数调用约定与栈对齐要求" />

剩下的 `call KernelMain` 您大概一眼就看懂了，咱们要调用 `KernelMain`。不过笔者还有个问题，您在 C++ 里写完这个函数就直接打了个右花括号，处理器怎么知道该回到汇编的哪一行呢？咱们编译出来看看。

## 反汇编里怎么找不到 call 了

请您在第一个窗口的 Bash 里编译内核。后两条命令跟上回的一样，咱们要查链接后的符号表，再读一读 `_start` 的反汇编。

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

咱们刚写的 `la` 和 `call` 怎么都不见了？您在汇编里可以把常用的操作写成一句，汇编器会替咱们换成一条或多条机器指令，这样的写法叫伪指令。连头两行您还能认出来的 `csrw` 和 `csrci` 也是简写，反汇编工具显示的时候又替咱们写回了熟悉的样子。<RefLink :id="6" preview="RISC-V 汇编手册里的地址装载、函数调用和伪指令" />

咱们来算算 `la` 对应的两条指令。上回您见过程序计数器 `pc`，它记着当前指令的地址。咱们在 `auipc` 给出的 20 位立即数右边补上 12 个零，手里就有了一个 32 位的偏移量。可咱们用的是 RV64，还差的 32 位补什么呢？您把偏移量的最高位往左重复写 32 遍就行了。咱们管这叫符号扩展，扩展到 64 位以后才加上 `auipc` 自己的地址。<RefLink :id="9" preview="RV64I 对 AUIPC 的偏移量和符号扩展的规定" />

您拿十六进制算就方便了，往左移 12 位恰好是在原来数字的末尾补三个 0。咱们从 `0x210` 算出来的 `0x00210000` 是个正数，所以咱们在左边补的都是 0。这里算出来的是 `0x80200008 + 0x210000 = 0x80410008`。接着 `addi` 再给 `sp` 加上指令里的 `-0x8`，咱们就得到了 `0x80410000`。跟符号表里的 `stack_top` 一样吧？

下面轮到 `call` 了。您看地址 `0x80200010` 上的 `auipc`，这回加上去的数是 0，所以 `ra` 里暂时放的就是 `0x80200010`。接下来的 `jalr` 要跳到哪里呢？用刚才的 `ra` 加上 `0xe`，再把结果的最低位清成 0。咱们算出来的 `0x8020001e` 已经是偶数了，正好就是 `KernelMain` 的地址。

您可别把 `0x8020001e` 当成返回地址了。`jalr` 在算出跳转目标的同时，还把自己后面一条指令的地址写回了 `ra`。这里的 `jalr` 占了 4 个字节，所以写回去的是 `0x80200014 + 4 = 0x80200018`。您在反汇编里找找这个地址，函数回来就该执行 `wfi` 了。

### 中断都关了，怎么还要等中断

`wfi` 取的是 Wait for Interrupt 的首字母。写到这里咱们暂时没事可做了，所以笔者允许处理器停下来等中断。可您不能指望它一直停在这里，RISC-V 规范甚至允许处理器把 `wfi` 当作一条什么也不做的指令。那要是处理器接着往下走呢？<RefLink :id="7" preview="RISC-V 特权指令规范中 WFI 允许的行为" />

您看汇编末尾的 `j 1b`。咱们在 `wfi` 前面写了个数字标号 `1:`，`b` 取的是 backward 的意思，让汇编器往回找最近的 `1:`。所以即使处理器从等待中醒了过来，执行到 `j` 也就又回到了 `wfi`。要是少了这个跳转，您看看 `0x8020001c` 后面紧挨着谁？刚刚返回的 `KernelMain` 可就又要执行了。

## 请 GDB 帮咱们找 42

栈顶和返回地址都算出来了，咱们拿 GDB 来核对一下。请您在第一个窗口启动 QEMU，让它停下来等第二个窗口里的调试器。

```bash
cd ~/cppos-lab/mine
cmake --build build --target debug
```

您在第二个 WSL 窗口的 Bash 里打开同一份内核文件。

```bash
cd ~/cppos-lab/mine
gdb-multiarch -q build/kernel.elf
```

等您看到 `(gdb)` 提示符，就可以逐行输入下面的调试命令了。咱们还用临时断点 `tbreak` 让处理器停在 `_start`。

```text
target remote 127.0.0.1:1234
tbreak *_start
continue
info registers pc sp
```

您看最后一条命令的输出，笔者这里还跟上回一样。咱们刚停在 `_start` 的入口处，连第一条写 `sie` 的指令都没执行。此时 `sp` 里还是固件交接时留下的数，您那里不一定跟笔者一样。

```text
pc             0x80200000	0x80200000 <_start>
sp             0x80045e30	0x80045e30
```

咱们把下一个临时断点放在 `KernelMain` 的入口处。请您保留名字前面的星号，因为咱们要从函数的第一条机器指令开始看，连编译器给函数开头加的几条指令都不想跳过。等处理器停下来了，咱们顺便让 GDB 从 `pc` 指向的地方显示六条指令（`x/6i`）。

```text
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

这回 `sp` 对上了。您顺着看下来，`pc` 里放的是咱们要去的地方，`ra` 里放的是咱们要回来的地方。两个数恰好只差了 6 个字节，其间放着一条 4 字节的 `wfi` 和一条 2 字节的 `j`。咱们编译时允许使用 RISC-V 的压缩指令，所以您会看到有些指令只占两个字节，往下找指令的时候不能每次都加 4。

### 栈向低地址长，为什么写的时候又要加 12

您看第一行的箭头，`addi sp,sp,-16` 马上就要执行了。咱们给返回的地方设个临时断点，趁现在 `ra` 里还放着返回地址，直接敲 `tbreak *$ra` 就行了。如果您看到的指令跟笔者的一样，咱们就接着走一步看看 `sp`。要是您看到的指令不同，就暂时只敲第一行好了，等咱们认出了哪条指令在写 42 再往下走。

```text
tbreak *$ra
stepi
info registers sp
```

笔者看见 GDB 把源码里的第二行显示了出来，栈指针也变了。

```text
2	    volatile int answer = 42;
sp             0x8040fff0	0x8040fff0
```

咱们从 `0x80410000` 减掉了 16，腾出来的空间从 `0x8040fff0` 一直到 `0x8040ffff`。函数为了本次调用在栈上用的这块空间，咱们管它叫栈帧。您可能会问，咱们的 `int` 明明只占 4 字节，怎么一下子用了 16 字节？要是光减掉 4，`sp` 可就不满足刚才说的对齐要求了。

您再看 `li a0,42`。`li` 是把立即数装进寄存器的伪指令，编译器借了一个通用寄存器 `a0` 来放 42。咱们要是走到这里就去内存里找，可还早了一步。真正写内存的是紧跟着的 `sw a0,12(sp)`。`sw` 是 store word 的缩写，咱们用它往内存里写一个字。哪怕咱们用的是 64 位的处理器，RISC-V 里的一个字也只占 4 字节。

那 `12(sp)` 怎么读呢？请您从现在的 `sp` 往高地址数 12 个字节，算出来的 `0x8040fff0 + 12 = 0x8040fffc` 就是开始写的地址。您把后面三个字节也数上，最后一个字节刚好写到了 `0x8040ffff`。咱们往低地址挪的是栈指针，编译器给 `answer` 挑的位置却在栈帧的高地址一头。

现在您可以算算开头的问题了。假如咱们漏了 `la sp, stack_top`，还拿笔者进 `_start` 时读到的 `0x80045e30` 来算，`sw` 尝试写入的地址就是 `0x80045e30 - 16 + 12 = 0x80045e2c`。这个地址压根儿就没落在咱们给栈留的 64 KiB 里。

咱们要停在刚写完 42 的时候。您要是还停在上面的 `li a0,42`，后面紧跟的又是 `sw a0,12(sp)`，就可以用下面的 `stepi 2` 一口气走完 `li` 和 `sw` 了。

要是您编译出来的指令跟笔者的不同，咱们设好返回断点后就交替敲 `x/i $pc` 和 `stepi`，每走一步都看看接下来要执行的指令。等您用 `x/i $pc` 看到了写入 42 的 `sw`，咱们还得再敲一次 `stepi` 才算执行完了它。这时候您就停下来，别再敲下面的 `stepi 2` 了。

您走过了 `sw` 就只用下面的第二行。`x/wd` 让咱们从给出的地址读一个 4 字节的字（`w`），用十进制（`d`）显示读到的数。偏移量也得用您自己看到的数，比如 `8(sp)` 对应的就是 `x/wd $sp+8`。

```text
stepi 2
x/wd $sp+12
```

笔者在内存里找到了 42，GDB 也正好停在了读 `answer` 的那一行。

```text
0x0000000080200026	3	    (void)answer;
0x8040fffc:	42
```

您看看接下来要执行的 `lw zero,12(sp)`。`lw` 是 load word 的缩写，正好把咱们刚写进去的一个字读回来。可放结果的地方怎么是 `zero`？开头咱们从 `zero` 读出来的是 0，往它里面写什么也留不住。编译器得保留对 `answer` 的读取，又用不着保存读出来的值，您看它选的寄存器多合适。

笔者把本例的反汇编做成了一个逐步演示，从 `call KernelMain` 刚执行完的地方开始。您可以点几次“下一步”。等 `a0` 里有了 42 的时候，`0x8040fffc` 里写进去了吗？演示用的是上面列出的指令和地址，您点按钮不会让另一个窗口里的 GDB 跟着走。

<CpposBootWalk scene="stack" />

### 返回地址也放到栈上了吗

请您回头数数 `KernelMain` 里往内存写了几次。笔者只找到了写 `answer` 的一次，压根儿就没找到把 `ra` 存进栈里的指令。咱们写的 `KernelMain` 没再调用别的函数，这样的函数也叫叶函数。既然函数里的指令都没有改过 `ra`，又何必存一遍再取出来呢？

要是咱们在函数中间又来了一次普通的 `call`，新的返回地址就会覆盖原来的 `ra`。到时候还得回到 `_start` 的话，咱们就得在调用之前把原来的返回地址另找个地方保存好，栈帧里就可以留出这样的地方。可别拿以后的代码来猜今天的栈帧都装了些什么。

咱们还剩下 `addi sp,sp,16` 和 `ret` 没讲。前者把刚才减掉的 16 加了回来，后者是返回用的伪指令，跳回 `ra` 指向的地方。您还记得咱们在返回地址上设的临时断点吗？让处理器接着跑吧。

```text
continue
x/2i $pc
info registers sp
```

您看笔者这里的输出，处理器回到 `wfi` 了，连 `sp` 也跟刚进函数时一样了。

```text
10	1:  wfi
=> 0x80200018 <_start+24>:	wfi
   0x8020001c <_start+28>:	j	0x80200018 <_start+24>
sp             0x80410000	0x80410000
```

咱们把栈指针加回去的时候，有哪条指令把 42 擦掉了吗？没有。可是 `KernelMain` 已经返回了，局部变量 `answer` 的生存期也就结束了。哪怕您用调试器在原地址还能读到 42，下次函数调用也完全可能把别的东西写到那里。

请您在第二个窗口的 GDB 里敲 `kill`，询问是否确认的时候敲 `y` 回车，等提示符回来了再敲 `quit`。第一个窗口里的 QEMU 退出后，咱们就可以在 Bash 里做最后一个小实验了。

## 去掉 extern "C" 试试

还有个地方笔者一直没解释。明明咱们写的是 C++ 函数，怎么函数名前面还带着个 `extern "C"`？这回有汇编代码来调用它了，咱们正好可以去掉 `extern "C"` 看看有什么区别。

咱们只改副本。请您在第一个窗口里新建实验目录，`mkdir -p` 允许咱们沿用已有的 `lab`。如果最后一条命令提示已经有了 `linkage`，您就停下来换个没用过的名字，下面命令里的 `lab/linkage` 也要跟着改。

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/linkage
```

目录建好了，咱们用 `cp -r` 连同子目录一起复制手写工程的源码和配置。您别把原来的 `build` 一起带过来，里面记着原来工程的路径。

```bash
cd ~/cppos-lab/mine
cp -r CMakeLists.txt boot cmake kernel scripts ~/cppos-lab/lab/linkage/
cd ~/cppos-lab/lab/linkage
nano boot/kernel.cpp
```

请您只把第一行改成下面这样，余下的三行原封不动。

```cpp
void KernelMain() {
```

等您保存退出以后，咱们在副本里重新编译。

```bash
cd ~/cppos-lab/lab/linkage
cmake -S . -B build -G Ninja
cmake --build build
```

您看报错的是谁。笔者这里 Clang 已经把 C++ 的目标文件编译出来了，等到链接器 `ld.lld` 来找 `KernelMain` 的时候才报错：

```text
ld.lld: error: undefined symbol: KernelMain
```

咱们明明还把函数定义留在文件里，怎么就说没定义呢？您用 `llvm-nm` 分别看一下汇编和 C++ 的目标文件，`-u` 只列出文件里引用了却没在本文件里定义的符号。

```bash
llvm-nm -u build/CMakeFiles/kernel.dir/boot/boot.S.obj
llvm-nm -n build/CMakeFiles/kernel.dir/boot/kernel.cpp.obj
```

您看汇编的目标文件，前面带 `U` 的两个名字都等着链接器到别处去找定义。`stack_top` 咱们写在链接脚本里了，剩下的就只有 `KernelMain` 了。

```text
                 U KernelMain
                 U stack_top
```

可笔者在 C++ 的目标文件里找到的函数名字却是这样的：

```text
0000000000000000 T _Z10KernelMainv
```

您在 C++ 里可以给两个函数取相同的名字，只要它们的参数列表足以区分彼此就行了。可要是交给链接器的名字也一模一样，链接器怎么知道咱们要调哪一个呢？所以这里的 Clang 按 C++ 的约定把参数类型等信息也编进了符号名，咱们管这个过程叫名字修饰。就算咱们一个重载也没写，编译器照样会这么做。

您给 `llvm-nm` 加个大写的 `-C`，就能把修饰过的名字还原给咱们看了。

```bash
llvm-nm -C build/CMakeFiles/kernel.dir/boot/kernel.cpp.obj
```

这回您能认出来了吧？

```text
0000000000000000 T KernelMain()
```

可惜咱们改的只是显示方式，汇编里写的 `call KernelMain` 仍然找不到同名的定义。咱们用 `extern "C"` 给函数指定 C 语言链接，在这里 Clang 就会给出汇编要找的 `KernelMain`。函数体里您照样可以写 C++，咱们并没有把整个文件交给 C 编译器。<RefLink :id="8" preview="C++ 的语言链接说明与函数名" />

咱们把副本也恢复好。请您重新打开副本里的文件。

```bash
cd ~/cppos-lab/lab/linkage
nano boot/kernel.cpp
```

把第一行改回下面的样子，您按 `Ctrl+O` 回车保存后再按 `Ctrl+X` 退出。

```cpp
extern "C" void KernelMain() {
```

咱们重新构建副本，确认能链接了再看一回没有加 `-C` 的符号表。

```bash
cmake --build build
llvm-nm -n build/CMakeFiles/kernel.dir/boot/kernel.cpp.obj
```

笔者这里已经能生成 `kernel.elf` 了，目标文件里的函数名也跟汇编用的名字一样了。

```text
0000000000000000 T KernelMain
```

咱们回到手写工程里去。

```bash
cd ~/cppos-lab/mine
```

刚才找 42 的时候，咱们很容易就找到了给 `answer` 赋初值的指令。要是笔者把变量挪到函数外面，连 `= 42` 也去掉了，您在 `KernelMain` 里头一回读它的时候，谁来保证读到的是 0 呢？[下一篇咱们动手给内核的 `.bss` 清零](./05-zero-bss.md)，还要在 GDB 里故意往那儿写个别的数试试。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="cppreference" title="Expressions: Discarded-value expressions" url="https://en.cppreference.com/w/cpp/language/expressions.html#Discarded-value_expressions" />
  <ReferenceItem :id="2" author="cppreference" title="cv (const and volatile) type qualifiers" url="https://en.cppreference.com/w/cpp/language/cv.html" />
  <ReferenceItem :id="3" author="RISC-V International" title="Supervisor-Level ISA: Supervisor CSRs" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="4" author="RISC-V International" title="RISC-V psABI: Register Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-register-convention.html" />
  <ReferenceItem :id="5" author="RISC-V International" title="RISC-V psABI: Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
  <ReferenceItem :id="6" author="RISC-V Assembly Programmer’s Manual contributors" title="RISC-V Assembly Programmer’s Manual" url="https://github.com/riscv-non-isa/riscv-asm-manual/blob/c9cf23dbf1e543cefc8e155239dc6bebb8876e08/src/asm-manual.adoc" />
  <ReferenceItem :id="7" author="RISC-V International" title="Machine-Level ISA: Wait for Interrupt" url="https://docs.riscv.org/reference/isa/v20250508/priv/machine.html" />
  <ReferenceItem :id="8" author="cppreference" title="Language linkage" url="https://en.cppreference.com/w/cpp/language/language_linkage.html" />
  <ReferenceItem :id="9" author="RISC-V International" title="RV64I Base Integer Instruction Set: Integer Register-Immediate Instructions" url="https://docs.riscv.org/reference/isa/v20250508/unpriv/rv64.html#3-2-1-integer-register-immediate-instructions" />
</ReferenceCard>
