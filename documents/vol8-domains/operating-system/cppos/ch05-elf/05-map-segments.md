---
title: "按段填好物理页，再建立用户映射"
description: "用 Space::map 把段逐页装进内存，在 Ubuntu 上读回数据、试写代码页，再让一段跨过两道页边界。"
chapter: 5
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

# 按段填好物理页，再建立用户映射

咱们才决定不许往代码页里写，转过头来就要往里面填一百多字节的机器指令。您要是用 `space.map` 建好了可执行的映射，等您再拿 `space.write` 往里填的时候，第三站写的检查就该跟您过不去了。

笔者想请您在 WSL2 的 Ubuntu 终端里打开 `kernel/memory/space.cpp`，从 `Space::map` 的末尾往上看。咱们其实已经把这件事做了一半。

```bash
cd ~/cppos-lab/mine
nano kernel/memory/space.cpp
```

```cpp
    auto* entry = walk(address, true);
    if (!entry || *entry != 0) {
        return false;
    }
    CopyBytes(page.get(), bytes, size);
    *entry = encode(page.release()) | kFlags;
    return true;
}
```

您看 `CopyBytes` 的第一个参数。要装的是 `probe.elf` 里从 `0x10000` 开始执行的那段代码，咱们传进去的却是 `page.get()`。这会儿内核还没启用用户的页表，拿着页池给的指针就能往物理页里写。等咱们把那 `0x6e` 个字节复制完了，下一行才把物理页号和权限填进 `0x10000` 对应的页表项。

您再往下翻到 `Space::write`，它收的目的地址才是用户程序用的虚拟地址。咱们要是传进去 `0x10000`，`check` 就得在刚填好的页表项里找 `kWrite`。可 `permissions(Access::kExecute)` 只在可读的用户页上加了执行权限，哪儿来的写权限呀？所以咱们连一个字节也改不了。笔者很喜欢这里的次序，因为从头到尾都用不着给用户程序一张既能写又能执行的页。<RefLink :id="2" preview="RISC-V 页表项里的 R、W、X 分别控制读、写和取指" />

## 一段到底要调用几次 map

咱们[上次拿到的 `Segment`](./04-validate.md) 有两个长度。数据段的 `bytes.size` 是 4，而程序要用的 `memory_size` 是 8。要是咱们从文件偏移 `0x2000` 一口气复制八个字节，您猜 `g_result` 里会装进什么？回到终端看一下文件里的原样。

```bash
od -Ax -tx1 -j 8192 -N 12 build-05/kernel-programs/probe.elf
```

```text
002000 28 00 00 00 4c 69 6e 6b 65 72 3a 20
00200c
```

您看，紧挨着 40 的四个字节是 `4c 69 6e 6b`，已经读到 `.comment` 里的文字了！ELF 要求咱们把内存里多出来的四个字节置零。您在 `kernel/memory/pages.cpp` 里找一下 `page.words.fill(0)`，`take()` 给咱们的整页早就清过零了。所以这里只复制开头的四个字节就够了。<RefLink :id="1" preview="ELF 要求可装载段超出文件内容的部分为零" />

咱们把这个段放大一点试试。假定文件给了 4098 个字节，而程序要用 8193 个字节。您铺满第一页就用掉了 4096 个字节，第二页开头还能填上剩下的两个。那第三页还用分吗？您从零开始数到偏移 8192，程序要用的最后一个字节刚好落在第三页的开头。

请您新建 `kernel/process/load.hpp`。咱们最后要把页表和一份寄存器初值交给调用者，所以接口里有 `Space` 和 `Context` 两个引用。今天咱们写装载各段的循环，下一篇您就可以给程序传启动参数了。

```cpp
#pragma once

#include "kernel/device/rv64/trap.hpp"
#include "kernel/memory/space.hpp"
#include "kernel/process/elf.hpp"

[[nodiscard]] bool LoadUser(Space& space, Context& context, Image image, const char* args);
```

请您再新建 `kernel/process/load.cpp`，咱们从这段代码写起。笔者打算用独立的小程序来调这里的函数，所以暂时不用改 CMake。

```cpp
#include "kernel/process/load.hpp"

#include <stddef.h>

#include <algorithm>
#include <utility>

#include "kernel/device/rv64/trap.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/space.hpp"
#include "kernel/process/elf.hpp"
#include "kernel/process/process_config.h"

namespace {
bool map_segment(Space& space, const Segment& segment) {
    Access mode = Access::kRead;
    if (segment.executable) {
        mode = Access::kExecute;
    } else if (segment.writable) {
        mode = Access::kWrite;
    }
    for (size_t offset = 0; offset < segment.memory_size; offset += memory::kPageSize) {
        const size_t kLeft = offset < segment.bytes.size ? segment.bytes.size - offset : 0;
        const auto*  data  = kLeft == 0 ? nullptr : segment.bytes.data + offset;
        if (!space.map(segment.address + offset, mode, data, std::min(kLeft, memory::kPageSize))) {
            return false;
        }
    }
    return true;
}
}
```

上回咱们已经拒绝了不许读的段，也排除了同时要求写入和执行的段。您回头看 `permissions` 里的 `kLeaf`，它的定义里就有 `kRead`。所以咱们让 `mode` 从 `kRead` 起步，碰到可执行的段才改成 `kExecute`，而数据段选 `kWrite` 就能读写了。

