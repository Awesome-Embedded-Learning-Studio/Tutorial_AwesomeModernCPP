---
title: "父进程启动 mem，页池里怎么少了二十页？"
description: "给页池加一个用户态查询入口，结合 ELF 装载段和 Sv39 页表数出占用的页，再让父进程自己查一回。"
chapter: 10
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

# 父进程启动 mem，页池里怎么少了二十页？

前几站咱们每回翻到串口输出的末尾，总能读到这么一句话：

```text
all processes reaped, free pages: 256
```

笔者以前一直让您留意末尾的 `256`，少了一页都得回去找找看哪个地方忘了归还。可是等这句话打出来的时候，咱们辛辛苦苦创建的那些进程已经全都没了。要是咱们趁 `parent` 还在运行的时候就查一次，能不能看出一个进程到底用了多少页？

咱们仿照 `ps` 写个查空闲页数的小程序叫 `mem`，启动它的还是父进程。笔者这么一试，串口上还真就多了一行：

```text
free pages: 236
```

那咱们能不能说，父进程用了二十页？您看看是谁来问这个数的。刚写的 `mem` 自己要不要用页呀？

## 这 256 页是从哪里来的

请您在 Ubuntu 24.04 里面回到上回写完 `ps` 的工程。开机的时候咱们到底请 QEMU 配了多少内存？咱们把启动参数找出来，再看看第二站留下来的页池有多大。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
grep -n -- '-m ' cmake/qemu.cmake
grep -nE 'kPageSize,|kPageCount |kStackPages ' kernel/memory/page_config.h
grep -nE 'available|frames_|allocated_' kernel/memory/pages.hpp
```

您看，启动参数里写的是 `-m 128M`。可咱们在内核里面留给 `frames_` 的只有 256 页，按每页的 4096 字节算，咱们算出来的 1048576 字节恰好是 1 MiB。别的内存哪去了？咱们当初可没写过一个函数，把 QEMU 提供的整片内存都找出来，再从里面扣掉固件和内核占的部分。咱们只是请链接器给内核里的一个数组留足了位置。

请您打开 `kernel/memory/pages.cpp`，看看 `Pages::self()` 返回的是谁。咱们在里面只放了一个 `g_pages`。以后咱们给进程申请物理页，都得来找同一个对象的 `take`。它从 `used_` 里面找到还没用的位置，把它标成已用的同时也给 `allocated_` 加一。只有当 `release` 确认地址确实是池里某个正在使用的页的开头，咱们才把对应的位置改回空闲，再从已用的页数里减掉一页。于是咱们要问池里还剩几页，连 `used_` 里的标记都不用重新数：

```cpp
[[nodiscard]] size_t available() const { return memory::kPageCount - allocated_; }
```

您在 `kernel/memory/pages.hpp` 里就能找到它，咱们不用再写一次。咱们在这里读不到固件用了多少内存，更别想拿它查 Ubuntu 里的空闲内存。您在 WSL 终端里敲的 `free` 会去读 Linux 的 `/proc/meminfo`。您看它把空闲的内存和估计还能供应用程序使用的内存分开列了出来，咱们这里却只问 `frames_` 里还有多少页是空闲的。<RefLink :id="1" preview="Linux 的 free 命令如何读取和解释内存统计。" />

## 给父进程添最后一个孩子

请您打开 `kernel/abi/syscall.hpp`。咱们把上回空着的 7 号补上，您在 `Call` 里就能看到连在一起的三个编号了：

```cpp
    kPs      = 6,
    kMem     = 7,
    kList    = 8,
```

请您再打开 `user/runtime/runtime.hpp`。咱们在 `Ps` 和 `List` 的声明之间添上这句：

```cpp
long Mem();
```

咱们接着打开同目录里的 `runtime.cpp`。您在同样的位置写下定义，用的还是 C++23：

```cpp
long Mem() {
    return rv64::Invoke(Call::kMem);
}
```

现在咱们到内核里接这个调用。请您打开 `kernel/core/dispatch.cpp`，咱们还在 `Kernel::system_call` 里改。您往下翻到处理 `kPs` 的分支，等看到了它的 `return;`，咱们就把新分支写在它和 `case Call::kList:` 之间。打印数字的 `Decimal` 和页池的头文件，原来关机前检查空闲页数时咱们就已经包含进来了。

```cpp
    case Call::kMem:
        Print("free pages: ");
        Decimal(Pages::self().available());
        Print("\n");
        args.first = 0;
        return;
```

请您看看最后写回的那个零。咱们把页数送到串口上去了，交回用户程序的只是这回调用成功的消息。要是您在用户程序里写 `long n = Mem();`，接着拿返回的数去算 `n * 4096`，结果就会一直是零。哪天真想在用户态画一条显示内存用量的进度条，咱们得改一改接口，让内核把算出来的页数交还给调用者。

请您新建 `user/commands/mem.cpp`。咱们还用上回写 `ps` 的办法，调用成功就让父进程收到孩子的退出码 0。

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    return Mem() < 0 ? 1 : 0;
}
```

