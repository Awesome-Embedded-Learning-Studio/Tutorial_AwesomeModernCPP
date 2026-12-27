---
title: "给内核的 .bss 清零，怎么一次也没写？"
description: "从 ELF 里找出栈和全局变量各占的地方，再用 GDB 改写内存，单步验证 RISC-V 启动代码在调用 C++ 之前清了哪些字节。"
chapter: 1
order: 5
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 给内核的 .bss 清零，怎么一次也没写？

笔者给上回的内核添了个循环，想在调用 `KernelMain` 之前把 `.bss` 里的内容清零。明明有 64 KiB 的 `.bss`，结果循环里写内存的指令一次也没执行，处理器就准备调用 C++ 函数了。

您还记得[咱们上回在栈上找出来的 42](./04-call-cpp.md) 吗？那个 42 是进了 `KernelMain` 才写进去的。要是咱们在函数外面定义一个没写初值的整数，进了函数就去读它，按 C++ 的规定应该读到 0。可这个 0 从哪儿来呀？

咱们还用 WSL 里的 Ubuntu 24.04，拿上回写好的工程接着做。您会写个带全局变量的 C++ 函数就够了。等会儿笔者要请您用调试器 GDB 故意把这个变量改成别的数，再让 QEMU 模拟的处理器执行咱们写的汇编。到时候咱们一条指令一条指令地走，看看这个数是在哪一步变回 0 的。

## 这 64 KiB 给谁用了

请您保留上回那个局部变量 `answer`，咱们打开 WSL 窗口，回到手写工程的目录里重新构建。咱们用 `llvm-readelf` 看可执行文件里的程序头，`-l` 选的就是程序头，`-W` 让它把一行的内容排开显示。后面的 `llvm-nm -n` 还是按地址顺序列出符号。

```bash
cd ~/cppos-lab/mine
cmake -S . -B build -G Ninja
cmake --build build
llvm-readelf -lW build/kernel.elf
llvm-nm -n build/kernel.elf
```

在 `llvm-readelf` 的输出里，笔者找到了这两行 `LOAD`。它们告诉负责装载内核的程序，咱们有哪些内容要放到内存里。

```text
  Type           Offset   VirtAddr           PhysAddr           FileSiz  MemSiz   Flg Align
  LOAD           0x001000 0x0000000080200000 0x0000000080200000 0x00002e 0x00002e R E 0x1000
  LOAD           0x002000 0x0000000080400000 0x0000000080400000 0x000000 0x010000 RW  0x1000
```

您往右看，`R E` 那行是可读、可执行的代码段。`FileSiz` 是这个段在文件里占的字节数，`MemSiz` 则是放到内存里要占的字节数。咱们这里两列都是 `0x2e`，从文件里取出 46 个字节就够了。

可下面那行 `RW`（可读、可写）就有意思了。咱们要从 `0x80400000` 开始留出 `0x10000` 个字节，换成十进制就是 65536 字节（开头提到的 64 KiB）。文件里给这个段准备的数据有多少呢？您看 `FileSiz` 写的居然是 0。

您在同一份输出里往下找 `Section to Segment mapping`，就能看到链接器把哪些节放在了哪个段里。段的编号是从 0 开始的，所以咱们读到的第二个 `LOAD` 对应下面的 `01`。

```text
 Section to Segment mapping:
  Segment Sections...
   00     .text
   01     .bss
```

咱们平常说的 BSS 就是上面的 `.bss` 节。链接器只要记下它占用的内存大小，文件里就用不着存一大串零了。按照 ELF 的装载规则，可装载段在内存里比在文件里多出来的那一截，应该由负责装载的程序用零填好。您要是换个启动办法，譬如只把一份没有程序头的二进制文件复制到内存里，程序头就帮不上忙了。<RefLink :id="1" preview="ELF 的 PT_LOAD 如何描述文件和内存，.bss 为什么不占文件数据。" />

那么咱们自己写的循环该从哪儿清到哪儿去？笔者从刚才 `llvm-nm` 打出来的符号表里摘了末尾这几行。

```text
0000000080400000 B bss_begin
0000000080400000 B bss_end
0000000080400000 A kKernelData
0000000080410000 B stack_top
```

`bss_begin` 和 `bss_end` 怎么在同一个地址上？咱们回去翻一翻[写链接脚本时给栈留地方的那几行](./03-link-kernel.md)。下面是 `scripts/kernel.ld` 的原文，您对着看就好了。

