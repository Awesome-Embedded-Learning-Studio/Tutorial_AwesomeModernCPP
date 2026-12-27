---
title: "打开 ELF 文件，从文件头读起"
description: "用 od 和 llvm-readelf 对照同一份用户 ELF，在 C++23 里按字节复制文件头，读出入口和程序头表的位置。"
chapter: 5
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

# 打开 ELF 文件，从文件头读起

咱们[刚才让内核报出了用户文件的大小](./01-two-images.md)，笔者这里一共是 8840 字节。可您瞧，`llvm-readelf` 给的入口明明是 `0x10000`，换成了十进制就是 65536。文件哪有这么大呀？

## 从文件的第零个字节读起

请您打开 WSL2 里的 Ubuntu 终端。咱们直接读文件就用不着启动 QEMU 了。`od` 能按您指定的格式显示文件里的字节。下面用 `-Ax` 把左边的位置写成十六进制，右边的数据用 `-tx1` 每次显示一个字节。加上 `-N 64` 就只看开头的 64 字节。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
od -Ax -tx1 -N 64 build-05/kernel-programs/probe.elf
llvm-readelf -h build-05/kernel-programs/probe.elf
```

笔者用 `od` 读到了下面的字节。您看末尾的 `000040`，它标的是咱们读完的位置，所以右边已经没有数据了。

```text
000000 7f 45 4c 46 02 01 01 00 00 00 00 00 00 00 00 00
000010 02 00 f3 00 01 00 00 00 00 00 01 00 00 00 00 00
000020 40 00 00 00 00 00 00 00 c8 20 00 00 00 00 00 00
000030 01 00 00 00 40 00 38 00 03 00 40 00 07 00 06 00
000040
```

您要是从第一行开始找 RISC-V 指令，那可找错地方了。开头的 `7f 45 4c 46` 叫魔数，后三个字节正好是大写字母 E、L、F 的编码。咱们靠文件开头的四个字节认格式，给别的文件改个 `.elf` 后缀也骗不过去。后面的 `02` 说明这是 ELF64，再后面的 `01` 告诉咱们用的是小端序。碰到占好几个字节的整数，排在前面的是低位字节。<RefLink :id="1" preview="文件头最前面的 16 字节怎么读" />

咱们拿第二行试一下。开头的 `02 00` 合起来是 2，表示已经链接好的可执行文件。紧跟着的 `f3 00` 是 `0x00f3`，换算出来的机器编号是 243。笔者从 `llvm-readelf` 的输出里摘了几行，您看看它给类型和机器编号配的名字：

```text
  Type:                              EXEC (Executable file)
  Machine:                           RISC-V
  Version:                           0x1
  Entry point address:               0x10000
  Start of program headers:          64 (bytes into file)
  Start of section headers:          8392 (bytes into file)
```

您接着从第二行跳过四个字节的版本号，到了偏移 `0x18`。咱们从这里数八个字节，读到的是 `00 00 01 00 00 00 00 00`。那个 `01` 前面已经有了两个低位字节，所以它代表的是 `1 × 256 × 256`，正好就是文件头里写的入口 `0x10000`。

您看，咱们是从文件开头数了 24 个字节才读到了 65536。前一个数说的是入口记录放在文件的什么地方，后一个数才要交给上一站的 `Context::pc`。将来处理器拿着它去查用户程序的页表，所以它是个用户虚拟地址。手上的文件根本不需要有 65536 字节。

第三行开头的 `40 00 00 00 00 00 00 00` 又是什么意思呢？您看读数后面特地写了 `bytes into file`，这回咱们得从文件开头数 64 字节，去找一张叫程序头表的表格。咱们要靠它找到入口附近的指令藏在文件的什么地方。再往后八个字节读到的 `0x20c8` 则是节头表的偏移，等会儿咱们还会用工具把各节列出来。

## 内核手里的文件从哪儿开始

咱们在 Ubuntu 里打开文件，从偏移零就读到了魔数。可内核拿到的是 `kPrograms[0].image.data`，它指到的地方适合当一个 64 位整数的地址直接用吗？请您还在 `mine` 里查一下刚才那个只报文件大小的内核。

```bash
llvm-nm -n build-05/kernel.elf | grep -E 'name_probe|data_probe|end_probe|kPrograms'
```

```text
0000000080200148 r name_probe
000000008020014e r data_probe
00000000802023d6 r end_probe
00000000802023d8 R kPrograms
```

笔者这里 `data_probe` 的地址末尾是 `4e`，拿它除以 8 得到的余数是 6。您看上一回生成的 `images.S`，`"probe"` 连同末尾的零恰好占 6 字节，紧跟着就是咱们嵌进去的文件。到了文件末尾，汇编器才用 `.balign 8` 给目录找了个对齐的位置。目录对齐了，里面记的文件地址可没这个保证。

::: warning 请别把这个地址强转成文件头指针再取成员
咱们拿到的是一段字节，未必满足结构体的对齐要求。您即使碰巧链接出一个能被 8 整除的地址，也别把这当作对所有输入的保证。等咱们确认字节够用，就用 `CopyBytes` 把它们复制到本地创建的对象里。
:::

## 在 C++ 里给这些字节起名字

咱们回到手写的工程里新建 `kernel/process/elf.cpp`。这次只填下面的部分，暂时不用改顶层的构建文件。

```cpp
#include "kernel/process/elf.hpp"