接着请您打开 `cmake/rv64.cmake`。咱们在 `foreach(source IN ITEMS` 里找到 `mark`，紧挨着它添上刚写好的 `mem`。您对照一下改完的次序：

```cmake
            user/diagnostics/mark.cpp
            user/commands/mem.cpp
            user/diagnostics/parent.cpp
```

请您再打开 `user/diagnostics/parent.cpp`，找到 `Main` 里运行 `ls` 和 `ps` 的那个 `if`。咱们从这个 `if` 开始换，一直换到最后的 `return 0;`，函数末尾的右花括号留着。

```cpp
    if (!run_child("ls") || !run_child("ps") || !run_child("mem") || Spawn("missing") != -1) {
        return 1;
    }
    Print("directory ok\n");
    return 0;
```

前面三次您已经熟悉了，咱们每次都要求程序能启动，而且还能正常退出。最后这一次怎么偏要找一个压根不存在的 `missing` 呢？因为前面全都用的是目录里有的名字。假如咱们把 `find` 写成找不到名字就随手挑第一项，刚才的三次调用可都看不出毛病。笔者特意给它一个合格却没登记过的名字，看看 `Spawn` 给咱们的是不是 `-1`。

您要是把这里改成 `!run_child("missing")`，光看它的返回值可就分不清哪一步出了错。是咱们连进程都没能创建，还是创建出来的进程返回了错误的退出码？咱们要检查的恰好是创建那一步，所以直接看 `Spawn` 的返回值。等最后一次检查也通过了，您才会看见父进程打印 `directory ok`。

## 让测试把两次页数分开

请您打开 `test/boot.cmake`。咱们往下找到这句，连同它前面的内容都留着：

```cmake
    "test: both children exited"
```

咱们从下一行列程序名的地方开始，一直换到 `set(expected` 的右括号：

```cmake
    "busy hello ls mark mem parent ps test worker"
    "pid state name"
    "1 waiting parent"
    "running ps"
    "free pages:"
    "directory ok"
    "all processes reaped, free pages: 256")
```

咱们只要求中途有一次 `free pages:`，可关机以前的输出里不也有一样的字吗？假如删掉了 `Mem` 的打印，最后一行会不会替它把测试也过了？请您往下翻到核对输出的循环：

```cmake
foreach(event IN LISTS expected)
```