```ld
    .bss (NOLOAD) : ALIGN(kPageSize) {
        bss_begin = .;
        *(.bss .bss.* .sbss* COMMON)
        . = ALIGN(kStackAlignment);
        bss_end = .;
        . += kKernelStack;
        stack_top = .;
    }
```

请您拿手指把 `bss_end = .` 下面的两行遮起来。这个点号记着链接器当前排到了哪个地址。咱们从一页的开头起排，记下了 `bss_begin`，再把各个目标文件里名字匹配的内容放进来。可上回写的 `answer` 是个局部变量，进了函数才在栈上给它腾地方。咱们还没有全局变量要放进来，所以点号压根儿没动。

咱们再把手挪开。链接器记完 `bss_end` 才往后挪了 `kKernelStack`，把这 64 KiB 留给了栈。您看最后一个右花括号的位置，连栈也算进了 `.bss` 这个输出节。可是咱们给清零循环划的范围从 `bss_begin` 开始，到了 `bss_end` 就停，连 `bss_end` 指的那个字节也不写。写成数学上的区间就是 `[bss_begin, bss_end)`。既然两个地址相等，咱们就没有一个字节要清了。

## 让处理器走一遍这个空循环

笔者想请您把上回的 `boot/kernel.cpp` 再留一会儿。咱们只换启动代码，看看碰到空区间的时候，处理器到底跳到了哪儿。

```bash
cd ~/cppos-lab/mine
nano boot/boot.S
```

请您在编辑器里按 `Ctrl+K` 逐行剪去原来的内容，把整个文件换成下面的代码。敲完了就按 `Ctrl+O`，回车确认原来的文件名就保存好了，您再按 `Ctrl+X` 退出。要是您还没保存就想重新来过，按 `Ctrl+X` 后选 `N` 就行了。

```asm
# OpenSBI 把控制权交给这里时，处理器已经进入主管态。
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

咱们在 `.section` 那一行把接下来写的指令放进 `.text.boot`。这里的 `a` 表示这个节要占用内存，而 `x` 表示里头的代码可以执行。两行 `.equ` 给常数起了名字，`SSTATUS_SIE` 仍然是上回用过的中断开关掩码，新添的 `WORD_BYTES` 则是笔者给每次写入的字节数取的名字。`.global` 让链接器在别的地方也能找到 `_start`，而 `_start:` 标的就是入口地址。

OpenSBI 固件把控制权交给咱们的时候，处理器已经在主管态（S 模式）了。`csrw sie, zero` 把主管态各项中断的使能位清掉，`csrci sstatus, SSTATUS_SIE` 则关掉了主管态中断的总开关。咱们再用 `la sp, stack_top` 把栈顶地址放进栈指针 `sp`。

请您看接连写的另外两条 `la`。笔者借了两个临时寄存器 `t0` 和 `t1`，`t0` 里放的是咱们接下来要写的地址，`t1` 里放的则是清零区间的终点。`la` 是 load address 的缩写，取的是地址。哪怕 `bss_begin` 指的地方刚好有个 42，咱们执行完 `la t0, bss_begin`，`t0` 里装的也还是 `0x80400000`。

### 这几个数字后面怎么一会儿是 f，一会儿又是 b

汇编里的 `1:`、`2:`、`3:` 叫局部数字标签。您把它们当成几个就近用的名字就好。咱们写 `2f`，汇编器就顺着源代码往下找最近的 `2:`，这里的 `f` 取自 forward。写 `1b` 则是回头往上找最近的 `1:`，用的是 backward 的头一个字母。因为有方向又只找最近的那个，您在后面还可以再用同一个数字。<RefLink :id="2" preview="局部数字标签可以复用，向前和向后各找哪一个定义。" />

咱们顺着 `1:` 读下去。`bgeu` 把两个寄存器的内容当成无符号整数来比较。只要 `t0` 里的地址大于或等于 `t1` 里的地址，咱们就跳到 `2:` 那行去调用 `KernelMain`。如果 `t0` 里的地址还小些，咱们就接着往下走。

到了 `sd zero, 0(t0)` 才有写内存的动作。您把 `0(t0)` 读成“`t0` 里的地址再加上 0 个字节”，而要写进去的数来自恒为 0 的 `zero` 寄存器。上回咱们用的 `sw` 一次写一个字（4 字节）。这里的 `sd` 是 store doubleword，一次写的就是一个双字（8 字节）。可别让笔者起的 `WORD_BYTES` 这个名字给绕进去了，RISC-V 指令里的字仍然是 4 字节。<RefLink :id="3" preview="RV64I 的 SD 写入 64 位，SW 写入 32 位。" />

写完了这 8 个字节，咱们靠 `addi t0, t0, WORD_BYTES` 给 `t0` 加上常数 8，再用 `j 1b` 无条件跳回刚才的 `1:` 去比较。可要是咱们一开始就跳到了 `2:`，这几条指令就全都走不到了。等 `call KernelMain` 调用的函数返回，处理器就该执行 `3:` 旁边的 `wfi` 等待中断了。哪怕它从等待中醒了过来，`j 3b` 也会让它回到刚才的 `wfi`。

### 只走一步就到 call 了

咱们在第一个 WSL 窗口里重新构建，再启动等着调试器连进来的 QEMU。您留着这个窗口，让它在本地的 1234 端口等着就好。

```bash
cd ~/cppos-lab/mine
cmake --build build
cmake --build build --target debug
```

请您再打开一个 WSL 窗口，回到刚才的工程目录里启动 GDB。

```bash
cd ~/cppos-lab/mine
gdb-multiarch -q build/kernel.elf
```

见到了 `(gdb)` 提示符，咱们逐行输入下面的命令。除了上回用的入口断点，笔者还在 `boot.S` 第 12 行的 `bgeu` 上设了个临时断点。您如果给代码添过空行，记得把 `12` 换成您文件里 `bgeu` 所在的行号。

```text
target remote 127.0.0.1:1234
tbreak *_start
continue
tbreak boot.S:12
continue
info registers t0 t1
x/i $pc
stepi
x/2i $pc
```

笔者把第二次 `continue` 停下来以后的几行输出贴在这里。您看看两个寄存器里的数，跟符号表里 `bss_begin` 和 `bss_end` 的地址对得上吗？

```text
12	1:  bgeu t0, t1, 2f
t0             0x80400000	2151677952
t1             0x80400000	2151677952
=> 0x80200020 <_start+32>:	bgeu	t0,t1,0x8020002c <_start+44>
16	2:  call KernelMain
=> 0x8020002c <_start+44>:	auipc	ra,0x0
   0x80200030 <_start+48>:	jalr	14(ra)
