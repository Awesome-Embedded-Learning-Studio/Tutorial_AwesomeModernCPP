---
title: "让内核自己报数，free pages: 256"
description: "在 RV64 内核里借还两次页，检查串口输出，并从符号表和反汇编里找出页池占用的内存和重新分配时的清零循环。"
chapter: 2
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

# 让内核自己报数，free pages: 256

[上回咱们在 Linux 里一口气借完了 256 页](./06-host-tests.md)。这回笔者只打算让内核往一页里写个 1。等咱们把页还掉再借回来，那个 1 还在吗？除了看串口上报出来的页数，笔者还想请您到内核文件里找找，咱们把页池放在哪儿了。

可是咱们在[第一站给内核写的 `Print`](../ch01-boot/07-console.md) 只会打印字符串。您当然可以写 `Print("256");`，可就算少还了一页，它也打 256 啊！

## 怎么用 Put 打一个整数

请您回到手写工程，打开第一站的控制台头文件。咱们在 `#pragma once` 下面加一行 `#include <stdint.h>`，在 `Print` 后面添上 `Decimal` 的声明。改完的 `kernel/drivers/console.hpp` 是这样的：

```bash
cd ~/cppos-lab/mine
nano kernel/drivers/console.hpp
```

```cpp
#pragma once

#include <stdint.h>

void Put(char byte);
void Print(const char* text);
void Decimal(uint64_t number);
void Require(bool condition, const char* message);
[[noreturn]] void Shutdown();
```

您拿 256 除以 10 得到的余数是 6，咱们用 `'0' + 6` 就得到了字符 `'6'` 的编码。可要是咱们每次都把余数直接打出去，您看到的就是 652 了。笔者想把 6 留到最后，干脆等同一个函数把 25 打完了再去调 `Put`。

请您用 `nano kernel/drivers/console.cpp` 打开实现文件，在头一行包含 `console.hpp` 的地方下面添上 `#include <stdint.h>`。咱们把下面这个函数放在 `Print` 和 `Require` 的定义之间。

```cpp
void Decimal(uint64_t number) {
    if (number >= 10) {
        Decimal(number / 10);
    }
    Put(static_cast<char>('0' + (number % 10)));
}
```

您看 `Decimal(256)` 还没来得及打出 6 就调用了 `Decimal(25)`，而 `Decimal(25)` 又调用了 `Decimal(2)`。到了 2，咱们进不去 `if`，直接就把字符 `2` 打了出来。等咱们回到处理 25 的那一层，刚才留下的 5 才能打出来，再返回就轮到 `6` 了。您也可以代入 0 试试，因为咱们把 `Put` 写在 `if` 外面，所以它还会打出一个 `0`。

## 为什么要写两对花括号

请您打开 `nano boot/kernel.cpp`。第五篇咱们已经在上半截写好了 `OwnedPage`，您把开头的头文件和匿名命名空间都留着，只把原来的 `KernelMain` 整个换成下面这个函数。

```cpp
extern "C" void KernelMain() {
    auto& pool = Pages::self();
    {
        OwnedPage page(pool.take());
        Require(page != nullptr, "allocation");
        page->words.front() = 1;
    }
    {
        OwnedPage reused(pool.take());
        Require(reused != nullptr && reused->words.front() == 0, "stale bytes");
    }
    Require(pool.available() == memory::kPageCount, "leaked frame");
    Print("reused frame: zeroed\nfree pages: ");
    Decimal(pool.available());
    Print("\n");
    Shutdown();
}
```

请您拿手遮住第二对花括号往下的部分。第一回咱们借了第 0 页，检查借到了才写 1。等咱们走过右花括号，`page` 的析构函数就会调用删除器把第 0 页还给 `pool`。现在您把手拿开，咱们第二回调用 `take` 还是从 0 开始找。刚还回去的第 0 页中间没人借过，所以咱们又会拿到它。

这回咱们把两个检查用 `&&` 连在一起。假如咱们第二回没借到页，左边的 `reused != nullptr` 就不成立了，右边的表达式也就不会求值。您不用担心程序会拿着空指针去找 `words`。等出了第二对花括号，`reused` 也还掉了，笔者这才问 `available()`。<RefLink :id="1" preview="C++23 内建逻辑与运算符的短路求值。" />

