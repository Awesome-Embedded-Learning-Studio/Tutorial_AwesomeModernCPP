---
title: "让 fault 读一回空地址，再试试内核和代码页"
description: "在 QEMU 里的 cppos 加入现成的权限自测，对照 RV64 指令和页表，看看哪次找不到页，哪次找到了却不许读写。"
chapter: 13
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

# 让 fault 读一回空地址，再试试内核和代码页

上一回咱们让父子两个进程各自在 `0x11000` 写了一个数。父亲的 73 和孩子的 37 互不影响。您再看看 `llvm-readelf` 打出来的那两行 `LOAD`，往前一页的 `0x10000` 放的是用户程序自己的代码。既然处理器都能从这里取到咱们写的指令，能不能顺便往这里写一个字节？

您要是记得第五站装程序的时候给代码段选的权限，当然知道这里不能写。可笔者还有个疑问，谁来拦住它？咱们写 `Space::write` 时确实查过页表里允不允许写，可要是用户程序自己执行一条写内存的指令，它哪有机会跑到咱们写的 C++ 函数里去呢？

这回咱们就在 QEMU 里试一试。笔者给 cppos 写了个专门试权限的用户程序 `fault`，您让它做一次本来不允许做的访问，看看第十二站的内核会怎么回答。

## 有个地方咱们得用两条汇编指令

如果您眼前还是 `cppos>`，请敲 `exit` 回到 Ubuntu 的提示符。咱们要改的是自己工程里给 RV64 用的汇编文件，接着还会用到前面写的 C++23 用户程序入口。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano kernel/device/rv64/cpu.hpp
```

笔者想试的头一个地址是零。您可能会想到在 C++ 里写个空指针，解引用读一下不就行了吗？咱们这里要观察的是 RV64 处理器执行读指令时页表会不会拦下它。可咱们要是解引用空指针取值，按 C++23 的规定就已经是未定义行为了。编译器也没有义务给咱们留下一条指定的读指令。您把指针指向的类型改成 `volatile`，也不能把原本无效的访问变成合法的 C++ 操作。<RefLink :id="1" preview="C++ 未定义行为及空指针解引用示例。" />

所以咱们让 C++ 只负责把一个整数传过去。请您在 `namespace rv64` 里面找到 `EnableInterrupt` 的声明，趁还没进入下面的 `namespace detail`，把咱们要调用的两个函数也声明一下：

```cpp
extern "C" void ProbeLoad(uintptr_t address);
extern "C" void ProbeStore(uintptr_t address);
```

接下来请您打开同一目录下的 `cpu.S`，在末尾 `WaitForInterrupt` 的 `ret` 后面添上下面两段。请保留原有的 `ret`，别让等待中断的函数顺着执行到了 `ProbeLoad` 里面。

```asm
.section .text.ProbeLoad,"ax"
.global ProbeLoad
ProbeLoad:
    ld zero, 0(a0)
    ret

.section .text.ProbeStore,"ax"
.global ProbeStore
ProbeStore:
    sb zero, 0(a0)
    ret
```

您看 `0(a0)`，括号里的 `a0` 放着咱们传进来的第一个参数，前面的零是偏移量。咱们要读哪里，得看调用者放进 `a0` 的是什么。您给了 `0x80200000`，`ld` 想读的就是 `0x80200000`，并不会因为前面的偏移是零就跑去读地址零。

咱们在 RV64 上用 `ld` 一回读八个字节，可目的寄存器偏偏写了个 `zero`。这是 `x0` 的另一个名字，您写什么进去都留不住。既然结果都不要了，处理器可不可以当作没这回事？RISC-V 在装载指令的说明里特地提到了 `x0`，该发生的异常和其他副作用都得保留。咱们正好想看异常，读出来的数倒是一点都不关心。<RefLink :id="2" preview="RISC-V 规定即使装载结果交给 x0，异常也必须照常产生。" />

底下的 `sb` 方向反过来了。您从 `zero` 读出来的总是零，而 `sb` 只打算把最低的一个字节写到 `a0` 指的地方。所以刚才咱们给 `ld` 写上 `zero`，丢掉的是读回来的数。换成了 `sb`，这个 `zero` 指定的却是咱们打算往内存里写的数。

您可能纳闷，明明是用户程序要用的函数，怎么笔者让您把汇编写进了 `kernel` 目录？您翻一下 `cmake/rv64.cmake`，给用户程序编的 `${kernel}_runtime` 也包含 `kernel/device/rv64/cpu.S`。咱们在 `fault.elf` 里面调用的是一起链接进去的用户代码，处理器执行这几条指令的时候还在用户态。您把源文件放到 `kernel` 目录里，可不会因此就多出读内核的权限来。

## 输入的参数究竟交给了谁

请您新建 `user/diagnostics/fault.cpp`。咱们用的地址都来自前面做页表时定下来的布局，您不用再把长长的十六进制数写进用户程序。

```cpp
#include "kernel/device/rv64/cpu.hpp"
#include "kernel/memory/page_config.h"
#include "user/runtime/runtime.hpp"