```

咱们用 `x/i $pc` 看即将执行的指令，用 `stepi` 只执行了一个 `bgeu`，再看 `x/2i $pc` 列出的两条指令，已经是上回见过的 `call` 展开后的 `auipc` 和 `jalr` 了。夹在中间的 `sd` 就这么跳过去了。

咱们要改 C++ 代码了，请您在 GDB 里输入 `kill`。等它问是否结束调试的目标时，您输入 `y` 确认，再敲 `quit` 就能退出调试器了。第一个窗口里可能会显示 QEMU 中断或构建目标失败的消息，因为咱们主动终止了它。等两个窗口都回到了命令行再改文件。

## 加了一个 8 字节的变量，怎么多出来 16 字节

请您在第一个窗口里打开上回的 C++ 文件。

```bash
cd ~/cppos-lab/mine
nano boot/kernel.cpp
```

这回咱们把整个文件换成下面的代码。您仍然按 `Ctrl+O` 再回车保存，按 `Ctrl+X` 就能退出了。

```cpp
#include <stdint.h>

volatile uint64_t witness;

extern "C" void KernelMain() {
    (void)witness;
}
```

笔者管这个全局变量叫 `witness`，让它给咱们的清零循环作个见证。`<stdint.h>` 给咱们提供了 `uint64_t`，也就是正好占 64 位的无符号整数类型。这里沿用了上回的 `volatile`，让编译器保留 `(void)witness` 对这个整数的读取。您看函数里连个等号都没有，写 0 的事得另找人来做了。

咱们把 `witness` 定义在了函数外面，它就有了静态存储期，整个程序运行期间都留着它的存储空间。按 C++23 的规定，像咱们这样没写初值的全局整数要做零初始化。至于它要放在哪个节里、这个零是谁写进去的，那就是咱们选用的工具链和启动环境要解决的事情了。<RefLink :id="4" preview="有静态存储期且未做常量初始化的变量如何零初始化。" />

咱们重新构建一次。笔者给 `llvm-nm` 多加了个大写的 `-S`，这回地址右边还会多出一列符号的大小。您也可以顺便用 `llvm-objdump -d` 看看编译器给 `KernelMain` 生成的指令。

```bash
cmake --build build
llvm-readelf -lW build/kernel.elf
llvm-nm -nS build/kernel.elf
llvm-objdump -d build/kernel.elf
```

原来那行可读、可写的 `LOAD`，笔者这回读到的是下面的数字。

```text
  LOAD           0x002000 0x0000000080400000 0x0000000080400000 0x000000 0x010010 RW  0x1000