咱们每找到一个要查的字符串，脚本就把已经读过的部分去掉，接着从后面的内容里找下一个。要是一直等到关机的消息才碰见 `free pages:`，接下来可就找不到 `directory ok` 了。

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-10 -G Ninja -DBUILD_TESTING=ON
cmake --build build-10 --target check
tail -n 7 build-10/kernel.elf.serial.log
```

您在 Ubuntu 24.04 里用的是第一站配好的 LLVM 20。笔者另外用 Clang 和 LLD 23.1.7 也跑了一遍，两边的五项本地测试和两项启动测试都通过了。您用的 CTest 版本不同，最后的统计消息可能略有出入。咱们看七项是不是都通过了，再来读普通内核的串口文件：

```text
busy hello ls mark mem parent ps test worker
pid state name
1 waiting parent
8 running ps
free pages: 236
directory ok
all processes reaped, free pages: 256
```

要是您能看见 `running ps` 却没见到中间的页数，咱们往上找 `ls` 的输出，确认里面有了 `mem`，再去找对应的 `case Call::kMem`。如果中间的页数有了，您却在后面看到了这句报错呢？

```text
panic: initial process failed
```

请您检查 `args.first` 有没有写回零，以及最后一次 `Spawn` 是不是把判断条件写反了。

## 二十页到底怎么用掉的

咱们刚才读到 `running ps` 的时候，表里另外一个进程是等着孩子退出的 `parent`。可是父进程启动 `mem` 之前已经等到了 `ps` 的退出码，所以等到 `available()` 真正执行，刚才占着位置的 `ps` 已经把页归还了。这时候咱们要算的是 `parent` 和 `mem` 两份地址空间。

请您在 Ubuntu 里分别读两个程序的 ELF 程序头。您别急着用 `ls -l` 看文件一共多大，咱们第五站装入程序的时候，只给要装入的段分了页，文件头和段之间的空隙可不一定一起装了进去。<RefLink :id="2" preview="ELF 的 PT_LOAD 用 p_memsz 描述装入后需要的内存大小。" />

```bash
llvm-readelf -lW build-10/kernel-programs/parent.elf
llvm-readelf -lW build-10/kernel-programs/mem.elf
```

笔者把两次输出中的 `LOAD` 按命令执行的顺序放在一起，您主要看 `VirtAddr` 和 `MemSiz` 两列。

```text
Type   Offset   VirtAddr           PhysAddr           FileSiz  MemSiz   Flg Align
LOAD   0x001000 0x0000000000010000 0x0000000000010000 0x000265 0x000265 R E 0x1000
LOAD   0x001000 0x0000000000010000 0x0000000000010000 0x00005c 0x00005c R E 0x1000
```

您看两个程序都只有一个要装入的段，两者的起始地址也都是 `0x10000`。咱们再看 `MemSiz`，`parent` 用了 `0x265` 字节，而 `mem` 只用了 `0x5c` 字节。两个段都没超过一页的大小 `0x1000`。

请您打开 `kernel/process/load.cpp`。咱们能让 `map_segment` 只申请 92 字节吗？咱们得整页整页地申请，所以 `mem` 哪怕只有 92 字节也得占一页。算上放程序的这一页，再加上 `map_stack` 给用户栈要的四页，到这里一个进程就占了五页。

咱们算到这里才十页呀？咱们把虚拟地址写在纸上很容易，处理器要从 `0x10000` 找到装着指令的那一页，可还得沿着咱们建好的页表去找。页表本身也是从这个池里拿的。请您打开 `kernel/memory/space.cpp`，看看 `Space::create` 一开始拿了几页。等走到 `Space::walk` 的时候，咱们再数它多要了几页。

刚进 `create` 的时候，咱们申请了一页做根页表，又申请了一页叫 `supervisor`，在里面写好内核用的映射。这里映射的内核代码和数据已经在内存里了，咱们不用另外复制一份内核，可两张表的确各占了一页。

等映射用户程序的 `0x10000`，咱们从根页表里走的是另外一项。这一项下面的两级页表都还没建，所以 `walk` 既要申请中间那一级用的一页，还得申请最下面那一级用的一页。现在从池里拿出来专门放页表的已经有四页了。

轮到映射用户栈的时候，您看 `kUserTop` 是 `0x800000`，往下的四页从 `0x7fc000` 开始。程序和栈都还在低地址的第一个 1 GiB 里，咱们可以接着用刚才分给用户的中间表。可最下面的一张表只能管 512 个 4096 字节的页，加起来才到 2 MiB 呀。`0x10000` 在开头的 2 MiB 里，而栈在 6 MiB 到 8 MiB 之间，咱们得在中间表的另一项下面再接一张表。这样就有了第五页。

现在您再加一次，一个进程放程序和栈用了五页，放页表又用了五页。两个进程各用了十页，`256 - 10 - 10` 正好就是咱们读到的 236。至于目录里借来的九份 ELF，打包时就跟内核放在了一起，咱们并没有在 `mount` 里挨个找 `Pages::take()` 再要一份空间。

::: warning
请您不要把中途必须剩 236 页写进测试。哪天父进程的程序段长过一页，或者多了一个要装入的段，咱们就得按新的程序头重新算。不过最后的 256 是咱们要求全部归还的页数。要是您看见 `panic: leaked frames`，可不能把测试里的数字改小，得回去查退出时的 `space.reset()` 和页表的回收。
:::

## 不启动新程序，直接问一次试试

笔者还想让您把刚才算出来的十页单独量一回。咱们在实验目录留个副本，如果您以前用过下面的目录名，就请换个没用过的名字。

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/mem-parent && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/mem-parent/
cd ~/cppos-lab/lab/mem-parent
pwd
nano user/diagnostics/parent.cpp
```

请您在副本里找到刚才那段运行 `ls` 的 `if`，咱们在它前面插入下面几行。接着您往下找到打印 `directory ok` 的那句 `Print`，在它前面也放一份相同的代码。中间的 `run_child("mem")` 不动，咱们要留着它作比较。

```cpp
    if (Mem() != 0) {
        return 1;
    }
```

```bash
cd ~/cppos-lab/lab/mem-parent
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-10 -G Ninja -DBUILD_TESTING=ON
cmake --build build-10 --target check
grep -a 'free pages:' build-10/kernel.elf.serial.log
```

笔者在普通内核里读到的是：

```text
free pages: 246
free pages: 236
free pages: 246
all processes reaped, free pages: 256
```

这回您不用猜 `mem` 有没有占页了。父进程亲自调用 `Mem()` 的时候，咱们只从用户态进了一趟内核，所以没有新进程来分走空闲页。中间多启动了一个孩子，空闲页就从 246 减到了 236。等孩子退出了，父进程又试了一次找不到的 `missing`。您看它回来亲自问的那一回，刚才那十页已经回来了。等父进程也退出了，内核才读到最后的 256。

咱们敲 `cd ~/cppos-lab/mine` 回到自己的工程。现在您能在目录里找到一个叫 `hello` 的程序，可要是想把刚才读出来的 `236` 存成一个叫 `result` 的文件，咱们连一块负责保存文件内容的地方都没有。到了[下一站读写自己的文件](../ch11-files/index.md)，咱们再来解决这个问题，顺便试试把文件取名叫 `hello` 会怎么样。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="procps-ng" title="free(1) — display amount of free and used memory in the system" url="https://man7.org/linux/man-pages/man1/free.1.html" />
<ReferenceItem :id="2" author="System V ABI" title="ELF Object File Format: Program Loading" url="https://gabi.xinuos.com/elf/07-pheader.html" />
</ReferenceCard>