int Main(const char* args) {
    if (*args == 'k') {
        rv64::ProbeLoad(memory::kKernelText);
    } else if (*args == 't') {
        rv64::ProbeStore(memory::kImageBegin);
    } else {
        rv64::ProbeLoad(0);
    }
    Print("fault: unexpected access\n");
    return 1;
}
```

咱们上回写 Shell 的时候把命令名和参数分开了。您敲 `fault kernel`，拿去查目录的名字只有 `fault`，而 `Main` 拿到的是从 `k` 开始的那串字。这里的测试程序只比较首字母，后面的 `ernel` 它可没看。您如果什么参数都没带，`*args` 读到的是空串末尾的零，咱们就走到最后的 `else`。除了小写的 `k` 和 `t`，别的首字母也走这里。所以您想试写代码页的时候要看准 `text` 开头的那个小写 `t`，写成了大写又会去读地址零。

请您留意 `Main` 末尾的 `Print`。要是权限都设对了，咱们一次也不应该读到 `fault: unexpected access`。只有刚才的访存指令居然正常完成了，接下来的 `ret` 又把咱们送回了 `Main`，您才有机会读到这行字。它后面那个 `return 1` 用来告诉 Shell 自测失败了，您可别把它当成处理器报告的故障编号。

## 对照页表猜猜在哪一步停下

咱们从地址零看起。您翻到 `Space::walk` 的开头，最小能用的用户地址就是一页的大小。咱们建页表的时候就没给第一页做映射。等用户程序执行 `ld` 的时候，查表的已经是处理器了。它可不会再调用咱们写的 `Space::walk`，表里没有有效的映射，处理器当然也就读不到数据。

您在 `kernel/memory/page_config.h` 里找一下 `kKernelText`，`fault kernel` 想读的就是这里定下来的 `0x80200000`。要是这个地址也没有映射，咱们第四站从用户态回来的时候，处理器还用着用户进程的页表，怎么就能执行异常入口的指令了？您翻到 `Space::create`，`supervisor` 里确实有内核代码的表项，还带了读和执行的权限。偏偏咱们没有给它加 `kUser`，所以用户态依旧不许读。<RefLink :id="3" preview="Sv39 地址翻译会检查表项是否有效，以及 U、R、W、X 位是否允许当前操作。" />

那 `fault text` 要写的 `kImageBegin` 呢？您在同一个头文件里能找到它的值 `0x10000`，这回确实是用户自己的代码页了。不过咱们在 `map_segment` 里给可执行段选的是 `Access::kExecute`。等 `permissions` 把它换成页表项的标志，除了 `kUser` 和 `kExecute`，还有 `kLeaf` 带来的读权限，偏偏没有 `kWrite`。所以您能从这里取指令，却不能改掉里面的一个字节。

## 把编出来的程序翻回来看看

请您打开 `cmake/rv64.cmake`，在上回新添的 `user/diagnostics/check.cpp` 后面，写上这回的 `user/diagnostics/fault.cpp`。咱们要加的是用户程序 `foreach` 里面的一行，可别写进了内核源文件的清单里。保存好了就回到 Ubuntu 编译：

```bash
cd ~/cppos-lab/mine
cmake --build build-13 --target kernel
llvm-readelf -lW build-13/kernel-programs/fault.elf
llvm-objdump -d build-13/kernel-programs/fault.elf | grep -A1 -E '(ld|sb)[[:space:]]+zero,'
```

笔者这回读到的 `LOAD` 和反汇编里要找的两条指令如下。您用 LLVM 20，反汇编里偏移量的写法和左边的指令地址都可能不同。

```text
LOAD  0x001000 0x0000000000010000 0x0000000000010000 0x0000f2 0x0000f2 R E 0x1000
1007e: 00053003    ld zero, 0x0(a0)
10082: 8082        ret
10084: 00050023    sb zero, 0x0(a0)
10088: 8082        ret
```

请您把 `0x10084` 和 `0x10000` 稍微区分一下。前者是笔者编出来的 `sb` 指令所在的位置，后者是执行 `fault text` 时它想写的地址。它们恰好在同一页的范围里，咱们下一篇要打印的却是后者。您若在反汇编里找不到 `ProbeStore` 的函数名也不用慌，构建脚本给用户程序链接时加了 `-s`，咱们直接看指令就行了。

::: warning
现在请您确认是在 `cmake --build build-13 --target run` 启动的 cppos 里试。第十二站的内核遇到预料以外的用户异常会关机，内存里临时保存的文件也会随着这一回运行结束而消失。您要留着一段文字做比较，等咱们在第四篇改好退出代码再写进去。
:::

```bash
cmake --build build-13 --target run
```

等屏幕上有了 `cppos>`，您只敲一回 `fault`。笔者这里读到的是：

```text
cppos> fault
panic: unexpected user trap
```

咱们连第二条命令都还没机会敲，已经回到 Ubuntu 了。要是您看到的是 `unknown command or spawn failed`，可以用 `ls` 查查目录里有没有刚加的 `fault`，再回去核对用户程序的清单。如果您在链接时就遇到找不到 `ProbeLoad` 的错误，请核对 `cpu.S` 里的 `.global`、标签的大小写和头文件里的 `extern "C"`，改好了再重新构建 `kernel`。

可 `unexpected user trap` 到底是哪种意外呀？咱们连是读出错了还是写出错了都不知道。请您把刚才的程序留着，下一篇咱们[把处理器交给内核的原因和地址打印出来](./03-report.md)，再来试试带参数的两条命令。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="Undefined behavior" url="https://en.cppreference.com/w/cpp/language/ub.html" />
<ReferenceItem :id="2" author="RISC-V International" title="RV32I Base Integer Instruction Set: Load and Store Instructions" url="https://docs.riscv.org/reference/isa/v20250508/unpriv/rv32.html" />
<ReferenceItem :id="3" author="RISC-V International" title="Supervisor-Level ISA: Virtual Address Translation Process" url="https://docs.riscv.org/reference/isa/v20250508/priv/supervisor.html" />
</ReferenceCard>