```

您看 `FileSiz` 还是 0，`MemSiz` 却从 `0x10000` 涨到了 `0x10010`。咱们多用了 `0x10` 也就是 16 字节。可符号表里 `witness` 的大小明明是 8 啊！

```text
0000000080400000 0000000000000000 B bss_begin
0000000080400000 0000000000000000 A kKernelData
0000000080400000 0000000000000008 B witness
0000000080400010 0000000000000000 B bss_end
0000000080410010 0000000000000000 B stack_top
```

请您把 `0x80400000` 加上 8，链接器排完 `witness` 就到了 `0x80400008`。再往下读脚本里的 `. = ALIGN(kStackAlignment)`，咱们在 `kernel/memory/page_config.h` 里给 `kStackAlignment` 定的是 16。链接器得把当前位置往上凑到 16 的整数倍，所以又空出了 8 字节，到了 `0x80400010` 才记下 `bss_end`。这多出的 8 字节叫填充，算在咱们要清的范围里，跟 `witness` 本身的大小没关系。

咱们为什么要为栈费这个事？因为按这个工程采用的 RISC-V 调用约定，咱们进入函数时栈指针得按 16 字节对齐。栈的大小 `0x10000` 本来就是 16 的整数倍，低地址那头对齐了，高地址那头的 `stack_top` 自然也就对齐了。<RefLink :id="5" preview="整数调用约定要求函数入口的栈指针按 128 位，也就是 16 字节对齐。" />

笔者写循环的时候也用上了这个对齐条件。起点已经按 4096 字节的页大小对齐，终点又是 16 的整数倍，所以咱们每回写 8 字节，写到最后也没有零头了。假如您另写了一个脚本，给循环划出的范围只有 9 字节，第二回的 `sd` 还是会一口气写 8 字节，那就多写了 7 字节。`bgeu` 只管这次写入的起始地址，可没替咱们检查最后一个字节落在哪儿。

您再看反汇编的末尾，笔者用 Clang 23.1.7 编出来的函数只剩下这么几行。

```text
000000008020003a <KernelMain>:
8020003a: 00200517     	auipc	a0, 0x200
8020003e: fc653003     	ld	zero, -0x3a(a0)
80200042: 8082         	ret
```

这里最容易看反的恐怕就是 `ld zero` 了。上面咱们写的 `sd zero, 0(t0)` 把零写进内存，`ld` 的方向恰好反过来。您把 `auipc` 算出的 `0x8040003a` 减去 `0x3a`，正好就是 `witness` 的地址。处理器从那里读了 8 字节，结果往 `zero` 寄存器里一放就丢掉了。因为咱们在 C++ 里只要求读它，读出来的数并没拿来做别的事情。

## 在 GDB 里往变量和填充区各写一个数

咱们重新启动调试。请您在第一个窗口执行下面的命令。

```bash
cd ~/cppos-lab/mine
cmake --build build --target debug
```

第二个窗口里也请您重新打开刚刚生成的 ELF 文件。

```bash
cd ~/cppos-lab/mine
gdb-multiarch -q build/kernel.elf
```

这回咱们到 `_start` 就看看内存里的内容，别让处理器走过清零的循环。`&witness` 取的是全局变量的地址。`x/2gx` 里开头的 `x` 是查看内存，`2g` 让 GDB 连着读两个 8 字节的数，末尾的 `x` 指定用十六进制显示。<RefLink :id="6" preview="GDB 的 x 命令如何选取个数、显示格式和每次读取的字节数。" />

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

咱们自己给它写个数进去。下面是 GDB 的命令，`set` 后面的大括号让调试器把指定地址处的内存当成某个类型来写。这里的 `unsigned long long` 占 8 字节，刚好跟 `witness` 的大小一样。

```text
set {unsigned long long}&witness = 0x1122334455667788
x/2gx &witness
```

您看右边的填充区还没变。

```text
0x80400000 <witness>:	0x1122334455667788	0x0000000000000000
```

::: warning 请核对填充区的位置
咱们接下来要改的是变量外面的内存。请您对着自己的符号表算一下，只有确认 `witness` 和 `bss_end` 之间除了这个整数本身就剩 8 字节的填充，才能照下面的命令写。如果您额外加了别的全局变量，请您结束调试，把 `boot/kernel.cpp` 恢复成上面的版本，重新构建后再从 `_start` 开始调试就好了。
:::

咱们把地址转成 `char *`，这样在 GDB 的表达式里加 8，才是往后挪了 8 个字节。这里笔者特意换了个数，免得等会儿认错了。

```text
set {unsigned long long}((char *)&witness + 8) = 0xaabbccddeeff0011
x/2gx &witness
```

咱们这回就能看出两次写入的区别了。

```text
0x80400000 <witness>:	0x1122334455667788	0xaabbccddeeff0011
```

### 给变量清了零，填充区里的数还在吗

请您像刚才一样停在 `bgeu` 那一行。咱们单步走过比较地址的指令，看看接下来的两条指令是什么。

```text
tbreak boot.S:12
continue
info registers t0 t1
x/i $pc
stepi
x/2i $pc
```

这回 `t1` 比 `t0` 大了 16，咱们可算是走到 `sd` 了！

```text
t0             0x80400000	2151677952
t1             0x80400010	2151677968
=> 0x80200020 <_start+32>:	bgeu	t0,t1,0x8020002c <_start+44>
13	    sd zero, 0(t0)
=> 0x80200024 <_start+36>:	sd	zero,0(t0)
   0x80200028 <_start+40>:	addi	t0,t0,8
