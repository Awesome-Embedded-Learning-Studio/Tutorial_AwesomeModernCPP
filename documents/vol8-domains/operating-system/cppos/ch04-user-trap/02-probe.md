---
title: "用户的第一段程序只有两条指令"
description: "把 li 和 ecall 汇编成八个字节，在内核里把它们放进只读可执行的用户页，再读回来核对。"
chapter: 4
order: 2
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 用户的第一段程序只有两条指令

咱们[上回](./01-privilege.md)商量好了让用户程序执行一次 `ecall`。要是整个程序就只有这么一条指令，内核倒是知道它来过了，可咱们怎么知道它算出了什么呢？

笔者还想拿回一个数。咱们在第 1 站[顺着 RV64 的加法指令算过 19 加 23](../ch01-boot/02-cross-compile.md)，当时放返回值的寄存器叫 `a0`。这回咱们也借它用用，在 `ecall` 前面添一条给 `a0` 赋值的指令。这里是咱们自己和用户程序约好用 `a0`，处理器对 `ecall` 并没有必须交出一个整数的要求。<RefLink :id="1" preview="环境调用引发与当前特权级对应的异常。" />

## 请汇编器算一下，程序有多长？

请您在 Ubuntu 终端里用 `nano` 新建一个汇编文件。末尾的 `S` 要大写。写完了按 `Ctrl+O`，等您回车确认了文件名就可以用 `Ctrl+X` 退出了。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
nano kernel/device/rv64/probe.S
```

```asm
.section .rodata.probe,"a"
.balign 4
.global kProbe
kProbe:
    li a0, 42
    ecall
probe_end:
.balign 8
.global kProbeSize
kProbeSize:
    .quad probe_end - kProbe
```

您可能已经注意到了，这里明明写的是指令，笔者怎么把它放进了 `.rodata`，跟内核里的字符串放一块儿了？因为咱们在内核里要做的只是复制一段数据。只要知道它的起点和长度，咱们就能请 `Space::map` 把它搬到另外一页里去。等处理器从那一页取指令的时候，用的才是用户的执行权限。

咱们把第一个字节的位置叫作 `kProbe`，紧跟着最后一个字节的位置叫作 `probe_end`，两个地址一减就知道长度了。您看 `.balign 8` 在哪儿。为了方便 RV64 读一个八字节长的数，咱们让后面的 `kProbeSize` 从八字节的整数倍地址开始。要是把 `probe_end` 放到了对齐指示符后面，万一汇编器为了对齐填了几个字节，咱们算出来的程序就凭空长了一截。

笔者在这里没有把 `kProbeSize` 定义成一个等于长度的符号。咱们专门给它留了地方，用 `.quad` 往里面写一个八字节的整数。待会儿咱们在 C++ 里按名字去读这个数，得有块内存可以读呀。<RefLink :id="2" preview="汇编指示符 .balign、.global、.quad 和 .section 的用法。" />

咱们不用改构建配置就能单独编译 `probe.S`。您在刚才的终端接着敲，笔者只摘出 `.rodata.probe` 的内容：

```bash
mkdir -p ~/cppos-lab/lab
clang --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei \
    -mabi=lp64 -mno-relax -c kernel/device/rv64/probe.S \
    -o ~/cppos-lab/lab/probe-04.o
llvm-objdump -s -j .rodata.probe ~/cppos-lab/lab/probe-04.o
```

```text
Contents of section .rodata.probe:
 0000 1305a002 73000000 08000000 00000000  ....s...........
```

请您跳过表示偏移的 `0000`，把后面的十六进制数字每两个读成一个字节。开头的 `13 05 a0 02` 对应 `li a0, 42`，紧挨着的 `73 00 00 00` 就是 `ecall`。接下来怎么又有八个字节？咱们模拟的 RV64 计算机用小端序，整数的低字节排在低地址，所以 `08` 后面跟着七个零，合起来就是刚算出来的长度 `8`。

咱们写的 `li` 叫作伪指令。它只告诉汇编器咱们要把一个常数装进寄存器，具体用什么指令来做得看您给的常数。您要是把 `42` 改成另一个数，结果未必还占四个字节。何况这套编译选项还允许使用两字节的压缩指令。所以笔者宁可多放一个标号，也不想让 C++ 去猜程序的长度。试过别的常数以后请您改回 `42`。

## 用户页不给写权限，咱们怎么把代码写进去？

请您打开 `cmake/rv64.cmake`，找到 `cppos_image` 里的 `kernel/device/rv64/cpu.S`，在它的下一行添上 `kernel/device/rv64/probe.S`，别改后面的右括号。因为咱们还没有写陷入入口，所以这会儿只加 `probe.S`。

您可以用 `cp boot/kernel.cpp ~/cppos-lab/lab/kernel-03.cpp` 留一份原稿。接着咱们敲 `nano boot/kernel.cpp`，把上站用两棵树测试字符串的内容换成下面这个小实验。笔者把整个文件贴在这里：

```cpp
#include <stddef.h>
#include <stdint.h>

