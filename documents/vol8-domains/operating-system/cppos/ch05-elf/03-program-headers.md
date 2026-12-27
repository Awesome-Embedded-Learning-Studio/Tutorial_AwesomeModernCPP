---
title: "程序头表说清每一段装到哪个虚拟地址"
description: "把节头表、程序头表和原始字节放在一起看，写出 ELF64 程序头与内核要用的装载计划。"
chapter: 5
order: 3
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 程序头表说清每一段装到哪个虚拟地址

咱们明明只在 `user.ld` 里写了两个 `PT_LOAD`，怎么[刚才的程序](./02-file-header.md)读出来 `count=3` 呢？您要是再查一遍节头表，笔者这里居然列出了七条记录。等咱们写装载器的时候，该循环几次才对？

## 三条记录里面找出两段来

请您在 Ubuntu 终端里回到手写工程。咱们给 `llvm-readelf` 传大写的 `-S` 看节头表，换成小写的 `-l` 再看程序头表。两回读的是同一个 `probe.elf`。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
llvm-readelf -S build-05/kernel-programs/probe.elf
llvm-readelf -l build-05/kernel-programs/probe.elf
```

笔者把平时写链接脚本时常遇到的几个节挑了出来，您留意后两行的 `Off`，怎么都是 `002004`？

```text
  [Nr] Name              Type            Address          Off    Size   ES Flg Lk Inf Al
  [ 1] .text             PROGBITS        0000000000010000 001000 00006e 00  AX  0   0  2
  [ 2] .data             PROGBITS        0000000000011000 002000 000004 00  WA  0   0  4
  [ 3] .bss              NOBITS          0000000000011004 002004 000004 00  WA  0   0  4
  [ 4] .comment          PROGBITS        0000000000000000 002004 000029 01  MS  0   0  1
```

咱们沿着 `.data` 找。`Address` 写的是程序运行时去读整数的地址 `0x11000`，而 `Off` 让咱们到文件偏移 `0x2000` 去找它的初值。请您用 `od` 跳过前面的 8192 字节，除了这个整数占的四个字节，再往后多读八个字节看看接下来的数是不是零。

```bash
od -Ax -tx1 -j 8192 -N 12 build-05/kernel-programs/probe.elf
```

```text
002000 28 00 00 00 4c 69 6e 6b 65 72 3a 20
00200c
```

咱们把前四个字节按小端读出来是 `0x28`，也就是写进 `g_seed` 的 40。接下来呢？笔者这里跟着的居然是 `Linker:` 和一个空格（`20`），那可是 `.comment` 里的文字！您再回去看 `.bss` 那行，它的类型是 `NOBITS`。咱们给 `g_result` 留了四个字节的内存，却不用在文件里存放对应的四个零。所以 `.comment` 才能从同一个偏移开始。

换到 `llvm-readelf -l` 的输出，咱们就知道内核怎么避开那几个字母了。请您一直读到下面列着节名的地方。

```text
Program Headers:
  Type           Offset   VirtAddr           PhysAddr           FileSiz  MemSiz   Flg Align
  LOAD           0x001000 0x0000000000010000 0x0000000000010000 0x00006e 0x00006e R E 0x1000
  LOAD           0x002000 0x0000000000011000 0x0000000000011000 0x000004 0x000008 RW  0x1000
  ATTRIBUTES     0x00202d 0x0000000000000000 0x0000000000000000 0x000063 0x000063 R   0x1

 Section to Segment mapping:
  Segment Sections...
   00     .text
   01     .data .bss
   02     .riscv.attributes
   None   .comment .shstrtab
