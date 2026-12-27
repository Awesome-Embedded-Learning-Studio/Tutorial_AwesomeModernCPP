---
title: "在内核里用 C++23 查页表"
description: "在 RV64 内核里给两个 0x10000 不同的权限，读回字符串，销毁两棵树，并从反汇编找出实际查表的代码。"
chapter: 3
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

# 在内核里用 C++23 查页表

笔者想请您在内核的符号表里找一找 `Space::satp()`。咱们明明给它写了实现，[在 Linux 的测试里还拿它比较过两个根](./05-two-spaces.md)。可待会儿咱们让 QEMU 把内核跑完，串口上说只读页保护住了，笔者却连这个函数的名字都没找到。

咱们没告诉处理器根表在哪儿，谁拦下了这次写入呢？咱们回到第二站留下的 `KernelMain`，把同一个写请求交给两个不同的 `Space` 试试。

## 这次请两棵树都查 0x10000

请您在 WSL 的 Ubuntu 终端里回到手写工程。上回咱们把 `ReleasePage` 和 `OwnedPage` 写进了 `kernel/memory/space.cpp`，现在可以拿掉启动程序里的定义了。请您把 `boot/kernel.cpp` 整个换成下面的代码，别再保留旧的匿名命名空间。

```bash
export PATH="/usr/lib/llvm-20/bin:$PATH"
cd ~/cppos-lab/mine
nano boot/kernel.cpp
```

```cpp
#include "kernel/drivers/console.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "kernel/memory/space.hpp"

extern "C" void KernelMain() {
    {
        constexpr auto kAddress = memory::kImageBegin;
        constexpr char kMessage[] = "Sv39 ok";
        Space first;
        Space second;
        Require(first.create() && second.create(), "root tables");
        Require(first.map(kAddress, Access::kWrite) && second.map(kAddress, Access::kRead), "map");
        Require(first.write(kAddress, kMessage, sizeof(kMessage)), "write");
        char text[sizeof(kMessage)]{};
        Require(second.read(text, kAddress, 1) && text[0] == 0, "shared frame");
        Require(!second.write(kAddress, kMessage, sizeof(kMessage)), "read-only mapping");
        Require(first.string(text, kAddress, sizeof(text)), "read");
        Print(text);
        Print(": private frames, read-only page protected\n");
    }
    Require(Pages::self().available() == memory::kPageCount, "leaked tree");
    Print("page tables released\n");
    Shutdown();
}
```

请您别把 Linux 的 `test_ranges()` 里填的地址带过来。这里咱们重新借页，用的是 `kImageBegin`（`0x10000`）。`first` 给它可读可写的一页，`second` 给它只读的一页。您还记得[开头举的两个数组的例子](./01-page-number.md)吗？咱们两次查的都是根表第 0 项、中间表第 0 项和底层表第 16 项，下标完全一样的两个表项却放在不同的表里，连根表所在的页都换了。

咱们让 `first` 写入 `Sv39 ok`，连末尾的零一共 8 字节。如果两边用了同一个数据页，您从 `second` 读第一个字节就会拿到 `S`。笔者在 `Require` 里既要检查能不能读，还要看读出来的是不是零。然后咱们故意往只读页写同样的内容，期望 `second.write` 返回的是 `false`，所以前面有个 `!`。

为什么笔者不给 `Print` 传 `kMessage`？要是直接打印原来的字符串，哪怕咱们把页表查错了，您在串口上照样能看见 `Sv39 ok`。请您沿着 `text` 往回找，最后一次往这里写的是 `first.string`。要想看到后面的 `page tables released`，咱们得等[两个 `Space` 都析构完](./06-release.md)，页池里重新有了 256 页才能打出来。

## 在第一行里查一次错