```

您别急着敲 `continue`。笔者想看刚执行完 `sd` 的时候，右边的数还在不在。

```text
stepi
x/2gx &witness
```

您看，`witness` 已经清零了，后面那 8 个字节还好好地留着刚写进去的数。

```text
14	    addi t0, t0, WORD_BYTES
0x80400000 <witness>:	0x0000000000000000	0xaabbccddeeff0011
```

咱们用 `stepi 2` 走过 `addi` 和 `j`，回到比较地址的地方。再走两步就执行完第二回的 `bgeu` 和 `sd` 了。

```text
stepi 2
info registers t0 t1
stepi 2
x/2gx &witness
```

笔者这里的 `t0` 果然挪到了 `0x80400008`，第二回的 `sd` 把填充区也清零了。

```text
12	1:  bgeu t0, t1, 2f
t0             0x80400008	2151677960
t1             0x80400010	2151677968
14	    addi t0, t0, WORD_BYTES
0x80400000 <witness>:	0x0000000000000000	0x0000000000000000
```

咱们还得走过 `addi` 和 `j`，再执行一回 `bgeu` 就跳出循环了。请您在调用 C++ 之前停下来看一眼。

```text
stepi 3
x/2i $pc
info registers sp t0 t1
x/2gx &witness
```

请您对着符号表看一看，咱们停下来的时候 `t0` 指着的是栈的哪一头？

```text
16	2:  call KernelMain
=> 0x8020002c <_start+44>:	auipc	ra,0x0
   0x80200030 <_start+48>:	jalr	14(ra)
sp             0x80410010	0x80410010
t0             0x80400010	2151677968
t1             0x80400010	2151677968
0x80400000 <witness>:	0x0000000000000000	0x0000000000000000
```

咱们最后一次写的是 `0x80400008` 到 `0x8040000f`。等 `t0` 到了栈的低地址端 `0x80400010`，处理器就跳出了循环。栈顶还在 `0x80410010` 的位置，那 64 KiB 咱们一点儿也没动。

笔者把本例从 `la t1, bss_end` 到跳出循环的过程放在了下面。您取消“加入 witness”就能看到空区间的情形。等您把它勾回来，演示里只给 `witness` 写了那个非零值，填充区保留了原来的 0。咱们分别勾选和取消“跳过写入”。您点“下一步”走到第二次写入的位置，看看哪一回的填充区里多了“写入了 0”的提示。演示不会改动您在 GDB 里看到的内存。

<CpposBootWalk scene="bss" />

## 把 sd 换成 nop 会怎么样

刚才咱们还停在 `call` 那里。请您在 GDB 里用 `kill` 结束调试，按提示输入 `y` 确认后就可以用 `quit` 退出了。等第一个窗口回到了命令行，咱们就用它来改启动代码。

```bash
cd ~/cppos-lab/mine
nano boot/boot.S
```

这回请您只把 `sd zero, 0(t0)` 那一行换成下面的空操作。处理器执行了 `nop` 就会接着往下走，却不会替咱们写内存。剩下的比较和跳转都照旧。

```asm
    nop
