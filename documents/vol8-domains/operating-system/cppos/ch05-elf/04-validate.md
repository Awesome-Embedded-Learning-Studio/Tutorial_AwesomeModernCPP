---
title: "装载 ELF 前，怎么检查文件头、程序头和各段的范围？"
description: "检查文件头、每段的来源和去处以及入口，拿截短的文件和故意写错的程序头试试 ParseElf。"
chapter: 5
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

# 装载 ELF 前，怎么检查文件头、程序头和各段的范围？

请您从咱们的 `probe.elf` 开头取 231 个字节。文件头是全的，前两个可装载段的记录也都在，连第三条都只差了最后一个字节。咱们[上回](./03-program-headers.md)明明说第三条不用装，那它少了一个字节，内核能不能就算了呢？

咱们在 Ubuntu 里做一份短文件。请您在手写工程 `mine` 里启动命令，实验文件放进第二篇建好的 `../lab/elf`，这里的 231 按笔者手上的 `64 + 3 × 56 - 1` 算。要是您表里的数不一样，请按自己的结果改。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
head -c 231 build-05/kernel-programs/probe.elf > ../lab/elf/short.elf
stat -c %s ../lab/elf/short.elf
```

哪怕咱们能从剩下的字节里认出记录的类型，下面要写的代码每次都得复制整整 56 字节，少一个也就读过界了。何况文件后面的代码和数据也都截掉了。笔者打算在读第一条记录以前就算好整张表能不能放下。等表读完了，每个要装的段都找好了位置，咱们再把结果交给调用者。中途哪怕只发现了一处不对，调用者原来给咱们的 `output` 也应当原样留着。

## 怎么算还剩多少地方

请您在 `kernel/process/elf.cpp` 末尾接着写。下边这个匿名命名空间咱们还要用，请您留到 `add_load` 写完再关上它。

```cpp
namespace {
bool valid_header(const Header& header, size_t size) {
    return header.magic == kElfMagic && header.file_class == kElf64 &&
           header.encoding == kLittleEndian && header.ident_version == kCurrentVersion &&
           header.type == kExecutable && header.machine == kRiscV &&
           header.version == kCurrentVersion && header.header_size == sizeof(Header) &&
           header.program_size == sizeof(ProgramHeader) &&
           header.entry % kInstructionAlignment == 0 && header.program_count != kExtendedCount &&
           header.program_offset >= sizeof(Header) && header.program_offset <= size &&
           header.program_count <= (size - header.program_offset) / sizeof(ProgramHeader);
}
```

您顺着最后两行读。程序头表的起点不能占了文件头，也不能超过文件的大小。到这儿咱们才敢从文件大小里减去起点。拿刚才截短的文件算一下，`231 - 64` 只剩了 167 字节。咱们把它除以 56 取整数部分，够读的只有两条记录，可文件头里填的是三条。所以咱们还没读第一条就能报错了。

为什么笔者不直接把起点和所需的长度加起来？您想一下，假如偏移给的是 64 位无符号数能写下的最大值，咱们用同样的类型再给它加 1，结果会回到零。拿这样的和去跟文件大小比，反倒让它通过了。咱们确认起点没越界才做减法，也省得去乘一个还没检查过的条目数。这里用的是 `&&`，前面的条件不成立，后面的减法就不会算。

咱们这里只认小端的 RV64 静态可执行文件。因为编译时允许了压缩指令，咱们只要求入口按两字节对齐。您一会儿还能在反汇编里见到只隔了两个字节的指令。`0xffff` 这个特殊条目数需要另外找地方读真实数量，咱们没实现这套扩展，所以也拒绝它。文件头里各字段的用途，您可以对着 ELF64 的定义逐个查。<RefLink :id="1" preview="文件头中的机器、入口和程序头表字段" />

## 文件里有这些字节，用户内存也得放得下

咱们再往下追加 `add_load`，它每次只检查一条类型为 `PT_LOAD` 的记录。您把下面两段代码连着写，咱们从范围和对齐查起。

```cpp
bool add_load(Image image, const ProgramHeader& program, Executable& plan) {
    if (program.file_size > program.memory_size) {
        return false;
    }
    if (program.memory_size == 0) {
        return true;
    }
    const auto kAddress = program.address;
    if (plan.count == process::kMaxSegments || program.offset > image.size ||
        program.file_size > image.size - program.offset || kAddress < memory::kImageBegin ||
        kAddress >= memory::kImageEnd || program.memory_size > memory::kImageEnd - kAddress ||
        kAddress % memory::kPageSize != 0) {
        return false;
    }
    const auto kAlign = program.alignment;
    if (kAlign > 1 &&
        (!std::has_single_bit(kAlign) || kAddress % kAlign != program.offset % kAlign)) {
        return false;
    }
```

您把前面两个 `if` 的次序换一下试着读读。假如文件里有四字节的数据要复制，内存里却连一个字节的位置也没留，咱们岂不是刚看见 `memory_size` 等于零就放行了？所以笔者把长度比较写在了前面。只有文件和内存的长度都是零，咱们才跳过它，连数组的位置也不用占。若文件长度是零而内存长度是一整页，倒是要正经给它分一页全零的内存。

刚才咱们查过了程序头表，怎么到了这里还要查 `image.size`？能读全一条记录只说明写着 `0x2000` 的几个字节还在。至于从 `0x2000` 开始有没有四字节的初值，咱们可得另外算。您不妨把刚才短文件的长度改成 232 再想想。表是放下了，可咱们连第一段的起点 `0x1000` 都够不着。

到了用户地址空间这头，咱们还得从 `kImageEnd` 减去起始地址，看看余下的空间够不够装下整个段。咱们给程序留的范围是 `[0x10000, 0x400000)`，右边的括号表示不包含 `0x400000` 本身。

您再看 `kAlign`。ELF 允许 0 或 1 表示没有额外的对齐要求。读到的数大于 1 时，咱们用 `std::has_single_bit` 检查它是不是 2 的幂，再看文件偏移和虚拟地址除以它的余数是否相等。笔者自己还加了个限制，要求虚拟起点在整页的开头。这样写装载器可以省去处理第一页中间才开始的数据。<RefLink :id="2" preview="程序头里的对齐要求、文件大小和内存大小" />

请您继续把 `add_load` 写完，末尾也关上刚才的匿名命名空间。

```cpp
    const bool kWritable   = (program.flags & kWrite) != 0;
    const bool kCanExecute = (program.flags & kExecute) != 0;
    if ((program.flags & kRead) == 0 || (kWritable && kCanExecute)) {
        return false;
    }
    for (size_t i = 0; i < plan.count; ++i) {
        const auto& previous = plan.segments[i];
        if (kAddress < previous.address + previous.memory_size &&
            previous.address < kAddress + program.memory_size) {
            return false;
        }
    }
    plan.segments[plan.count++] = {
        .address     = kAddress,
        .memory_size = program.memory_size,
        .bytes       = {.data = image.data + program.offset, .size = program.file_size},
        .writable    = kWritable,
        .executable  = kCanExecute,
    };
    return true;
}

}  // namespace
```

咱们的 `Space::map` 只提供可读、可读写和可读执行几种映射。所以碰到不让读的段，或者同时要求写和执行权限的段，咱们就不接了。

您不妨在纸上画两段相邻的范围。第一段从 `0x10000` 开始占了 `0x1000` 字节，最后用到的地址是 `0x10fff`。第二段的起点正好是 `0x11000`，所以它们没有重叠。要是咱们把第一段加长一个字节呢？第二段的开头已经让它占了。

您可以把循环里的判断读成，甲的起点还没到乙的末尾，同时乙的起点也没到甲的末尾。这里的末尾指的是用完以后的下一个地址。因为两段的长度都查过，咱们现在可以放心算末尾。又因为咱们要求每段都从页首开始，哪怕前一段只多用了下一页的一个字节，另一段也不能再从这一页开始了。

## 谁来决定入口能不能用

咱们把对外的 `ParseElf` 接在文件最后。下面这段写完了就能读完整张程序头表。

```cpp
bool ParseElf(Image image, Executable& output) {
    if (image.data == nullptr || image.size < sizeof(Header)) {
        return false;
    }
    Header header{};
    CopyBytes(&header, image.data, sizeof(header));
    if (!valid_header(header, image.size)) {
        return false;
    }
    Executable plan{};
    plan.entry        = header.entry;
    const auto* table = image.data + header.program_offset;
    for (size_t i = 0; i < header.program_count; ++i) {
        ProgramHeader program{};
        CopyBytes(&program, table + (i * sizeof(program)), sizeof(program));
        if (program.type == kDynamic || program.type == kInterpreter) {
            return false;
        }
        if (program.type == kLoad && !add_load(image, program, plan)) {
            return false;
        }
    }
```

您看，连 `header` 本身也得等长度查过了才能读。后面每次咱们都把记录复制到本地的 `program` 再取字段。要是读到了 `PT_INTERP` 或 `PT_DYNAMIC`，程序可能还需要解释器或动态链接的支持，咱们现在给不了，所以直接返回失败。像这次的属性记录，咱们读完就过去了。

咱们还没动过 `output`。假如入口恰好指到可执行段里补零的地方，页表倒是准许取指，可文件里哪儿有对应的指令呀？所以咱们写完函数的时候，要用 `segment.bytes.size` 限定入口的范围。

```cpp
    for (size_t i = 0; i < plan.count; ++i) {
        const auto& segment = plan.segments[i];
        if (segment.executable && plan.entry >= segment.address &&
            plan.entry - segment.address < segment.bytes.size) {
            output = plan;
            return true;
        }
    }
    return false;
}
```

::: warning 咱们检查的是这次装载会用到的内容
您别拿 `true` 当成整个程序一定能安全跑完的保证。咱们没逐条解码指令，也没读过节头表里的内容，甚至不要求文件里的段按地址排好序。这里保证的是读取程序头和取段内容时不越过给定的范围，入口落在可执行段的文件内容里。传进来的 `Image` 本身还得由调用者保证确实有那么多可读的字节。
:::

## 一份真的 ELF 和一批故意写错的记录

请您在 `../lab/elf/parse.cpp` 新建下面的 Linux 小程序。咱们特意把 `entry` 设成 99，失败时您就能看出有没有人动过它了。这回咱们只包含头文件，把 `elf.cpp` 单独交给编译器了。

```cpp
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include "kernel/process/elf.hpp"

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::ifstream file(argv[1], std::ios::binary);
    if (!file) return 1;
    std::vector<unsigned char> bytes(std::istreambuf_iterator<char>{file}, {});
    Executable result{};
    result.entry = 99;
    bool ok = ParseElf({bytes.data(), bytes.size()}, result);
    std::printf("ok=%d entry=%llu count=%zu\n", ok,
                static_cast<unsigned long long>(result.entry), result.count);
}
```

咱们再给它一份只改了魔数的文件。您看清楚 `of=` 后面写的是实验副本，`conv=notrunc` 让 `dd` 保留没改到的字节。

```bash
cd ~/cppos-lab/mine
cp build-05/kernel-programs/probe.elf ../lab/elf/magic.elf
printf '\0' | dd of=../lab/elf/magic.elf conv=notrunc status=none
clang++ -std=c++23 -I. ../lab/elf/parse.cpp kernel/process/elf.cpp -o ../lab/elf/parse
../lab/elf/parse build-05/kernel-programs/probe.elf
../lab/elf/parse ../lab/elf/short.elf
../lab/elf/parse ../lab/elf/magic.elf
```

```text
ok=1 entry=65536 count=2
ok=0 entry=99 count=0
ok=0 entry=99 count=0
```

要是您第一行也读到 99，请您用 `llvm-readelf -h -l` 读原文件，核对 `valid_header` 里的条件，再看两条 `LOAD` 的权限。后两行即使都拒绝了，也不代表刚才那一长串检查就写对了。咱们把第二站取回来的测试用上，它用 Linux 的 `<elf.h>` 造记录，能单独改坏一个字段再交给咱们的代码。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch05-elf"
cp "$ref/test/elf.cpp" test/elf.cpp
nano CMakeLists.txt
```

