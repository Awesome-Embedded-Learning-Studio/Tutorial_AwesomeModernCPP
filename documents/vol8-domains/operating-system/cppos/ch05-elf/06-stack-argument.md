---
title: "用户栈上摆好参数，程序从 a0 拿到它"
description: "把字符串写进用户页，给 sp 和 a0 安排初值，用过长的参数检查装载失败以后页池有没有恢复。"
chapter: 5
order: 6
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 用户栈上摆好参数，程序从 a0 拿到它

咱们[装进了代码和数据](./05-map-segments.md)，还差传给 `UserStart(const char* args)` 的那个指针。您要是在内核里写一句 `const char* args = "2"`，再把 `args` 的值直接填到 `context.args.first` 里，事情是不是就办完了？

请您回头看一下 `Space::create` 给内核代码和只读数据建的映射。页表项里确实有读权限的标志 `kRead`，可咱们给它加过 `kUser` 吗？内核能从自己的只读区读出字符 `'2'`，用户程序拿到同一个地址却连头一个字节都读不了。咱们得把字符复制到用户能读的页里，再把**副本的用户虚拟地址**交给 `UserStart`。

## 从栈顶往回数多少

咱们在 WSL2 的 Ubuntu 终端里回到 `mine`，翻一下第三站留的配置。笔者想请您把 `kUserTop`、`kStackPages` 和 `kPageSize` 这几个数写在手边。

```bash
cd ~/cppos-lab/mine
grep -E 'kUserTop|kStackPages|kPageSize|kStackAlignment' kernel/memory/page_config.h
grep kArgumentSize kernel/process/process_config.h
nano kernel/process/load.cpp
```

咱们准备给用户栈分四张页，每页的大小是 `0x1000` 字节。您从 `0x800000` 往低地址减一次，才得到第一页的起点 `0x7ff000`。再减两次就到了 `0x7fe000` 和 `0x7fd000`，第四页的起点是 `0x7fc000`。所以咱们能用的最高地址其实是 `0x7fffff`，要是往 `0x800000` 写一个字节就已经越界了。

咱们的 `"2"` 连结束符只占两个字节，干脆从 `0x800000` 减掉 2 就让 `sp` 指着它好吗？您看算出来的 `0x7ffffe`，末尾的十六进制数字是 `e`。按咱们在 RV64 上用的调用约定，进函数时的栈指针要按 128 位对齐，换算成字节就是 16 了。那地址的末位得是 0 才行。<RefLink :id="1" preview="栈向低地址增长，标准调用约定要求栈指针对齐" />

笔者索性每次都留 128 **字节**放参数。您留意一下单位，咱们自己定的 `kArgumentSize` 是对齐要求的八倍。拿栈顶减掉 `0x80` 就得到了 `0x7fff80`，这回哪怕您传个空字符串进来，咱们也不用临时再算一次对齐了。

请您保留上回写的 `map_segment` 和它后面的右大括号。咱们在 `kernel/process/load.cpp` 的末尾重新打开匿名命名空间，把给栈分配页面的 `map_stack` 写进去。

```cpp
namespace {
bool map_stack(Space& space, Context& context, const char* args) {
    static_assert(process::kArgumentSize % memory::kStackAlignment == 0);
    static_assert(process::kArgumentSize <= memory::kStackPages * memory::kPageSize);
    size_t length = 0;
    while (length < process::kArgumentSize && args[length] != '\0') {
        ++length;
    }
    if (length == process::kArgumentSize) {
        return false;
    }
    for (size_t page = 1; page <= memory::kStackPages; ++page) {
        if (!space.map(memory::kUserTop - (page * memory::kPageSize), Access::kWrite)) {
            return false;
        }
    }
    context.sp         = memory::kUserTop - process::kArgumentSize;
    context.args.first = context.sp;
    return space.write(context.sp, args, length + 1);
}
}
```

您把 `length` 代成 127 看看。要是 `args[127]` 里放的正好是结束符，咱们就把前面的 127 个字节连同这个零一起复制过去。可要是这里放的还是字符 `'2'`，下一圈 `length` 就到 128 了。因为 `while` 左边的条件已经不成立，咱们不会再去读 `args[128]`。

这里笔者特意写了 `length + 1`。假如您只复制了前面的字符，新页里原有的零也能让程序碰巧跑对。所以后面哪怕看到了 42，咱们也不能据此断定装载器复制了结束符。

您再对照一下 `space.write` 两边的地址。源指针 `args` 是内核传进来的，调用者得保证咱们能一直读到结束符或容量上限。将来用户程序给内核的指针可不能这么用。目的地址 `context.sp` 则属于用户程序，咱们还没让处理器切换页表呢，直接把这个数当成内核指针就写错地方了。所以还得由 `space.write` 查页表，找到栈所在的物理页再复制。

可咱们明明只传了一个指针，为什么还要把同一个数填两遍？请您翻到 `kernel/device/rv64/trap.S` 的 `user_registers ld`。等 `RunUser` 执行到了这里，`context.sp` 才会装进用户的 `x2`（`sp`），而 `context.args.first` 装进的是 `x10`（`a0`）。咱们让 `UserStart` 按普通函数的约定接收第一个参数，所以 `a0` 要指着字符串的开头。至于把字符串放在栈上什么位置，那是咱们自己选的。<RefLink :id="2" preview="x2 是栈指针，x10 是第一个整数参数寄存器" />

