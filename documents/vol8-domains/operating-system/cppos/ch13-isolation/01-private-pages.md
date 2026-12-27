---
title: "同一个全局变量，两个进程各自读到了什么？"
description: "把同一份 check.elf 启动两遍，对照 ELF 的可写段和两份页表，检查孩子的初值以及父进程留下的 73。"
chapter: 13
order: 1
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 同一个全局变量，两个进程各自读到了什么？

您还记得咱们头一回在函数外面定义的全局变量吗？咱们在一个函数里给它赋了值，换到同一个源文件里的另一个函数去读，读到的还是刚才写进去的数。那笔者把这个程序启动两遍呢？两个进程改的都是这个全局变量，咱们能不能读到对方写的数？

要是您在[上回写好的 Shell](../ch12-shell/index.md) 里连续敲两遍 `hello`，咱们还真没法拿它试。因为 Shell 会等头一个 `hello` 跑完了才肯读下一行。等您敲第二遍的时候，前一个进程连用过的页都已经归还了。即使两回用的是同一块内存，咱们每回取页的时候还要把它清零，后来那个也看不到原来写的字。

笔者想让头一个进程多留一会儿。咱们让它把全局变量改成 73，再由它启动自己的孩子，跑的还是同一个程序。您猜孩子刚进 `Main` 的时候会读到零还是 73？等孩子写了个 37 退出以后，咱们再回到父进程看看原来的 73 还在不在。

## 咱们手里其实已经有半个实验了

请您在 WSL 的 Ubuntu 24.04 里打开自己从第十二站写过来的工程。咱们给这回的构建单独留个 `build-13`，沿用前面装好的 LLVM 20 和裸机用的 C++23 头文件。要是您刚才还在 `cppos>` 后面试命令，敲 `exit` 回到 Ubuntu 的提示符再往下做。

如果您上一站给 CMake 指定过 OpenSBI 固件，咱们新建 `build-13` 时还得再给一次。请您在下面 `cmake -S` 那行末尾加上 `-DCPPOS_SBI=`，等号后面填固件的绝对路径。您用默认固件的话就不用加了。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-13 -G Ninja -DBUILD_TESTING=ON
cmake --build build-13 --target host_space
ctest --test-dir build-13 -R '^host\.space$' --output-on-failure
less test/space.cpp
```

咱们这回单独编译 `host_space` 就够了。您翻一下 `test/CMakeLists.txt` 就知道，只有 `host.process` 才用得上 `hello.elf` 的路径。

> 笔者在旧工程里见过给所有测试都传这个路径的写法，结果单编 `host_space` 时，CTest 报了 `Unable to find build dependency`，还把测试标成了 `Not Run`。要是您手里的旧副本也有这个问题，请您按 `q` 退出 `less`，对照 `~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch12-shell/test/CMakeLists.txt` 里的 `add_test` 改好再试。您要是暂时还没更新参考工程，也可以补编它要找的程序：
>
> ```bash
> cmake --build build-13 --target kernel_app_hello
> ```
>
> 咱们再跑一遍上面的 `ctest`，等测试通过了，您再敲 `less test/space.cpp` 回来看代码。

您看到 `host.space` 通过了，就在 `less` 的窗口里敲 `/test_ranges` 并按回车。咱们在第三站就建了两个 `Space` 对象，取的名字是 `first` 和 `second`。笔者从这段测试里摘出几句跟这回实验有关的检查，您不用再写一遍。

```cpp
Check(first.create() && second.create() && !first.create());
Check(first.satp() != second.satp());
Check(first.map(kPrevious, Access::kWrite));
Check(first.map(kBoundary, Access::kWrite));
Check(second.map(kBoundary, Access::kWrite));
```

咱们回头看看 `kBoundary` 取的是什么值。一张最下面的页表能记下 512 项，每项替咱们管一页 4096 字节的内存，算下来一张表管的恰好是 2 MiB。于是咱们把 `0x200000` 选作分界，往前一页的开头就是 `kPrevious`。您看，两个地址空间都同意咱们在 `0x200000` 映射一页可写的内存。要是又在 `first` 里往相同的地方映射一次，原来测试里的 `Check(!first.map(...))` 可就要求这次失败了。

咱们从分界前两个字节的地方写进去 `abcde`，连同结尾的零一块儿写。请您在纸上数一数，前一页剩下的两个字节刚好放下 `a` 和 `b`，到了 `c` 正好跨过去。所以从 `first` 的 `0x200000` 读一个字节，咱们该读到 `c`。可原来的测试在读完一整串 `abcde` 以后，偏偏又写了这么一句：

```cpp
Check(second.read(buffer, kBoundary, 1) && buffer[0] == 0);
```

您看，地址没换，换的是前面调用 `read` 的那个对象。咱们让 `first` 去查，它就从 `first` 的根页表往下走。换了 `second`，查的就是另一张根页表了。这两回 `map` 各向页池申请了一页，填到页表末端的物理页号也就不同。咱们只往其中一页写过字，另一页自然还是刚拿到手的样子。

那咱们光看见 `first.satp() != second.satp()` 成立，能不能断定两边就读不到对方的内容了？您回想一下 `Space::create` 里面给内核做的映射。每个进程都有自己的根，偏偏它们都把内核代码映射到了同一片物理内存。可见根不同只给了咱们分别安排映射的机会，至于两个地址究竟指向哪一页，还得看页表项里填的物理页号。

咱们按 `q` 回到终端。刚才在 Ubuntu 里跑的是本地测试，查页表的活儿是咱们自己写的 C++ 代码干的。处理器可没有用刚才填好的 `satp` 去执行 RISC-V 指令。等调度器在两个进程之间切换了几回，处理器读到的字节还能不能各归各的？笔者想把另半个实验放到 QEMU 里做。

## 让 check 自己再启动一回 check

请您在 `mine` 里敲 `nano user/diagnostics/check.cpp` 新建一个用户程序。后面咱们还要请它做别的检查，眼下写到能让父子各改一回变量就够了。笔者把后面用得着的头文件也放在这里了，等咱们写到第六篇就能接着用。

```cpp
#include <stddef.h>
#include <stdint.h>