笔者想请您把第二圈的两个加法写在纸上。上回咱们在 `add_load` 里算过一次 `image.data + program.offset`，所以 `segment.bytes.data` 指的就是段在文件里的第一个字节。假定这个大段的文件偏移也是 `0x2000`，咱们这次要读的就是 `0x2000 + 0x1000` 处的两个字节。目的地址怎么算？要是段的虚拟地址从 `0x11000` 开始，咱们就把读到的内容送到 `0x12000` 和 `0x12001`。两边加的都是段内偏移 `offset`，可别把文件里的 `0x2000` 又加了一回。

到了第三圈，您拿 4098 减去 8192 试试。这里用的是无符号数，直接相减就会得到一个很大的长度，连 `std::min` 也会同意咱们再复制一整页。所以咱们只在 `offset` 小于文件内容长度时才做减法。文件里的字节用完了，咱们就把 `kLeft` 设成零，也省去了越过文件范围的指针运算。您看 `Space::map` 开头的 `size != 0 && !bytes`，长度为零的时候传空指针也能通过检查，后面的 `CopyBytes` 就不用读源地址了。

::: warning 页尾没用完的地方也在映射里
咱们在文件里数的是段的长度，而处理器按整页检查权限。您试着在页表项里找找看，哪里记了数据段只有八个字节？第九个字节仍在同一张可写的页里。所以咱们连尾页剩余的地方也得清零，免得下一个程序读到了上一个程序留下的东西。
:::

## 不用切换页表也能读出 40 吗

请您在 `../lab/elf/map.cpp` 里写下面这个实验。咱们沿用上回的办法，从 Ubuntu 里把真正的 `probe.elf` 读出来。为了单独调匿名命名空间里的 `map_segment`，笔者临时把还没写完的 `load.cpp` 包含进来。咱们让 `Space::read` 用软件查刚建好的页表，在 Ubuntu 里就能读出用户地址对应的内容，用不着让处理器执行里面的 RISC-V 指令。

```cpp
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include "kernel/process/load.cpp"

int main() {
    std::ifstream file("build-05/kernel-programs/probe.elf", std::ios::binary);
    std::vector<unsigned char> bytes(std::istreambuf_iterator<char>{file}, {});
    Executable plan{};
    assert(ParseElf({bytes.data(), bytes.size()}, plan) && plan.count == 2);
    Space space;
    assert(space.create());
    for (size_t i = 0; i < plan.count; ++i) {
        assert(map_segment(space, plan.segments[i]));
    }
    int values[2]{};
    assert(space.read(values, plan.segments[1].address, sizeof(values)));
    unsigned char byte = 7;
    bool wrote = space.write(plan.entry, &byte, 1);
    std::printf("data=%d bss=%d code_write=%d\n", values[0], values[1], wrote);
```

接着咱们给刚才假设的第三页也做一次检查。请您把下面的代码接在 `main` 里面。笔者另外建了一个 `Space`，免得和刚装进去的程序占同一个位置。

```cpp
    Space other;
    assert(other.create());
    std::vector<unsigned char> content(4098, 7);
    Segment sample{memory::kImageBegin, 8193, {content.data(), content.size()}, true, false};
    assert(map_segment(other, sample));
    for (size_t offset : {4095, 4096, 4097, 4098, 8192}) {
        assert(other.read(&byte, sample.address + offset, 1));
        std::printf("%zu: %u\n", offset, unsigned(byte));
    }
}
```

您还在 `mine` 里编译，下面用的是本机的 Clang 和 Linux 标准库。原来的 `test/poison.cpp` 提供了测试用的 `Require` 和页访问检查，所以咱们也打开地址检查器。请您别加 `-DNDEBUG`，否则连 `assert` 里的函数调用也一并去掉了。

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined ../lab/elf/map.cpp \
    kernel/process/elf.cpp kernel/memory/pages.cpp kernel/memory/space.cpp \
    test/poison.cpp -o ../lab/elf/map
../lab/elf/map
```

```text
data=40 bss=0 code_write=0
4095: 7
4096: 7
4097: 7
4098: 0
8192: 0
```

您看，4097 还是文件给的 7，下一个字节就读到了零。要是最后一次 `read` 没能读到偏移 8192 的字节，请您看看循环上限是不是写成了 `segment.bytes.size`。第一行的 `code_write=0` 则是咱们的软件查表拒绝了这次写入，这会儿咱们还没让处理器执行用户代码呢。

不过笔者把整个 `content` 都填成了 7。假如第二页复制的又是 `content[0]` 和 `content[1]`，咱们从这几行输出里看得出来吗？请您在构造 `content` 的下一行加上 `content[4096] = 9;`，用刚才的命令重新编译运行。笔者单独试了一下这段跨页代码，只有偏移 4096 的读数变成了 9。要是您读到的仍是 7，就回头查一下第二圈传给 `space.map` 的源指针。

咱们已经能从用户地址读出数据了，可 `UserStart` 要的那个字符串还没地方放。下一篇咱们就来[给它准备栈和参数](./06-stack-argument.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="Xinuos" title="ELF Object File Format: Program Loading" url="https://gabi.xinuos.com/v42/elf/08-pheader.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA: Page-Based Virtual-Memory Systems" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
</ReferenceCard>
