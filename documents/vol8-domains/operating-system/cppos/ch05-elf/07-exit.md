---
title: "第一个真正的用户程序跑完，退出值 42 交还内核"
description: "从用户 ELF 的入口跟到 ecall，区分入口地址、退出编号和返回值，再验证用户程序改动后内核确实带上了新文件。"
chapter: 5
order: 7
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 第一个真正的用户程序跑完，退出值 42 交还内核

咱们[上回刚给 `a0` 填了 `0x7fff80`](./06-stack-argument.md)，怎么等程序一退出，内核就得从同一个寄存器里读到 42 了？您打开 `boot/user.cpp` 看一下，咱们在 `UserStart` 里从头到尾只写了一句 `Exit(Main(args));`，连寄存器的名字都没出现过。

## 从入口到退出，a0 改了几次

请您在 WSL2 的 Ubuntu 终端里看用户程序的反汇编，别拿外面的 `kernel.elf` 去找 `UserStart`。咱们把整个用户文件放进了内核的只读数据区，要看里面的指令还得把 `probe.elf` 单独交给 `llvm-objdump`。

```bash
cd ~/cppos-lab/mine
llvm-readelf -h build-05/kernel-programs/probe.elf
llvm-objdump -d build-05/kernel-programs/probe.elf
```

咱们第一篇给用户程序的链接选项里加了 `-s`，所以笔者看到的是 `.text` 和节内的偏移。请您按自己文件头里的入口去找。笔者在入口处读到了下面的指令：

```text
0000000000010000 <.text>:
   10000: 1141         addi sp, sp, -0x10
   10002: e406         sd ra, 0x8(sp)
   10004: 00000097     auipc ra, 0x0
   10008: 034080e7     jalr 0x34(ra) <.text+0x38>
   1000c: 00000097     auipc ra, 0x0
   10010: 008080e7     jalr 0x8(ra) <.text+0x14>
```

您看，头一条指令果然把 `sp` 减了 16，第二条用 `sd` 把 `ra` 的八个字节存到了新的栈上。接着咱们拿 `auipc` 所在的地址 `0x10004` 加上 `jalr` 给的 `0x34`，正好就到了 `0x10038`。一路找过来连一条改写 `a0` 的指令也没有，所以咱们放进去的参数地址还在。

等 `Main` 返回到了 `0x1000c`，您再算一遍就会发现下一次调用的目标是 `0x10014`。奇怪的是中间也没有给 `Exit` 传参的指令。按咱们用的调用约定，`Main` 返回的整数就放在 `a0` 里，而 `Exit` 恰好也从 `a0` 取它的第一个参数。<RefLink :id="1" preview="a0 既可以传入参数也可以返回整数" />

怎么知道跳到 `0x10038` 就进了 `Main`？请您翻到这里，咱们写在 `if` 里的头一个条件是 `g_result != 0`，所以应该能找到一次对 `0x11004` 的读取。

```text
   10038: 85aa         mv a1, a0
   1003a: 00001617     auipc a2, 0x1
   1003e: fca62683     lw a3, -0x36(a2)
   10042: 4505         li a0, 0x1
   10044: c291         beqz a3, 0x10048 <.text+0x48>
   10046: 8082         ret
```

咱们从 `auipc` 所在的地址 `0x1003a` 加上 `0x1000`，再减去 `lw` 给的 `0x36`，您算出来是不是正好 `0x11004`？这里的 `lw` 取四个字节放进 `a3`。笔者觉得紧跟着的 `li` 很有意思，咱们明明还没比完，怎么就把返回值 1 写进 `a0` 了？您看下一行，假如咱们没把 `.bss` 清干净，`a3` 里的数不为零，处理器顺着往下就执行了 `ret`。只有读到了零，`beqz` 才会让咱们跳到 `0x10048` 接着检查参数。

```text
   10048: 0005c683     lbu a3, 0x0(a1)
   1004c: 03200713     li a4, 0x32
   10050: fee69be3     bne a3, a4, 0x10046 <.text+0x46>
   10054: 0015c583     lbu a1, 0x1(a1)
   10058: f5fd         bnez a1, 0x10046 <.text+0x46>
```

可 `a0` 里都已经放了 1，咱们到哪里去找参数地址？您往回看 `Main` 头一条 `mv a1, a0`，它早就把地址留在 `a1` 里了。两条 `lbu` 分别读出字符串开头的两个字节，正好可以拿上一回咱们读到的 `32 00` 来核对。要是读出的头一个字节跟 `0x32` 不相等，或者后面跟的不是零，咱们又会回到 `0x10046` 执行 `ret`。