#include "kernel/drivers/console.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "kernel/memory/space.hpp"

extern "C" const unsigned char kProbe[];
extern "C" const size_t kProbeSize;

extern "C" void KernelMain() {
    {
        Space space;
        constexpr auto kEntry = memory::kImageBegin;
        Require(space.create() && space.map(kEntry, Access::kExecute, kProbe, kProbeSize),
                "code");
        unsigned char copy[8]{};
        Require(kProbeSize == sizeof(copy), "probe length");
        Require(space.read(copy, kEntry, sizeof(copy)), "read code");
        for (size_t i = 0; i < sizeof(copy); ++i) {
            Require(copy[i] == kProbe[i], "probe bytes");
        }
        Require(!space.write(kEntry, copy, 1), "writable code");
        Decimal(kProbeSize);
        Print(" bytes ready\n");
    }
    Require(Pages::self().available() == memory::kPageCount, "leaked tree");
    Shutdown();
}
```

您看开头的 `extern "C"` 声明，咱们把 `kProbe` 当作数组，而 `kProbeSize` 里的数就按 `size_t` 来读。因为咱们没给数组声明写元素个数，所以不能在这里靠 `sizeof(kProbe)` 算出它的大小。上面临时拿来核对的 `copy` 倒是个大小已知的数组。笔者故意让这个小实验只认刚才看到的八个字节，等咱们正式装程序就用不着这个数组了。

您回头看一下上一站写的 `Space::map`。咱们从页池拿到物理页，用 `CopyBytes` 把指令写进了物理页，才把页号和权限填进用户的页表。`Access::kExecute` 在 `permissions` 里面配的是可读、可执行的用户页，压根儿没给咱们写权限。

等咱们再拿用户虚拟地址去调用 `space.write`，它就得按表项查写权限了。您看笔者特地让它写回原来的第一个字节。就算写完了连一个比特都不变，可查权限的时候哪儿管您写进去的是什么呀？所以咱们在 `Require` 里用 `!` 等着它报失败。

咱们在 Ubuntu 终端里编译运行。如果您是接着上一篇操作的，CMake 会沿用 `build-04` 里的配置。重开过终端的话，下面也把需要的路径写上了。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-04 -G Ninja
cmake --build build-04 --target run
```

咱们这次应该看到 `8 bytes ready`。如果链接器报的是找不到 `kProbeSize`，请您拿 `llvm-nm ~/cppos-lab/lab/probe-04.o` 看一下有没有那个大写开头的 `Size`，再回到 CMake 确认加的是 `probe.S`。如果串口打印的是 `panic: code`，那已经过了链接这一步了，咱们要看的是根页表有没有建好、传给 `map` 的地址有没有按页对齐，以及传进去的是长度还是长度的地址。

::: warning
咱们这回只用 `run`。第 3 站留下的启动测试还在找 `Sv39 ok`，要是您现在用 `check`，它当然找不到原来的那行字了。请别把测试里的预期输出改成 `8 bytes ready`，咱们这次甚至没取过一条用户指令，等用户程序跑完了能回来再换测试。
:::

咱们写的两条指令都没碰栈。那要不要专门给用户准备一个栈呢？笔者倒想把问题倒过来问，倘若让用户沿用内核的 `sp`，等它把 `sp` 改了，咱们到哪儿去找原来的内核栈？下一篇咱们[给两份栈指针各找个地方放](./03-context.md)。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="RISC-V International" title="Machine-Level ISA: Environment Call and Breakpoint" url="https://docs.riscv.org/reference/isa/v20260120/priv/machine.html" />
<ReferenceItem :id="2" author="GNU Binutils" title="Using as: Assembler Directives" url="https://sourceware.org/binutils/docs/as/Pseudo-Ops.html" />
</ReferenceCard>