请您沿用[给 Linux 测试配置的 `build-03`](./05-two-spaces.md)。如果您之前要手动给 `CPPOS_SBI` 指定固件，新建配置目录时也请在 `cmake -S` 那行加上当时用的 `-DCPPOS_SBI=...` 参数。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-03 -G Ninja -DCPPOS_RV64_CXX_HEADERS="$CPPOS_RV64_CXX_HEADERS"
cmake --build build-03 --target run
```

笔者在 Arch WSL2 上，用 Clang 和 LLD 23.1.7 构建了 C++23 内核，又用 QEMU 11.2.0 跑了一遍。您看 OpenSBI 1.8.1 的消息后面多了两行字：

```text
Sv39 ok: private frames, read-only page protected
page tables released
```

要是您看到 `panic: shared frame`，就能断定两个地址空间共用了一个数据页吗？原来的 `Require` 里还有个 `&&` 呀。咱们把带 `"shared frame"` 的一行临时换成两行，再跑一遍刚才的 `run` 目标。

```cpp
Require(second.read(text, kAddress, 1), "second read");
Require(text[0] == 0, "shared frame");
```

如果报的是 `second read`，请您看看 `permissions(Access::kRead)` 有没有带 `kUser` 和 `kRead`。如果报的还是 `shared frame`，说明咱们能读到字节但读出来的不是零。这时再去查两次 `map` 得到的页，看看 `take()` 里清零的代码是不是还在。查完请您恢复原来的写法。

要是看到了第一行，却在 `leaked tree` 停了下来，您想不想看看页池里还剩多少页？咱们就在最后的 `Require` 前临时加上两行：

```cpp
Decimal(Pages::self().available());
Print("\n");
```

请您再跑一次 `run`。如果剩下的正好是 246 页，您不妨算算 `256 - 246`。每棵树的根表和内核中间表占两页，用户这边的两张表加一个数据页又占了三页。少掉的十页刚好够两棵树用，请您看看检查是不是写进了里面的花括号。改好以后别忘了拿掉临时打印。

## 让自动测试也认识新输出

请您用 `nano test/boot.cmake` 打开第二站的启动测试，保留文件第一行和后面从 `math(EXPR limit ...)` 开始的部分，只改 `set(expected ...)` 里的预期输出。

```cmake
set(expected
    "Sv39 ok: private frames, read-only page protected"
    "page tables released")
```

```bash
cd ~/cppos-lab/mine
cmake --build build-03 --target check
tail -n 2 build-03/kernel.elf.serial.log build-03/kernel_ubsan.elf.serial.log
```

咱们跑 `check` 时，脚本每找到一句就只在余下的输出里找下一句，所以顺序颠倒了也过不去。脚本还会检查 `panic:` 和模拟器的退出情况。笔者这次的 CTest 记录里有下面几行：

```text
    Start 1: host.pages
1/4 Test #1: host.pages .......................   Passed    0.01 sec
    Start 2: host.space
2/4 Test #2: host.space .......................   Passed    0.01 sec
    Start 3: rv64.kernel
3/4 Test #3: rv64.kernel ......................   Passed    0.13 sec
    Start 4: rv64.kernel_ubsan
4/4 Test #4: rv64.kernel_ubsan ................   Passed    0.12 sec