```text
   1005a: 00001517     auipc a0, 0x1
   1005e: fa652503     lw a0, -0x5a(a0)
   10062: 0509         addi a0, a0, 0x2
   10064: fca62523     sw a0, -0x36(a2)
   10068: fca62503     lw a0, -0x36(a2)
   1006c: 8082         ret
```

您把 `0x1005a + 0x1000 - 0x5a` 算一下，咱们又找到 `0x11000` 上的 `g_seed` 了！这里的 `lw` 读出了 40。一路走到 `0x10062` 的时候，咱们已经知道第一个字符只能是 `'2'`，所以笔者这里编译出来直接加了 2。再看 `sw` 和紧挨着的 `lw`，用的还是刚才访问 `g_result` 的地址。咱们把 42 写回了装载时补零的位置，返回前又从那里把它读进了 `a0`。

您再往回找 `0x10014` 开始的退出函数。笔者把中间传参的几行也摘了出来，免得咱们看到 `mv a7, a3` 的时候不知道这个 1 是从哪里来的。

```text
   1001a: 842a         mv s0, a0
   1001c: 4685         li a3, 0x1
   1001e: 8522         mv a0, s0
   10020: 4581         li a1, 0x0
   10022: 4601         li a2, 0x0
   10024: 00000097     auipc ra, 0x0
   10028: 00a080e7     jalr 0xa(ra) <.text+0x2e>
   1002c: bfc5         j 0x1001c <.text+0x1c>
```

咱们在 `Exit` 里把 42 暂存在了 `s0`，调用 `EnvironmentCall` 的时候又把它放回 `a0`。而退出请求的编号 1 是第四个参数，所以您在这里看到的是 `a3`。跳到 `0x1002e` 才轮到咱们第一篇读过的汇编。

```text
   1002e: 88b6         mv a7, a3
   10030: 4801         li a6, 0x0
   10032: 00000073     ecall
   10036: 8082         ret
```

您看 `ecall` 前面，退出编号已经从 `a3` 搬到了 `a7`，而 `a0` 里仍是 42。咱们这次遇到退出请求就结束了，所以执行不到下面的 `ret`。等下一站咱们想让系统调用返回时，才用得上这里的 `ret`。

## 内核怎么知道用户真的来退出了

您打开 `kernel/device/rv64/trap.hpp`，在 `#include <stdint.h>` 的下一行补上 `#include "kernel/abi/syscall.hpp"`，再把原来的 `struct Arguments` 整段换成下面这样。只改最后一个成员的类型，下面检查寄存器偏移的 `static_assert` 全留着。

```cpp
struct Arguments {
    uintptr_t first;
    uintptr_t second;
    uintptr_t third;
    uintptr_t reserved[4];
    Call      call;
};
```

咱们给 `Call` 选的底层类型就是 `uintptr_t`。原来的 `trap.S` 仍把 `a7` 存在第 17 号位置，C++ 里可以直接拿 `context.args.call` 跟 `Call::kExit` 比了。可您要是只看这个 1，怎么知道程序执行到了 `ecall`？假如用户程序是读错了地址才回来的，哪怕 `a7` 里碰巧放的就是 1，咱们也不能算它正常退出。所以还得查处理器给的 `scause`，从用户态发出的环境调用对应异常号 8。<RefLink :id="2" preview="主管态从 scause 区分用户环境调用和访存异常" />

请您把第一篇暂时报大小的 `boot/kernel.cpp` 整份换掉。下面的两段代码连起来写，中间咱们停在 `RunUser` 返回的地方看一眼。

```cpp
#include <stdint.h>

#include "kernel/abi/syscall.hpp"
#include "kernel/device/rv64/cpu.hpp"
#include "kernel/device/rv64/trap.hpp"
#include "kernel/drivers/console.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "kernel/memory/space.hpp"
#include "kernel/process/load.hpp"
#include "kernel/process/program.hpp"

extern "C" const Program kPrograms[];

namespace {
void run_image() {
    Space   space;
    Context context{};
    Require(LoadUser(space, context, kPrograms[0].image, "2"), "ELF load");
    Require(context.args.first == context.sp, "stack argument");
    const auto          kTrap     = RunUser(&context, space.satp());
```