#include <stddef.h>
#include <stdint.h>

#include <bit>

#include "base/bytes.hpp"
#include "kernel/memory/page_config.h"

namespace {
constexpr uint32_t kElfMagic             = 0x464c457f;
constexpr uint8_t  kElf64                = 2;
constexpr uint8_t  kLittleEndian         = 1;
constexpr uint8_t  kCurrentVersion       = 1;
constexpr uint16_t kExecutable           = 2;
constexpr uint16_t kRiscV                = 243;
constexpr uint16_t kExtendedCount        = UINT16_MAX;
constexpr size_t   kInstructionAlignment = 2;

struct Header {
    uint32_t magic;
    uint8_t  file_class;
    uint8_t  encoding;
    uint8_t  ident_version;
    uint8_t  os_abi;
    uint8_t  abi_version;
    uint8_t  padding[7];
    uint16_t type;
    uint16_t machine;
    uint32_t version;
    uint64_t entry;
    uint64_t program_offset;
    uint64_t section_offset;
    uint32_t flags;
    uint16_t header_size;
    uint16_t program_size;
    uint16_t program_count;
    uint16_t section_size;
    uint16_t section_count;
    uint16_t string_index;
};

static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(Header) == 64 && offsetof(Header, entry) == 24 &&
              offsetof(Header, program_count) == 56);
}
```

您可能觉得 `section_offset` 眼下用不着，干脆去掉它行不行？咱们可是按原来的位置整块复制的呀。少了中间八个字节，后面的成员都得跟着往前挪。您可以用 `offsetof` 问编译器每个成员的起点离对象开头有多远。笔者特意查了 `entry` 的偏移是 24，`program_count` 的偏移是 56，还要求整个对象的大小正好是 64 字节。这里用的是 C++23，`std::endian::native` 检查咱们编译给哪一种字节序的机器，文件自己的字节序稍后还要另查。

您再看常量 `kElfMagic`，怎么变成 `0x464c457f` 了？咱们把第一行的前四个字节按小端整数读，最低的八位正是 `7f`。接着请您在最后一行找找 `38 00` 和 `03 00`。`program_size` 给的是每条记录的大小 56 字节，而 `program_count` 告诉咱们总共有三条。可千万别把 56 当成了表的总长。

## 让咱们自己的结构体读一回

请您另建实验目录，往后咱们还要在这里试几次。要是 `mkdir` 提示 `elf` 已经存在了，请您给这次实验换个新目录名，后文用到 `../lab/elf` 的地方一起改。下面的 `header.cpp` 只在 Ubuntu 上运行，咱们不把它加进内核工程。

```bash
cd ~/cppos-lab/mine
mkdir -p ../lab
mkdir ../lab/elf
nano ../lab/elf/header.cpp
```

咱们临时把实现文件包含进这个小程序，好在同一次编译里用到匿名命名空间里的 `Header`。内核自己还没写打开文件的接口，笔者在实验里借用了 Linux 上的 C++ 文件流，故意把内容读进数组的第二个字节。

```cpp
#include <cstdio>
#include <fstream>
#include "kernel/process/elf.cpp"

int main() {
    std::ifstream file("build-05/kernel-programs/probe.elf", std::ios::binary);
    alignas(Header) unsigned char bytes[sizeof(Header) + 1]{};
    if (!file.read(reinterpret_cast<char*>(bytes + 1), sizeof(Header))) {
        std::puts("cannot read 64 bytes");
        return 1;
    }
    Header header{};
    CopyBytes(&header, bytes + 1, sizeof(header));
    std::printf("entry=%#llx table=%llu count=%u stride=%u\n",
                static_cast<unsigned long long>(header.entry),
                static_cast<unsigned long long>(header.program_offset),
                unsigned(header.program_count), unsigned(header.program_size));
}
```

咱们还在 `mine` 里编译和启动，`-I.` 让编译器到当前目录找工程里的文件。因为这个实验已经包含了 `elf.cpp`，您不要再把它当第二个源文件交给编译器。

```bash
clang++ -std=c++23 -I. ../lab/elf/header.cpp -o ../lab/elf/header
../lab/elf/header
```

```text
entry=0x10000 table=64 count=3 stride=56
```

要是您读到 `cannot read 64 bytes`，请用 `pwd` 确认启动程序的目录是 `mine`，再检查第一篇的 `kernel_app_probe` 有没有构建成功。咱们这回只检查了文件头够不够长，余下的字节到底够不够装下三条记录，咱们还没算过呢。

请您留着 `../lab/elf/header.cpp`，下回咱们还要重新编译这个小程序。它读的 `build-05/kernel-programs/probe.elf` 也请您留着，咱们就拿它[从偏移 64 继续往下读](./03-program-headers.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="Xinuos" title="ELF Object File Format: ELF Header" url="https://gabi.xinuos.com/v42/elf/02-eheader.html" />
</ReferenceCard>