请您只把顶层的 `set(PORTABLE_SOURCES ...)` 换成下面这一段。咱们把 `elf.cpp` 放在这里，内核和 Linux 上的测试就都能用到刚才写的 `ParseElf` 了。

```cmake
set(PORTABLE_SOURCES
    kernel/memory/pages.cpp
    kernel/memory/space.cpp
    kernel/process/elf.cpp)
```

等您保存退出了，咱们再用 `nano test/CMakeLists.txt` 打开测试的配置。请您找到 `foreach` 那一行，在 `space` 后面添上 `elf` 就行了，循环里面的代码都留着。

```cmake
foreach(suite IN ITEMS pages space elf)
```

```bash
cmake -S . -B build-05 -G Ninja
cmake --build build-05 --target host_elf
ctest --test-dir build-05 -R '^host\.elf$' --output-on-failure
```

请您确认列出来的 `host.elf` 后面是 `Passed`。要是连测试的名字都没看到，咱们还得检查有没有打开 `BUILD_TESTING`。假如这里失败了，您可以打开 `test/elf.cpp`，看 `check_overlap` 里把段的前后次序掉过来以后，咱们是不是还查得出重叠。

上回咱们问过第九个段怎么办。您看 `check_segment_limit`，九个段都要占内存的时候，刚才的 `plan.count` 检查就会拒绝第九个。可要是把最后一个段的内存长度也改成零，咱们读了九条记录却只用掉八个位置，数组反倒够用了。现在程序的入口和两段内容都找到了，咱们[把它们装到用户页里](./05-map-segments.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="Xinuos" title="ELF Object File Format: ELF Header" url="https://gabi.xinuos.com/v42/elf/02-eheader.html" />
  <ReferenceItem :id="2" author="Xinuos" title="ELF Object File Format: Program Loading" url="https://gabi.xinuos.com/v42/elf/08-pheader.html" />
</ReferenceCard>