您再看一眼上一站的 `RunUser`。咱们把文件头里的 `0x10000` 填进了 `context.pc`，汇编从这里取出的地址就写进了 `sepc`。等 `satp` 换成了新页表对应的值，处理器执行了 `sfence.vma` 和 `fence.i`，咱们才装入用户寄存器并执行 `sret`。这样处理器就从刚才反汇编的 `0x10000` 开始取指了。至于地址是从哪个文件里读出来的，咱们压根不用告诉 `RunUser`。

等咱们从 `ecall` 回到 `from_user`，`user_registers sd` 就把用户寄存器存回了 `context`。您看末尾还有一句 `csrr a0, scause`，这不又把 42 给改掉了吗？幸好前面已经存过了。咱们从 `RunUser` 返回的 `kTrap` 里读陷入原因和附加信息，而用户退出时的 42 得去 `context.args.first` 里找。请您接着往下写。

```cpp
    constexpr uintptr_t kExpected = 42;
    Require(kTrap.cause == rv64::kUserEcall && context.args.call == Call::kExit &&
                context.args.first == kExpected,
            "ELF entry");
    Print("ELF: .data + .bss + stack argument verified\nELF entry: ");
    Decimal(context.args.first);
    Print("\n");
}
}

extern "C" void KernelMain() {
    run_image();
    Require(Pages::self().available() == memory::kPageCount, "leaked tree");
    Print("user image released\n");
    Shutdown();
}
```

您注意 `run_image` 的右大括号。等咱们回到 `KernelMain`，局部的 `Space` 已经把页表和用户页还给页池了。咱们把 `available()` 的检查放在外面，理应能数回原来的 256 页。假如您把检查写在 `run_image` 的末尾，局部的 `Space` 还没析构，检查就会报 `leaked tree` 了。

## 让 QEMU 启动内核

请您把 `test/boot.cmake` 开头原来的 `set(expected ...)` 整段换掉。沿用第四站的检查代码，只换要按顺序找到的文字。

```cmake
set(expected
    "ELF: .data + .bss + stack argument verified"
    "ELF entry: 42"
    "user image released")
```

咱们在同一个终端里用 `run` 启动普通内核。等虚拟机关机回到了 Bash，您再用 `check` 把本机测试和两次虚拟机启动一起跑完。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-05 -G Ninja
cmake --build build-05 --target run
cmake --build build-05 --target check
```

笔者在 OpenSBI 的输出后面读到了：

```text
ELF: .data + .bss + stack argument verified
ELF entry: 42
user image released
```

笔者这里的 `ELF entry: 42` 很容易让人误会。您要是以为 `Decimal` 把入口地址换成了十进制，拿开头的 `0x10000` 换算一下就知道了，咱们应该看到的是 65536 才对。可传给 `Decimal` 的明明是 `context.args.first`，所以这里打印的是用户程序退出时交给内核的 42。连最上面那句英文也是内核打印的，咱们的用户程序只用一次 `ecall` 带回了一个整数。

您再看 `check` 列出来的名字，除了 `host.pages`、`host.space` 和刚加的 `host.elf`，咱们还要看 `rv64.kernel`、`rv64.kernel_ubsan` 两次启动。后一次的内核和用户程序都加了未定义行为检查。笔者的结果如下：

```text
100% tests passed out of 5
```

要是您看到 `panic: ELF load`，咱们还没进 `RunUser`，请您拿[检查文件的 `parse`](./04-validate.md) 和[检查启动参数的 `stack`](./06-stack-argument.md) 各试一回。修好了装载的问题，咱们再跑一遍 `run`。到了 `panic: ELF entry`，咱们已经从 `RunUser` 回来了。可刚才的 `Require` 一口气比了三个数，您从这里看得出来哪个数不对吗？

## 只改用户程序，内核真的会带上新文件吗

哪怕您刚才五项测试都通过了，笔者也想请您把 `Require` 比较的几个数打出来。咱们待会儿只改用户程序里的一个数，正好拿前后两次的输出比一比。请您暂时留着 `g_seed` 的初值 40，在 `boot/kernel.cpp` 里找到调用 `RunUser` 的那一行。咱们紧接着它，在 `kExpected` 的定义前面加上这六行：

```cpp
    Decimal(kTrap.cause);
    Print(" ");
    Decimal(static_cast<uintptr_t>(context.args.call));
    Print(" ");
    Decimal(context.args.first);
    Print("\n");