```

您从下面的 `Section to Segment mapping` 往上对照。编号 00 的段里只有 `.text`，编号 01 的段却装下了 `.data` 和 `.bss` 两个节。编号 02 的程序头描述的是 RISC-V 属性。咱们要遍历的是三条程序头，真正要装进用户内存的只有标着 `LOAD` 的两段。

您从可写段的 `FileSiz` 读到 4，就知道咱们只能从文件取 4 字节。可 `MemSiz` 写了 8，多出来的那 4 字节呢？按 ELF 的规定，咱们得让它们在内存里读出来是零。您看，内核连 `.bss` 的名字都不用找就能给 `g_result` 置零了。<RefLink :id="1" preview="PT_LOAD 的两个长度与补零要求" />

咱们再找上一回那个入口 `0x10000`。它正好是第一段的起点，所以指令从文件的 `0x1000` 开始。假如您要找虚拟地址 `0x10002` 上的字节呢？咱们用 `0x10002 - 0x10000` 算出段内偏移 2。因为 2 小于这一段的 `FileSiz`，咱们就可以加上文件偏移 `0x1000`，到文件里的 `0x1002` 去读。要是您拿 `0x11004` 在第二段照这样算，偏移 4 恰好等于这一段的 `FileSiz`，已经不能去文件里取了。

::: warning 用户程序不能替内核挑物理页
您看程序头表里的 `PhysAddr` 恰巧跟 `VirtAddr` 一样。咱们拿后者当用户虚拟地址，真正存放数据的物理页得让 `Pages::take` 去分。要是照着文件里的 `0x11000` 当成物理地址直接写，就完全绕过咱们自己维护的页池了。
:::

## 读一条记录试试

咱们已经知道程序头表的起点和每条记录的长度。请您把上一回读到的两个十进制数传给 `od`，用 `-j` 跳过开头的 64 字节，用 `-N` 把读取的上限定在 56 字节。

```bash
od -Ax -tx1 -j 64 -N 56 build-05/kernel-programs/probe.elf
```

```text
000040 01 00 00 00 05 00 00 00 00 10 00 00 00 00 00 00
000050 00 00 01 00 00 00 00 00 00 00 01 00 00 00 00 00
000060 6e 00 00 00 00 00 00 00 6e 00 00 00 00 00 00 00
000070 00 10 00 00 00 00 00 00
000078
```

您把第一行前八个字节分成两组看，读出的类型 1 就是 `PT_LOAD`，紧挨着的权限 5 表示可读、可执行。刚才工具明明把 `Flg` 印在了快到末尾的地方，文件里它却排在了偏移前面。咱们排结构体还是得按 ELF64 文件里的次序来。请您接在 `kernel/process/elf.cpp` 最后那个 `}` 后面写，重新打开咱们刚才用过的匿名命名空间。

```cpp
namespace {
constexpr uint32_t kLoad        = 1;
constexpr uint32_t kDynamic     = 2;
constexpr uint32_t kInterpreter = 3;
constexpr uint32_t kExecute     = 1;
constexpr uint32_t kWrite       = 2;
constexpr uint32_t kRead        = 4;

struct ProgramHeader {
    uint32_t type;
    uint32_t flags;
    uint64_t offset;
    uint64_t address;
    uint64_t physical_address;
    uint64_t file_size;
    uint64_t memory_size;
    uint64_t alignment;
};

static_assert(sizeof(ProgramHeader) == 56 && offsetof(ProgramHeader, address) == 16 &&
              offsetof(ProgramHeader, alignment) == 48);
}
```

咱们从 `0x40` 往后数 16 个字节，`0x50` 开始放的就是虚拟地址。您再看 `0x70`，距离记录的开头正好 48 字节，放的是对齐要求 `0x1000`。第二条记录的起点在哪儿？咱们把表的起点 64 加上一条记录的大小 56 就得到了 120。请您把命令改成 `-j 120 -N 56`，看看文件长度和内存长度是不是刚才读到的 4 和 8。

## 页表代码到底需要哪些数

咱们检查完文件准备调用 `Space::map` 的时候，它用得着知道咱们怎么从程序头表里查出 `0x2000` 的吗？就复制数据这件事而言，笔者觉得只要告诉它从哪儿复制、复制多少字节就够了。所以咱们把检查过的结果单独存进一个叫 `Executable` 的结构体里。请您新建 `kernel/process/process_config.h`，给存放各段的数组定个容量，也把一会儿留给启动参数的字节数写进去。

```cpp
#pragma once

#include <stddef.h>

namespace process {
inline constexpr size_t kMaxSegments  = 8;
inline constexpr size_t kArgumentSize = 128;
}
```

请您回到 `kernel/process/elf.hpp`。咱们在原来的 `stdint.h` 后面加上刚写好的头文件，改完了文件开头的几行应该是这样：

```cpp
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "kernel/process/process_config.h"
```

下面的 `Image` 咱们还要用，您可别把它换掉了。请您找到结束 `Image` 定义的 `};`，咱们接在它后面写：

```cpp
struct Segment {
    uintptr_t address;
    size_t    memory_size;
    Image     bytes;
    bool      writable;
    bool      executable;
};

struct Executable {
    uintptr_t entry;
    Segment   segments[process::kMaxSegments];
    size_t    count;
};

[[nodiscard]] bool ParseElf(Image image, Executable& output);
```

咱们拿第二个 `LOAD` 填一次。用户要的是从 `0x11000` 开始的 8 字节内存，所以 `address` 填 `0x11000`，`memory_size` 填的是 8。内核到哪儿找初值呢？咱们从文件起点加上偏移，把算出的 `image.data + 0x2000` 交给 `bytes.data`，`bytes.size` 填的就只有 4 了。

这么一来咱们用同一个 `Image` 类型就能描述整份文件和其中的一小段。后者只借用了原来的字节，您在复制完以前不能把文件改掉或者释放了。

您还可以用[第二篇读文件头的小程序](./02-file-header.md)检查刚加的结构定义。咱们重新编译时也会检查 `elf.cpp` 里的断言，假如 `address` 的偏移不对，请您看看是不是把 `flags` 放到了末尾。

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ../lab/elf/header.cpp -o ../lab/elf/header
../lab/elf/header
```

咱们给 `segments` 留了八个位置，今天的文件只用得上两个。要是文件非说自己有九个要装载的段呢？[下一篇咱们来写 `ParseElf`](./04-validate.md)，等整张表都检查完了，咱们才把装载计划交出去。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="Xinuos" title="ELF Object File Format: Program Loading" url="https://gabi.xinuos.com/v42/elf/08-pheader.html" />
</ReferenceCard>
