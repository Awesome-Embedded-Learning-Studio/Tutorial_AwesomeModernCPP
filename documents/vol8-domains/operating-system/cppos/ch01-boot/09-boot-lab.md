---
title: "清零的代码删掉了，测试怎么还通过了？"
description: "给启动汇编加一个非零的初值，让串口测试能分辨内核有没有清掉 witness，再故意停用清零指令验证两份镜像都会报错。"
chapter: 1
order: 9
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 清零的代码删掉了，测试怎么还通过了？

笔者把启动汇编里往内存写零的指令换成了 `nop`，也就是让处理器在这里什么也不做。您猜怎么着，普通内核和带检查的内核都通过了测试。就连笔者专门加进去检查清零结果的代码，给出的回答也是：

```text
BSS: clear
cppos: supervisor online
```

要是咱们还用[刚写完的关机测试](./08-shutdown.md)，那倒是很好理解。咱们只要求模拟器正常退出，串口里有一句内核启动了的消息，至于内核有没有清掉全局变量里的内容，谁也没问过它呀。可现在笔者问了，怎么还是看不出区别呢？

您还记得咱们[用调试器查看清零循环](./05-zero-bss.md)时用的 `witness` 吗？咱们把它请回来。这回笔者想稍微偷点懒，省得咱们每改一次代码都得开调试器。往后要是有人把清零的指令删掉了，咱们在 WSL 的 Ubuntu 24.04 里敲一遍 `check` 就能知道。前面装好的 Clang、QEMU 和 CMake 就够用了，咱们写的内核还是 C++23。

## 留好已经能关机的内核

咱们在 Ubuntu 终端里回到自己写的工程，看看上回交给模拟器的镜像。要是您还有一回调试没结束，就在 GDB 的提示符后敲 `kill`，等您用 `y` 确认了再敲 `quit`。下面这些命令都在 Ubuntu 的提示符后面敲：

```bash
cd ~/cppos-lab/mine
cmake -S . -B build -G Ninja
cmake --build build --target check
llvm-nm -nC build/kernel.elf
```

如果您没有看到 `rv64.kernel` 和 `rv64.kernel_ubsan` 都通过，就回到[添加启动测试的地方](./08-shutdown.md)检查一下。特别是 `check` 这个目标都找不到的时候，您得看看根目录的 `CMakeLists.txt` 有没有包含 CTest，配置的时候也可以在 `-G Ninja` 后面加上 `-DBUILD_TESTING=ON`。

咱们用 `llvm-nm` 把内核里面的符号按地址排好，笔者这里的末尾是这样的：

```text
0000000080400000 B bss_begin
0000000080400000 B bss_end
0000000080400000 A kKernelData
0000000080410000 B stack_top
```

咱们清零的范围从 `bss_begin` 开始，到 `bss_end` 所指的地址就停。您把起点和终点的地址放在一起看，居然一模一样！您还记得[第七篇写控制台时给 `KernelMain` 添上 `Print`](./07-console.md)的地方吗？咱们把 `boot/kernel.cpp` 整个换掉了，连定义在 `KernelMain` 外面的全局变量 `witness` 也一块儿拿掉了。现在循环里的 `bgeu` 一比较，起点就已经等于终点了，于是咱们连一次写零的机会都没有。

那 `stack_top` 明明还在更高的地址上呀？您翻一下 `scripts/kernel.ld`，咱们在 `.bss` 这个输出节里定好 `bss_end` 以后，才给内核栈留了空间。咱们借 `.bss` 留的空间比清零循环负责的范围大，别把栈顶当成循环的终点了。