```

您保存退出后在第一个窗口里重新构建，启动改过的内核。

```bash
cmake --build build
cmake --build build --target debug
```

第二个窗口也得请您重新启动 GDB。因为咱们换了指令，原来 `call` 所在的地址也可能跟着变了。

```bash
cd ~/cppos-lab/mine
gdb-multiarch -q build/kernel.elf
```

咱们让处理器在 `_start` 停下来，把刚才用的两个数分别写回原来的位置。笔者这回直接把临时断点设在了 `call KernelMain` 所在的第 16 行。要是您那边的行号不同，记得换成您文件里 `call` 的行号。

```text
target remote 127.0.0.1:1234
tbreak *_start
continue
x/2gx &witness
set {unsigned long long}&witness = 0x1122334455667788
x/2gx &witness
set {unsigned long long}((char *)&witness + 8) = 0xaabbccddeeff0011
x/2gx &witness
tbreak boot.S:16
continue
x/2i $pc
info registers sp t0 t1
x/2gx &witness
```

您看 `t0` 和 `t1`，跟刚才保留 `sd` 时的结果完全一样。可是您再往下看一行，咱们写进去的两个数居然都还在。

```text
16	2:  call KernelMain
=> 0x8020002a <_start+42>:	auipc	ra,0x0
   0x8020002e <_start+46>:	jalr	14(ra)
sp             0x80410010	0x80410010
t0             0x80400010	2151677968
t1             0x80400010	2151677968
0x80400000 <witness>:	0x1122334455667788	0xaabbccddeeff0011
```

要是刚才没用 GDB 改过内存里的数，笔者在这次启动时读到的两个 0 就能一直留到这里。咱们哪怕把写内存的指令去掉了，只检查 `witness` 等不等于 0 也发现不了问题。

### 把写内存的指令改回来

这次咱们就停在调用 C++ 之前。请您照旧输入 `kill`，在确认的时候输入 `y`，再用 `quit` 退出调试器就行了。等第一个窗口的 QEMU 结束了，咱们回去把 `nop` 改回来。

```bash
cd ~/cppos-lab/mine
nano boot/boot.S
```

请您把刚才改过的那行换回下面的内容，别在 `nop` 后面又追加了一行。

```asm
    sd zero, 0(t0)
```

保存退出后咱们重新构建，再看看 `_start` 的反汇编。

```bash
cmake --build build
llvm-objdump -d build/kernel.elf
```

请您确认 `bgeu` 和 `addi` 中间的 `sd` 回来了。笔者这里是下面几行。

```text
80200020: 0062f663     	bgeu	t0, t1, 0x8020002c <_start+0x2c>
80200024: 0002b023     	sd	zero, 0x0(t0)
80200028: 02a1         	addi	t0, t0, 0x8
8020002a: bfdd         	j	0x80200020 <_start+0x20>
```

上回那个 42 是 `KernelMain` 自己写到栈上的。现在咱们有了个全局变量，进函数的时候它已经是 0 了。那要是笔者还想要那个 42，偏要把它放在一个全局对象的成员里，光靠 `sd zero` 怎么办得到呀？[下一篇咱们试试用 `constinit` 给全局对象写个初值](./06-static-init.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="Xinuos" title="ELF Object File Format: Program Loading" url="https://gabi.xinuos.com/elf/07-pheader.html" />
  <ReferenceItem :id="2" author="GNU Binutils" title="Using as: Numeric Local Labels" url="https://sourceware.org/binutils/docs/as/Symbol-Names.html#Numeric-Local-Labels" />
  <ReferenceItem :id="3" author="RISC-V International" title="RV64I Base Integer Instruction Set: Load and Store Instructions" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/rv64.html" />
  <ReferenceItem :id="4" author="cppreference" title="Zero-initialization" url="https://en.cppreference.com/w/cpp/language/zero_initialization.html" />
  <ReferenceItem :id="5" author="RISC-V International" title="RISC-V psABI: Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
  <ReferenceItem :id="6" author="GNU GDB" title="Debugging with GDB: Examining Memory" url="https://sourceware.org/gdb/current/onlinedocs/gdb.html/Memory.html" />
</ReferenceCard>