100% tests passed out of 4
```

您用 Ubuntu 24.04 的工具跑，末尾的字样可能略有不同。笔者用 Clang 20.1.2 复测时看到的是 `100% tests passed, 0 tests failed out of 4`。咱们还要看看两份串口日志的末尾，普通内核和带检查的内核都应该打印刚才的两行字。

您要是只有三项，少了 `host.space`，请回去看[往测试循环里加 `space` 的地方](./05-two-spaces.md)。若只有内核的两项测试报找不到 `reused frame: zeroed`，那是启动脚本还在等上一站的输出。请您核对改的是不是手写工程里的 `test/boot.cmake`。

## 找找谁在检查写权限

现在请您在 `mine` 里执行下面两条命令。`llvm-nm` 给咱们看符号，`llvm-objdump` 则把内核里的机器指令翻成汇编。<RefLink :id="1" preview="llvm-objdump 的反汇编和 C++ 符号显示选项。" />

```bash
llvm-nm -nC build-03/kernel.elf
llvm-objdump -dC build-03/kernel.elf | less
```

笔者在符号表里找到了下面几行，既没找到单独的 `Space::satp()`，也没找到 `Space::check` 的名字。奇怪了，咱们明明在 `write` 开头就调用了 `check`，难道连检查也没做吗？

```text
00000000802002ba T Space::walk(unsigned long, bool) const
0000000080200410 T Space::map(unsigned long, Access, void const*, unsigned long)
00000000802004f0 T Space::read(void*, unsigned long, unsigned long) const
00000000802005fa T Space::write(unsigned long, void const*, unsigned long) const
0000000080200706 T Space::string(char*, unsigned long, unsigned long) const
```

请您在 `less` 里输入 `/Space::write` 并回车，往下找第一处调用 `Space::walk` 的位置。笔者截的是 Clang 23.1.7 用 `-O2` 编译出来的指令。您用别的版本，指令的地址和用到的寄存器都可能会变。

```text
8020066e: c50080e7      jalr    -0x3b0(ra) <Space::walk(unsigned long, bool) const>
80200672: d571          beqz    a0, 0x8020063e <Space::write(unsigned long, void const*, unsigned long) const+0x44>
80200674: 6108          ld      a0, 0x0(a0)
80200676: 895d          andi    a0, a0, 0x17
80200678: fd6512e3      bne     a0, s6, 0x8020063c <Space::write(unsigned long, void const*, unsigned long) const+0x42>
```

`walk` 返回的指针放在 `a0` 里。请您看 `beqz` 跳去的地方，要是 `a0` 里的值已经是零，咱们就直接走到了恢复寄存器、退出函数的那几条指令。只有拿到了表项的地址，`ld` 才会把表项的内容读回 `a0`。同一个寄存器里的数已经换了，可别再拿它当指针了。<RefLink :id="3" preview="RISC-V 整数调用约定中的参数和返回值寄存器。" />

您往前翻几行就能找到 `li s6, 0x17`。这个数正是[写 `check` 时咱们算过的权限](./04-copy.md)。`andi` 做的就是 `*entry & 0x17`，只读页少了 `0x04`，所以 `a0` 里留下的是 `0x13`。请您顺着 `bne` 的目标地址 `0x8020063c` 找回去，那里放的是 `li a0, 0x0`。因为 `0x13` 和 `s6` 里的 `0x17` 不相等，咱们跳到这里把返回值置成了零。这就是 `second.write` 返回的 `false`。原来这次编译把检查放进了 `write` 里面。

要是换成允许写的 `first` 呢？等整个范围都查过了，您还能在 `0x8020069c` 看到另一次 `walk`。咱们再往下找，`srli` 右移的是 `0xa` 位，`slli` 左移的是 `0xc` 位，接着才调用了 `Pages::resolve`。当初咱们写 `frame` 时去掉 10 位、补回 12 位的两次移位，在这里都找到了。

::: warning 返回 false 和处理器报告缺页是两件事
请您在 `less` 里按 `g` 回到开头，再输入 `/satp` 看看有没有写寄存器的指令，查完了按 `q` 退出。笔者在内核的反汇编里没找到这样的指令。咱们在启动代码里也没把两棵树中的任何一棵交给处理器。

刚才是咱们在主管态调用 C++ 函数，把 `0x10000` 当成了算下标的整数。只读页的权限不够，`write` 就返回了 `false`，用户程序压根没执行过往 `0x10000` 写数据的指令。等咱们把 Sv39 模式和根表页号写进了 `satp`，处理器才会按选中的页表翻译用户地址。到时候您要是在用户态往只读页写一个字节，处理器报告的就是存储缺页异常了，咱们得在内核里处理这个异常。<RefLink :id="2" preview="主管态地址翻译与保护寄存器 satp 的模式及根页号。" />
:::

现在您要是想让处理器自己从 `0x10000` 取指令，还有个现成的问题。咱们给 `first` 的是可读可写页，给 `second` 的是只读页，连一张能执行的用户页也没有。[下一站咱们往可执行的页里放两条指令](../ch04-user-trap/index.md)，把根表的页号交给处理器，看看用户程序是怎么把 42 带回内核的。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="LLVM" title="llvm-objdump · LLVM’s object file dumper" url="https://llvm.org/docs/CommandGuide/llvm-objdump.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA · Supervisor Address Translation and Protection Register" url="https://docs.riscv.org/reference/isa/v20240411/priv/supervisor.html" />
  <ReferenceItem :id="3" author="RISC-V International" title="Procedure Calling Convention · Integer Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
</ReferenceCard>