笔者不太希望您为了试一个错误，把好不容易写完的内核改得跑不起来。咱们给实验单独建个目录，下面只复制工程的源文件和构建脚本。`cp` 的 `-R` 是让它连目录里的内容一起复制，最后一个参数指明了副本要放到哪里。

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/bss && cp -R mine/CMakeLists.txt mine/boot mine/cmake mine/kernel mine/scripts mine/test lab/bss/
```

如果 `lab/bss` 已经存在了，您会看到 `mkdir` 报错，后面的 `cp` 也就不会执行了。咱们可以给新目录换个名字，比如把这里和下文的 `lab/bss` 都换成 `lab/bss2`。要是复制时才报了缺文件的错误，您得回头核对 `mine` 里缺了什么，补齐了再另取一个空目录重来。

咱们没把 `mine/build` 带过来。因为 CMake 在里面记下了源文件所在的目录，您把它一起搬过来，原来记的路径还指向 `mine`。咱们干脆让副本从头配置，顺便给马上要改的三个文件留个记录：

```bash
cd ~/cppos-lab/lab/bss
pwd
sha256sum ../../mine/boot/boot.S ../../mine/boot/kernel.cpp ../../mine/test/boot.cmake > ../mine-before.sha256
```

`pwd` 会打印您现在所在的目录，您确认一下末尾是 `cppos-lab/lab/bss`。路径里的 `..` 表示上一级目录，咱们从 `bss` 往上走两级就又回到了 `cppos-lab`。`sha256sum` 给每个文件的内容算了一串校验值，咱们用 `>` 把它们存到实验目录外面。等会儿您就能查出原工程里的文件有没有跟着变了。

::: warning
如果您在做实验的中途重新开了窗口，记得敲 `cd ~/cppos-lab/lab/bss` 再用 `pwd` 核对所在的目录。后面两个工程的文件同名，咱们从编辑器里只看文件名可看不出改的是哪一个。校验值只在开始时存一回就够了，您要是改完了又存一回，那原来的记录就没了。
:::

## 咱们给测试加一句话试试

您在实验目录里敲 `nano boot/kernel.cpp`，把文件改成下面的样子。`nano` 里按 `Ctrl+K` 可以剪掉光标所在的一行，您要是打算整段重写，就把原来的几行剪掉再输入。改好以后您用 `Ctrl+O` 和回车保存，再按 `Ctrl+X` 就能回到终端了。

```cpp
#include "kernel/drivers/console.hpp"

#include <stdint.h>

volatile uint64_t witness;