::: warning 看到零还要看借到的是哪一页
假如您把两对花括号合成一对，第 0 页就还在 `page` 的手里，咱们第二次会借到第 1 页。哪怕您漏写了清零的代码，咱们也能在第 1 页读到开机时写进去的零。等两个对象都正常还了页，您看到的输出仍可能全对。眼下咱们靠的是 `take` 每回都从头找空页，所以[前面专门比较两次地址的实验](./04-reuse.md)请您也留着。
:::

## 在 QEMU 里跑一回

咱们用上一篇新建的 `build-02`。要是您在 Ubuntu 24.04 上新开了终端，别忘了按上一篇的办法用 `export PATH="/usr/lib/llvm-20/bin:$PATH"` 选回 LLVM 20。用其他版本的朋友仍旧选自己验证过的工具。笔者把头文件位置也写全了。要是第一站您用 `CPPOS_SBI` 手动指定过 OpenSBI 固件，这回换了构建目录，配置的时候还得带上原来的 `-DCPPOS_SBI=...`，填您自己的固件绝对路径。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-02 -G Ninja -DCPPOS_RV64_CXX_HEADERS="$CPPOS_RV64_CXX_HEADERS"
cmake --build build-02 --target run
```

等 OpenSBI 的启动消息打完，笔者在串口末尾读到了下面两行，接着就回到了终端。

```text
reused frame: zeroed
free pages: 256
```

如果您还看到 `cppos: supervisor online`，请核对刚才改的是 `mine/boot/kernel.cpp`，运行的也确实是 `build-02`。要是串口打出了 `panic: stale bytes`，咱们可得多看一眼第二个 `Require`。究竟是咱们根本没借到页，还是借到了却读出了非零的数？您可以把这一句临时换成下面两句，咱们再运行 `cmake --build build-02 --target run`。

```cpp
Require(reused != nullptr, "second allocation");
Require(reused->words.front() == 0, "stale bytes");
```

如果您看到 `second allocation`，咱们去看 `take` 是怎么找空页的。如果您看到的仍是 `stale bytes`，咱们就打开 `kernel/memory/pages.cpp`，看看 `Pages::take()` 里的 `page.words.fill(0);` 有没有写在 `return &page;` 的前面。查完再把两句换回原来的一句。要是串口报了 `panic: leaked frame`，请您找到第二个右花括号，看看查页数的时候 `reused` 是不是还在。

## 让第一站的脚本认得这两行字

如果您现在就让第一站的脚本检查日志，它要找的还是 `cppos: supervisor online`。请您用 `nano test/boot.cmake` 打开文件，只把开头的 `set(expected ...)` 那几行换成下面这段，保留第一行 `cmake_minimum_required` 和后面从 `math(EXPR limit ...)` 起的所有检查。

```cmake
set(expected
    "reused frame: zeroed"
    "free pages: 256")
```

咱们让脚本找到头一句以后，接着在剩余的输出里找第二句。要是日志里出现了 `panic:`，哪怕您两句话都找到了，脚本也会把这回的启动判成失败。现在咱们把 Linux 上的页池测试也带上，看看三项检查的结果。

```bash
cd ~/cppos-lab/mine
cmake --build build-02 --target check
```

笔者这次的 CTest 输出摘录如下：

```text
    Start 1: host.pages
1/3 Test #1: host.pages .......................   Passed    0.01 sec
    Start 2: rv64.kernel
2/3 Test #2: rv64.kernel ......................   Passed    0.05 sec
    Start 3: rv64.kernel_ubsan
3/3 Test #3: rv64.kernel_ubsan ................   Passed    0.05 sec