```

请您保存以后回到终端，咱们用原来的用户程序跑一回：

```bash
cmake --build build-05 --target run
```

笔者在原来的三行输出上面又看见了一行 `8 1 42`。这里的 8 是处理器报给内核的异常号，1 是咱们给退出请求定的编号，最后的 42 才是 `Main` 算出来的值。

要是您这里还在报 `panic: ELF entry`，咱们就从左往右查。您读到的头一个数不是 8，咱们就回到[上站的陷入入口](../ch04-user-trap/06-ecall.md)查 `scause` 和 `sepc`。读到了 8 而第二个数不是 1，您就沿着 `Exit` 往下找，看 `ecall` 前的 `a7` 里放了什么。

要是您读到了 `8 1 1` 呢？咱们回头看 `Main` 里提前返回的条件，核对 `g_result` 的初值和参数里的两个字节。请您修好以后再跑上面的命令，等看见 `8 1 42` 和原来的三行输出，咱们再动用户程序。

请您在 `user/diagnostics/probe.cpp` 里把 `g_seed` 的初值从 40 改成 41。内核里要求的 42 不变，咱们也别手动改 `images.S`。这次请您把终端往上翻一点，看看启动 QEMU 之前都重新编译了什么。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-05 --target run
```

笔者从这次的构建输出里摘了前五行：

```text
[1/6] Building CXX object CMakeFiles/kernel_app_probe.dir/user/diagnostics/probe.cpp.o
[2/6] Linking CXX executable kernel-programs/probe.elf
[3/6] Generating kernel-programs/images.S
[4/6] Building ASM object CMakeFiles/kernel.dir/kernel-programs/images.S.o
[5/6] Linking CXX executable kernel.elf
```

咱们改了 `probe.cpp`，自然得重新编译它并链接出新的 `probe.elf`。可是您打开 `build-05/kernel-programs/images.S` 看看，`data_probe` 后面的 `.incbin` 指向的还是原来的文件名呀，怎么连汇编都要重来一遍？

因为咱们让汇编器读的是文件内容。汇编 `images.S` 的时候，汇编器已经把 `probe.elf` 的字节放进了 `images.S.o`，链接内核时用的就是目标文件里的副本。哪怕您把磁盘上的 `probe.elf` 换掉了，旧的目标文件里存的还是 40。咱们启动 QEMU 时交给它的又只有 `kernel.elf`，内核哪儿知道您在 Ubuntu 里把另一个文件改了呀？<RefLink :id="3" preview=".incbin 在汇编时把文件内容原样放到当前位置" />

请您回到 `cmake/rv64.cmake`。咱们往下找 `add_custom_command`，看哪一处的 `OUTPUT` 写的是 `images.S`。咱们在 `DEPENDS` 里除了写 `images.in`，还通过 `${programs}` 列出了用户程序的目标名。所以重新链接了 `probe.elf`，构建工具就会重新执行咱们写的复制命令，把 `images.in` 的内容写进 `images.S`。您看第四行又汇编出了 `images.S.o`，这回链接进内核的才是新内容。<RefLink :id="4" preview="DEPENDS 指定可执行目标时还会建立文件级依赖" />

咱们再往下看这回的串口输出：

```text
8 1 43
panic: ELF entry
```

这次咱们收到了正确的陷入原因和退出编号，只是结果变成了 43。要是您还看到 42，咱们就单独看看用户文件的数据段。

```bash
llvm-objdump -s -j .data build-05/kernel-programs/probe.elf
```

您把 41 换成十六进制就得到了 `0x29`，所以开头四个字节应该是 `29 00 00 00`。如果这里已经是新的初值了，而内核还打印旧结果，请您检查生成 `images.S` 的命令。补上 `DEPENDS` 里漏掉的 `${programs}` 以后，咱们重新配置并构建一次。

::: warning 试完请恢复工程
请您把 `g_seed` 改回 40，去掉刚才临时加的六行打印，保留原来的 `Require`。咱们再跑一遍下面的命令，等五项测试都通过了再往下写。
:::

```bash
cmake --build build-05 --target check
```

现在咱们的程序一请求内核帮忙就退出了。要是咱们只想请内核打几个字，打完了还想接着运行呢？到了[第六站写系统调用](../ch06-syscalls/index.md)，咱们就得让处理器从 `ecall` 的下一条指令继续跑了。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="RISC-V International" title="Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA: Supervisor Cause Register" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="3" author="GNU Binutils" title="Using as: .incbin" url="https://sourceware.org/binutils/docs/as/Incbin.html" />
  <ReferenceItem :id="4" author="Kitware" title="CMake: add_custom_command" url="https://cmake.org/cmake/help/latest/command/add_custom_command.html" />
</ReferenceCard>