extern "C" void KernelMain() {
    Print(witness == 0 ? "BSS: clear\n" : "BSS: dirty\n");
    Print("cppos: supervisor online\n");
    Shutdown();
}
```

咱们把 `witness` 放在函数外面，给它选了一个正好占 8 个字节的无符号整数类型 `uint64_t`。按照 C++23 的规定，这样定义的全局整数具有静态存储期，虽然咱们没在后面写 `= 0`，它也应当在咱们读它以前就初始化成零。您要是把定义挪到 `KernelMain` 的花括号里面，写成一个没给初值的普通局部整数，咱们可就不能这么读它了。<RefLink :id="1" preview="静态存储期对象的零初始化规则。" />

咱们希望从内存里读一次 `witness`，所以还保留了 `volatile`。您从问号往两边看，如果读出来的值等于零，就用问号后面的字符串，否则就用冒号后面的字符串。不管选中了哪一个，咱们都会接着打印 `cppos: supervisor online` 然后关机。笔者故意保留了出错时的关机调用，因为咱们想知道测试能不能认出一个错误的值，光是程序停在那里等到超时可说明不了这个问题。

咱们敲 `nano test/boot.cmake`。请您在 `set(expected` 下面加上一行 `"BSS: clear"`，原来的启动消息仍然放在后面。下面是改好的整个文件：

```cmake
cmake_minimum_required(VERSION 3.22)

set(expected
    "BSS: clear"
    "cppos: supervisor online")

math(EXPR limit "256 * 1024")
execute_process(COMMAND ${MACHINE} OUTPUT_FILE "${LOG}" RESULT_VARIABLE result TIMEOUT 20)

file(READ "${LOG}" output LIMIT ${limit})
string(REPLACE "\r" "" output "${output}")
file(SIZE "${LOG}" size)
if(NOT result STREQUAL "0" OR size GREATER_EQUAL limit OR output MATCHES "panic:")
    message(FATAL_ERROR "Boot failed (${result}, ${size} bytes):\n${output}")
endif()
foreach(event IN LISTS expected)
    string(FIND "${output}" "${event}" position)
    if(position EQUAL -1)
        message(FATAL_ERROR "Missing or out-of-order event '${event}' in ${LOG}:\n${output}")
    endif()
    string(LENGTH "${event}" length)
    math(EXPR next "${position} + ${length}")
    string(SUBSTRING "${output}" ${next} -1 output)
endforeach()
```

还记得上回咱们在 `foreach` 里面截掉找过的那段文字吗？脚本找到了 `BSS: clear` 以后，接着找的就是后面的 `cppos: supervisor online`。即使您在日志里找齐了两句话，要是顺序颠倒了，脚本也会报错的。

咱们来重现开头的现象。您敲 `nano boot/boot.S`，把循环里的 `sd zero, 0(t0)` 暂时换成 `nop`。请您保留上下两行的比较和加法，这时候汇编里还没有咱们专门写入非零值的代码。保存了修改以后，咱们在副本里头一回配置和构建：

```bash
cd ~/cppos-lab/lab/bss
cmake -S . -B build -G Ninja
cmake --build build
cmake --build build --target check
tail -n 2 build/kernel.elf.serial.log build/kernel_ubsan.elf.serial.log
```

笔者这边的测试是这么报的：

```text
    Start 1: rv64.kernel
1/2 Test #1: rv64.kernel ......................   Passed    0.12 sec
    Start 2: rv64.kernel_ubsan
2/2 Test #2: rv64.kernel_ubsan ................   Passed    0.10 sec

100% tests passed out of 2
```

咱们让 `tail` 分别把两份串口日志的末尾两行打印出来，连里面的字都一样：

```text
==> build/kernel.elf.serial.log <==
BSS: clear
cppos: supervisor online

==> build/kernel_ubsan.elf.serial.log <==
BSS: clear
cppos: supervisor online
```

您要是已经读到了 `dirty`，也别为了得到笔者的结果就给变量补个赋值。请您记下哪份日志里出现了 `BSS: dirty`，咱们只知道 `witness` 不是零，可没把它的数值打印出来。后面咱们会自己安排进入循环以前的内存内容。

## 那个零是什么时候写进去的？

笔者刚才只问了 `witness` 一个问题，您现在的值是不是零？它回答是零，咱们就说清零循环干活了。那要是它本来就是零呢？

咱们编出来的 `kernel.elf` 里面，除了交给处理器执行的指令，还有写给装载程序看的信息。装载程序负责把文件里的内容放到内存中。咱们让 QEMU 启动内核的时候，处理器之所以能从 `0x80200000` 取到指令，就是因为有人已经把指令放到了那里。您在实验目录敲下面两行，第二行的 `-l` 是小写的字母 L：

```bash
llvm-nm -nC build/kernel.elf
llvm-readelf -l build/kernel.elf
```

咱们要找的是 `witness` 所在的地址。笔者把 `llvm-nm` 的末尾几行摘出来了：

```text
0000000080400000 B bss_begin
0000000080400000 A kKernelData
0000000080400000 B witness
0000000080400010 B bss_end
0000000080410010 B stack_top
```

这回咱们有东西可清了。起点到终点差了十六进制的 `10`，换算成咱们熟悉的十进制就是 16 个字节。可咱们刚才只写了一个 8 字节的整数呀。您打开链接脚本，里面的 `. = ALIGN(kStackAlignment)` 把位置往上调到了 16 字节的边界，剩下的 8 个字节就是这么来的。

咱们接着在 `llvm-readelf` 的输出里找 `LOAD`，也就是装载程序要放进内存的段。笔者这里从 `0x80400000` 开始的那一行是：

```text
  LOAD           0x002000 0x0000000080400000 0x0000000080400000 0x000000 0x010010 RW  0x1000
```

请您顺着列名往下对。`FileSiz` 记的是有多少字节需要从文件里取，咱们这里读到的数字居然是零。`MemSiz` 记的是装入以后要占多少内存，咱们刚才算的 16 字节再加上留给栈的 64 KiB，正好就是这里的 `0x010010`。按照 ELF 的装载约定，能装入内存的段如果比文件里的内容长，多出来的字节就应该为零。<RefLink :id="2" preview="ELF 程序头里 PT_LOAD 的文件大小与内存大小。" />

所以您哪怕亲手把循环里的写操作删了，程序进入 `_start` 的时候，读到的也完全可能已经是零了。至于模拟器分配内存的时候就得到了零，还是装载过程中又写了一回，咱们从串口上这几个字还看不出来。您换成另一种启动办法，比如只把文件里的指令和数据按地址复制过去，连 ELF 的程序头也不交给装载程序了，那咱们又凭什么要求它知道哪里得补零呢？

## 请汇编在循环前写点东西

要是咱们在 `KernelMain` 的开头给 `witness` 赋一个非零值呢？您往回看调用 `KernelMain` 的地方，清零循环已经跑完了。等咱们用 C++ 赋完值再读，那检查的就是刚刚写进去的数了。

笔者打算在汇编里动手。咱们等栈指针 `sp` 有了值，在加载 `bss_begin` 的地址以前，拿 `t2` 暂存 `witness` 的地址，再往 `t3` 里放一个咱们熟悉的数 `-1`。在咱们用的 64 位 RISC-V 上，`-1` 的 64 个二进制位全是 `1`。一条 `sd` 就能把 8 个字节全写进去了。<RefLink :id="3" preview="RV64I 的 SD 指令向内存存入 64 位数据。" />

您在副本里敲 `nano boot/boot.S`，把文件改成下面的样子。除了 `la sp, stack_top` 后面的三行，咱们还要把刚才的 `nop` 恢复成 `sd zero, 0(t0)`。下面是这回要保存的完整内容：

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
    la t2, witness
    li t3, -1
    sd t3, 0(t2)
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

请您把两个 `sd` 分别读一遍。上面的 `sd t3, 0(t2)` 只写 `witness`，咱们拿它准备一个肯定不为零的初值。下面的 `sd zero, 0(t0)` 用的是读出来永远为零的寄存器 `zero`，而 `t0` 每转一圈就会往后挪 8 个字节。照笔者前面列出来的地址，咱们头一回写到了 `witness`，第二回写到了为了对齐留出来的空隙，等第三回比较的时候就该跳到 `2` 了。

咱们重新跑测试。这回不用再配置了，`check` 会让 Ninja 重编改过的汇编文件并重新链接两份镜像：

```bash
cd ~/cppos-lab/lab/bss
cmake --build build --target check
tail -n 2 build/kernel.elf.serial.log build/kernel_ubsan.elf.serial.log
llvm-objdump -d -C build/kernel.elf
```

笔者这里两项都通过了，日志的末尾也和刚才一样。您在反汇编里找一下 `<KernelMain>`，笔者编出来的头几行如下：

```text
0000000080200048 <KernelMain>:
80200048: 00200517     	auipc	a0, 0x200
8020004c: fb853503     	ld	a0, -0x48(a0)
80200050: c511         	beqz	a0, 0x8020005c <KernelMain+0x14>
```

您如果还记得怎么算地址，可以拿第一行指令所在的 `0x80200048`，加上 `0x200` 左移 12 位得到的 `0x200000`，再减去下一行里的 `0x48`。欸，结果正好就是 `0x80400000`！咱们在符号表里找到的 `witness` 就在这里。`ld` 读出了这 8 个字节，紧挨着的 `beqz` 就拿读出来的数跟零比较了。即使您编出来的指令排列跟笔者不同，也可以留意一下读内存和选择字符串的地方。

## 现在再把清零的指令拿掉

咱们还差一步。假如笔者把准备初值的地址写错了，把非零值写到了别处，那么刚才的两项测试照样有可能通过。请您再敲一次 `nano boot/boot.S`，这回只把循环里的 `sd zero, 0(t0)` 改成 `nop`。上面的 `sd t3, 0(t2)` 得留着，连同测试脚本和 C++ 代码都别动了。

```bash
cd ~/cppos-lab/lab/bss
cmake --build build --target check
```

这次咱们想看到的恰恰是失败。笔者这边的 CTest 打印了：

```text
0% tests passed, 2 tests failed out of 2
```

咱们别看到红字就高兴了。要是您把 `nop` 拼错了，构建在汇编那一步就停了，咱们连新内核都没生成。咱们要找的是两项测试都运行了，而且都说找不到 `BSS: clear`。请您在下一行单独敲下面的命令，看看这次的日志：

```bash
tail -n 2 build/kernel.elf.serial.log build/kernel_ubsan.elf.serial.log
```

```text
==> build/kernel.elf.serial.log <==
BSS: dirty
cppos: supervisor online

==> build/kernel_ubsan.elf.serial.log <==
BSS: dirty
cppos: supervisor online
```

如果您这时敲 `cmake --build build --target run`，还会发现 QEMU 照常关机了。连带着 UBSan 的镜像也打印了 `dirty`，因为咱们改的是汇编，给 C++ 加的检查并不知道咱们要求汇编把哪一段内存清零。能让两项测试报错的，是咱们在脚本里明明白白要求过的那句 `BSS: clear`。

要是您改完仍然看到 `clear`，就翻一下副本里反汇编出来的 `_start`，看看把 `t3` 的值存到内存的 `sd` 还在不在，再看看循环里往 `t0` 指向的地址存零的指令还在不在。笔者建议您同时核对一下 `pwd` 和刚才的构建输出，别在一个目录里改好了源码，却跑了另一个目录里的镜像。

## 把实验恢复好

咱们在 `~/cppos-lab/lab/bss` 里用 `nano boot/boot.S` 把 `nop` 换回 `sd zero, 0(t0)`。用来写非零值的三行仍然保留，恢复以后的完整文件就是上面给出的汇编。您保存退出以后再跑一遍：

```bash
cd ~/cppos-lab/lab/bss
cmake --build build --target check
tail -n 2 build/kernel.elf.serial.log build/kernel_ubsan.elf.serial.log
sha256sum -c ../mine-before.sha256
```

笔者恢复以后两项测试都通过了，两份日志里也都重新出现了 `BSS: clear`。请您再看一下校验的结果，三个原文件都应该和开始时记下的内容一致。要是有文件的校验值对不上，就保留自己的改动，回到[关机工程](./08-shutdown.md)和[清零循环](./05-zero-bss.md)核对您写的源码，别拿实验版直接盖过去了。

### 要是只漏掉最后一次写零呢？

还有个小问题留给您。咱们这回清零写了两次，可 `witness` 占的就是头 8 个字节。要是循环写完头 8 个字节就退出了，咱们能从刚才的输出里发现吗？

您要是想试试，咱们还在 `~/cppos-lab/lab/bss` 这个副本里改。请您在 `boot/kernel.cpp` 的 `witness` 定义下面另起一行写上 `volatile uint64_t second;`。光写这么一句可不行，笔者这里链接器就把没人用的 `.bss.second` 给去掉了。请您把 `KernelMain` 里的第一句换成下面这行，两个数都等于零咱们才打印 `BSS: clear`。

```cpp
    Print((witness == 0 && second == 0) ? "BSS: clear\n" : "BSS: dirty\n");
```

您再打开 `boot/boot.S`，在给 `witness` 写入非零值的 `sd t3, 0(t2)` 后面添上两行。您看 `t3` 里还留着 `-1`，咱们正好给 `second` 也写一次。要是咱们让它带着零进循环，漏掉最后一次写入又看不出来了。

```asm
    la t2, second
    sd t3, 0(t2)
```

咱们让循环照常跑完，等两项测试都通过了，您再看看两个整数到底排在了哪儿。

```bash
cmake --build build --target check
llvm-nm -n build/kernel.elf
llvm-nm -n build/kernel_ubsan.elf
```

笔者在普通镜像里看到 `witness` 跟 `bss_begin` 同在 `0x80400000`，`second` 排在了 `0x80400008`，到了 `0x80400010` 才是 `bss_end`。您可别拿定义的顺序猜地址。请您把两份镜像都核对一遍。只有您算出来的清零范围恰好是 16 个字节，两个整数又各占了其中的 8 个字节，咱们才接着往下做。否则您就直接恢复副本，免得最后漏掉的只是填充。

请您在 `la t1, bss_end` 和标号 `1:` 之间加一句 `addi t1, t1, -8`。咱们只把终点往回挪了 8 个字节，循环就只写头一个整数了。您再敲 `cmake --build build --target check`，这回笔者的两项测试都失败了，两份日志里也都找到了 `BSS: dirty`。您只删掉刚加的 `addi t1, t1, -8` 再跑一遍，看看两项测试是不是又都通过了？

做完了咱们把副本也改回来。请您把 `boot/kernel.cpp` 和 `boot/boot.S` 分别恢复成上面只用 `witness` 的完整代码，`test/boot.cmake` 咱们不用动。咱们再跑一遍 `cmake --build build --target check`，确认两项测试都通过了再离开副本。

咱们把实验留在 `lab/bss` 里。您回到[第一站的目录](./index.md)接着往下走时，要接着用的还是 `~/cppos-lab/mine`。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="Zero-initialization" url="https://en.cppreference.com/w/cpp/language/zero_initialization.html" />
<ReferenceItem :id="2" author="System V ABI" title="ELF Object File Format: Program Loading" url="https://gabi.xinuos.com/elf/07-pheader.html" />
<ReferenceItem :id="3" author="RISC-V International" title="RV64I Base Integer Instruction Set: Load and Store Instructions" url="https://docs.riscv.org/reference/isa/v20250508/unpriv/rv64.html" />
</ReferenceCard>