#include "kernel/memory/page_config.h"
#include "kernel/process/process_config.h"
#include "user/runtime/runtime.hpp"

namespace {
volatile unsigned  g_probe;
constexpr unsigned kParentValue = 73;
constexpr int      kChildStatus = 37;
}

int Main(const char* args) {
    if (g_probe != 0) {
        Print("check: nonzero bss\n");
        return 1;
    }
    if (args[0] != '\0') {
        g_probe = kChildStatus;
        return static_cast<int>(g_probe);
    }
    g_probe = kParentValue;
    const long kPid = Spawn("check", "child");
    if (kPid < 0 || Wait(kPid) != kChildStatus || g_probe != kParentValue) {
        Print("check: isolation failed\n");
        return 1;
    }
    Print("check: private pages ok\n");
    return 0;
}
```

咱们写的是同一个 `Main`，怎么知道现在轮到父亲还是孩子了？您看 `Spawn` 后面的参数串。Shell 要是只读到了 `check`，交给 `Main` 的参数部分就是空串。等父进程请求内核再启动一份 `check` 的时候，它给了孩子一串 `child`。孩子读到的开头是 `c`，于是写完 37 就返回了。

其实咱们连 `child` 这个词都没比较，判断的只是参数串空不空。假如您把 `Spawn` 的第二个参数写成了空串，孩子也会去执行父亲的那几行代码，跟着又启动一份不带参数的 `check`，一直忙到没有位置可用了。

还有个小地方，笔者给 `g_probe` 加上了 `volatile`。您想，父进程刚把 73 写进了 `g_probe`，这个名字又只在咱们这个源文件里看得见，后面也没把变量的地址交给任何函数。可咱们偏要它在 `Wait` 回来以后真去读一回。C++23 把通过 `volatile` 左值对这个变量的读写当成可观察的行为，咱们借它保留读写动作。<RefLink :id="1" preview="C++23 中对 volatile 对象的访问与可观察行为。" /> 至于父子俩各自读的是哪一页，您还得去查它们各自的页表才知道。

请您按 `Ctrl+O` 和回车保存，保存好了再按 `Ctrl+X` 退出编辑器。咱们打开 `cmake/rv64.cmake`，找到 `cppos_image` 里的 `foreach(source IN ITEMS`。笔者把 `user/diagnostics/check.cpp` 加在了 `cat` 和 `hello` 中间：

```cmake
            user/commands/cat.cpp
            user/diagnostics/check.cpp
            user/commands/hello.cpp
```

这里只登记一次就够了。咱们要让内核把一份编好的程序运行两次。您要是把源文件的名字也写上两次，CMake 可就要创建两个同名的目标了。

```bash
cd ~/cppos-lab/mine
cmake --build build-13 --target kernel
llvm-readelf -lW build-13/kernel-programs/check.elf
```

## 文件里怎么连四个零都没有

笔者在普通内核用的 `check.elf` 里读到了两行 `LOAD`，底下的段与节对照表里，编号 `01` 对应的正是 `.bss`。您编出来的代码长度可能跟笔者不一样，咱们关心的是后面那一行。

```text
Type   Offset   VirtAddr           PhysAddr           FileSiz  MemSiz   Flg Align
LOAD   0x001000 0x0000000000010000 0x0000000000010000 0x000186 0x000186 R E 0x1000
LOAD   0x002000 0x0000000000011000 0x0000000000011000 0x000000 0x000004 RW  0x1000
```

您看 `0x11000` 开始的可写段，`MemSiz` 要了四个字节，`FileSiz` 给的却是零。咱们在 `scripts/user.ld` 里把 `.bss` 放进了可写段，在这里只需要给 `g_probe` 留出地方。按照 ELF 的装载要求，内存里比文件多出来的部分应该填零。<RefLink :id="2" preview="PT_LOAD 的 p_memsz 大于 p_filesz 时，多出的部分填零。" />

咱们第五站写 `map_segment` 的时候有个看起来挺别扭的判断，明明 `kLeft` 已经等于零了，怎么还要去调用 `space.map`？您把刚才这一行代进去。要是文件里没字节了就跳过，`0x11000` 根本就没有对应的页，哪里还读得出零呀。现在咱们去页池里取出清过零的页，开头的四个字节就已经是零了，当然也就用不着从 ELF 里复制什么了。

您再对照一下 `PhysAddr` 和 `VirtAddr`，怎么两列地址是一样的？咱们在 `kernel/process/elf.cpp` 里拿来安排映射的是程序头里的虚拟地址，实际的物理页得等 `Space::map` 调用 `Pages::take()` 才分到手。您可别从一份还没运行的 ELF 里读出个 `0x11000`，就以为父子都把数字写到了物理内存的 `0x11000` 去了。

## 到模拟器里看孩子的返回值

```bash
cmake --build build-13 --target run
```

等到 `cppos>` 出来了，请您只敲一个 `check`。要是后面带了参数，咱们可就直接跑到孩子那一段去了。等提示符回来了，您再敲 `exit`。笔者在这一版读到的是：

```text
cppos> check
check: private pages ok
cppos> exit
all processes reaped, free pages: 256
```

您看这几行字里哪儿有 37 呀？咱们回头看孩子的 `return`，它把刚才读到的值转成 `int` 交回去。要是 `Wait(kPid)` 得到的不是 37，父进程打印的就该是 `check: isolation failed` 了。即使孩子确实改成了 37，等到父进程继续运行的时候，它也还得在自己的 `g_probe` 里重新读到 73 才行。咱们故意让孩子从零开始查，还能发现父进程留下的 73 是不是在孩子刚启动时就已经漏过去了。

::: warning
要是您看见 `check: nonzero bss`，请回头核对取页时的 `page.words.fill(0)` 和装载时给可写段的映射。您可别在 `Main` 开头加一句 `g_probe = 0;`，咱们想查的恰好就是程序刚开始时的值。

要是您碰到 Shell 找不到 `check` 的情况，可以用 `ls` 看看目录里登记的名字，再回 Ubuntu 核对刚才的 `foreach` 和构建目录。咱们还没改过 `help` 的那行字，这会儿您从帮助里是查不到它的。
:::

到这里咱们一直在访问允许读写的地方。那要是让用户程序去读不属于它的内核代码，处理器会做什么？下一篇咱们就把教学工程里专门试权限的 [fault 编进模拟器里的系统](./02-fault.md)。有件事笔者得提醒您，眼下的内核碰到页故障还会直接关机。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="cppreference" title="The as-if rule: observable behavior" url="https://en.cppreference.com/w/cpp/language/as_if.html" />
<ReferenceItem :id="2" author="System V ABI" title="ELF Object File Format: Program Loading" url="https://gabi.xinuos.com/elf/07-pheader.html" />
</ReferenceCard>