100% tests passed out of 3
```

咱们在后两项里分别启动了普通内核和加了未定义行为检查的内核。后者一旦查出了问题，就会执行第一站讲过的陷阱指令来中断正常执行，您不会看到 Linux 上的 ASan 报告。要单独看哪一份镜像打了什么，您可以让 `tail` 列出两份串口日志的最后两行。

```bash
tail -n 2 build-02/kernel.elf.serial.log build-02/kernel_ubsan.elf.serial.log
```

## 算一算，怎么多出来一页

第三篇咱们把 `g_pages` 写在了函数里，还说它不会占那 64 KiB 的内核栈。现在有了 ELF，笔者得把这个变量找出来了。请您在 `mine` 里执行下面的命令。`-C` 让工具把 C++ 名字还原成便于阅读的形式，加上 `-S` 就能多看一栏符号的大小。<RefLink :id="2" preview="llvm-nm 的符号大小、排序和 C++ 名称显示选项。" />

```bash
llvm-nm -nSC build-02/kernel.elf
```

咱们往下翻到末尾，笔者这里是：

```text
0000000080400000 0000000000101000 b Pages::self()::g_pages
0000000080400000 0000000000000000 B bss_begin
0000000080400000 0000000000000000 A kKernelData
0000000080501000 0000000000000000 B bss_end
0000000080511000 0000000000000000 B stack_top
```

您看 `g_pages` 从 `0x80400000` 开始，跟 `bss_begin` 的地址一模一样。它的大小是 `0x101000`。可咱们算过，256 页乘以 `0x1000` 得到的是 `0x100000`，怎么多出来了整整 `0x1000`？

您回头看看 `Pages` 的定义，咱们在页数组后面还放了一排 `bool` 和一个 `size_t`。笔者这回编出来的 RV64 内核里，256 个标记占了 `0x100` 字节，计数也占了 8 个字节。因为里面有按 4096 字节对齐的 `Page`，整个 `Pages` 的大小还要给下一个同类对象留好对齐的位置。咱们从 `0x100108` 往上凑，就到了 `0x101000`。多出来的地方装了管理用的成员和填充，您可别把它也借出去了。

咱们再用 `stack_top` 减去 `bss_end`，得到的仍然是 `0x10000`。栈还是原来的 64 KiB，长大的是 `.bss`。您要是还记得[第一站那个清零循环](../ch01-boot/05-zero-bss.md)，这回它进 `KernelMain` 前可有活儿干了。不过开机的循环只跑一回，第二次借页时又是谁在写零呢？

## 在 take 里面再找一次 sd

请您用下面的命令看反汇编。等 `less` 显示出了第一屏，咱们输入 `/Pages::take()` 再按回车搜索。要回到终端里的命令提示符，您按 `q` 就可以了。

```bash
llvm-objdump -dC build-02/kernel.elf | less
```

笔者在调用 `SetAccessible` 之后看见了这几行。您要是换了编译器版本，指令地址和寄存器都可能不同。

```text
8020009c: 8522         	mv	a0, s0
8020009e: 6585         	lui	a1, 0x1
802000a0: 95a2         	add	a1, a1, s0
802000a2: 0004b023     	sd	zero, 0x0(s1)
802000a6: 04a1         	addi	s1, s1, 0x8
802000a8: feb49de3     	bne	s1, a1, 0x802000a2 <Pages::take()+0x5e>
```

这里 `s0` 里是刚找到的页首地址，咱们用 `lui` 把 1 放到高出 12 位的位置，就得到了 `0x1000`。再加上页首地址，`a1` 里放的就是这一页结束后的第一个地址。

您看 `sd zero` 又回来了。`s1` 起初指向这一页的开头，写完 8 个字节就靠 `addi` 往后走同样的距离。只要寄存器 `s1` 和 `a1` 里的数还不相等，`bne` 就让咱们跳回 `0x802000a2` 继续写。等走完了 `0x1000` 个字节，咱们也就写完了 `4096 ÷ 8 = 512` 个数。

所以这回笔者在 `take` 里没找到调用 `memset` 的指令。第四篇准备了这个函数，可 Clang 23.1.7 在这次 `-O2` 构建里直接给咱们生成了循环。您要是换个版本见到了函数调用，就顺着那个调用去看它的实现。

现在咱们能从内核里拿出一页，里面刚好有 512 个放 64 位整数的位置。[下一站咱们把其中一页用来放页表](../ch03-sv39/index.md)，看看处理器拿到一个地址，怎么知道该找这 512 项里的哪一项。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="cppreference" title="Logical operators" url="https://en.cppreference.com/w/cpp/language/operator_logical.html" />
  <ReferenceItem :id="2" author="LLVM" title="llvm-nm: list LLVM bitcode and object file symbol table" url="https://llvm.org/docs/CommandGuide/llvm-nm.html" />
</ReferenceCard>