您可以拿下一篇要看的头两条指令算一下。刚进 `UserStart` 的时候，咱们的 `sp` 和 `a0` 都是 `0x7fff80`。执行了 `addi sp, sp, -0x10`，栈指针就退到了 `0x7fff70`。接着 `sd ra, 0x8(sp)` 写的是 `0x7fff78` 到 `0x7fff7f`，刚好停在咱们的字符串前面。您再沿着没动过的 `a0` 去读，`0x7fff80` 上放的还是字符 `'2'`，紧挨着的 `0x7fff81` 上是零。咱们只传这一串字符，所以栈上没有程序名和一组 `argv` 指针。

## 要是栈没装好，前面分的页归谁

请您设想一下，代码和数据都装好了，咱们才在 `map_stack` 里发现参数太长。要是直接往调用者交来的 `space` 里建映射，光返回一个 `false` 能撤掉前面的映射吗？您把参数改短了再来装一次，连代码页的位置都已经有人占了。笔者把页表建在临时的 `Space` 里，等栈也装好了，咱们再把它交出去。请您接在刚才那个匿名命名空间的外面写完公开函数：

```cpp
bool LoadUser(Space& space, Context& context, Image image, const char* args) {
    Executable plan{};
    Space      pending;
    if (!args || space.satp() != 0 || !ParseElf(image, plan) || !pending.create()) {
        return false;
    }
    for (size_t i = 0; i < plan.count; ++i) {
        if (!map_segment(pending, plan.segments[i])) {
            return false;
        }
    }
    Context initial{};
    initial.pc = plan.entry;
    if (!map_stack(pending, initial, args)) {
        return false;
    }
    space   = std::move(pending);
    context = initial;
    return true;
}
```

咱们把 `space.satp()` 当作有没有根页表的检查。空的 `Space` 返回零，这个函数只算将来要写进寄存器的值，并没有去读处理器当前的 `satp`。所以您在 Linux 测试里也能调它。要是调用者已经建好了页表，咱们在第一处 `if` 就退回去了。

请您留意两个局部变量。`pending` 里拥有页表的那个 `unique_ptr`，在咱们中途 `return false` 的时候会调用 `ReleaseTree`，把已经拿到的页逐一还回去。只有走到了 `space = std::move(pending)`，外面的 `space` 才接手页表。咱们在 `initial` 里准备的寄存器初值也到这时才交给 `context`。您看 `initial.pc` 取的是文件头给出的 `plan.entry`，可不能想当然地拿第一段的起点当入口。

::: warning 暂时别让处理器用这张页表
咱们装载失败时能放心地回收所有页，因为处理器还没用上 `pending` 里的页表。您要是已经把页表交给了处理器，就得等上一站的返回汇编关掉地址翻译并清掉旧的翻译记录，才能把页还给咱们的页池。
:::

## 传 128 个字符，再传一个字符

请您新建 `../lab/elf/stack.cpp`。咱们第一次故意不留结束符，检查调用者手里的 `pc` 和页池。第二次咱们只换掉参数，看看原来的 `space` 和 `context` 还能不能接着用。

```cpp
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include "kernel/process/load.hpp"
#include "kernel/process/process_config.h"

int main() {
    std::ifstream file("build-05/kernel-programs/probe.elf", std::ios::binary);
    std::vector<unsigned char> bytes(std::istreambuf_iterator<char>{file}, {});
    Image image{bytes.data(), bytes.size()};
    Space space;
    Context context{};
    context.pc = 99;
    const auto before = Pages::self().available();
    char full[process::kArgumentSize];
    for (auto& ch : full) ch = '2';
    assert(!LoadUser(space, context, image, full));
    assert(space.satp() == 0 && context.pc == 99);
    assert(Pages::self().available() == before);
    std::printf("rejected: pc=%zu free=%zu\n", size_t(context.pc), before);

    assert(LoadUser(space, context, image, "2"));
    char text[2]{};
    assert(space.read(text, context.args.first, sizeof(text)));
    std::printf("pc=%#zx sp=%#zx a0=%#zx bytes=%02x %02x\n",
                size_t(context.pc), size_t(context.sp), size_t(context.args.first),
                unsigned(text[0]), unsigned(text[1]));
}
```

这回咱们包含的是 `load.hpp`，所以请您把两个实现文件都交给编译器。

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined ../lab/elf/stack.cpp \
    kernel/process/elf.cpp kernel/process/load.cpp kernel/memory/pages.cpp \
    kernel/memory/space.cpp test/poison.cpp -o ../lab/elf/stack
../lab/elf/stack
```

```text
rejected: pc=99 free=256
pc=0x10000 sp=0x7fff80 a0=0x7fff80 bytes=32 00
```

您读到 `32` 可别急着改参数，咱们给最后两个字节用的是十六进制，字符 `'2'` 的编码正好是 `0x32`。如果检查空闲页数的断言报错，您回去看一下是不是给外面的 `space` 调了 `create()`。要是第二次装载也失败了，请您确认从 `mine` 启动，上一回的 `probe.elf` 仍然能通过 `ParseElf`。

现在咱们把 `load.cpp` 加进顶层 `CMakeLists.txt`。请您把第四篇改过的那一段再换一次，其他地方不动。

```cmake
set(PORTABLE_SOURCES
    kernel/memory/pages.cpp
    kernel/memory/space.cpp
    kernel/process/elf.cpp
    kernel/process/load.cpp)
```

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-05 -G Ninja
cmake --build build-05 --target kernel
```

这时候您就算启动内核，`KernelMain` 做的还是第一篇的事，报完大小就关机了。咱们已经在 Linux 上读到了参数，接下来该[让用户程序自己去读](./07-exit.md)了。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="RISC-V International" title="Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="Register Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-register-convention.html" />
</ReferenceCard>
