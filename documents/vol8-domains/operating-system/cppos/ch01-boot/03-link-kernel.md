---
title: "把内核链接起来，用 GDB 停在第一条指令上"
description: "给 RISC-V 内核写一条跳回原地的指令，借助链接脚本把它放在 0x80200000。用 GDB 跟到这个地址，再改动 ELF 入口，看看 OpenSBI 把处理器送到了哪里。"
chapter: 1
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

# 把内核链接起来，用 GDB 停在第一条指令上

假如咱们写的内核一进来就陷入了死循环，您怎么知道它跑起来了？

您要是说在循环前面打印一句话，笔者也想这么干。可惜咱们[上回用 Clang 编译出来的](./02-cross-compile.md)只有一个空空的 `KernelMain`，连调用它的代码都还没写，更不用说往屏幕上打字了。倒是有个办法，咱们让处理器执行到内核的第一条指令就停下来，看看它打算干什么。等它执行完了，咱们再看看它跑到哪里去了。

咱们就在 WSL2 的 Ubuntu 24.04 里接着写。今天用到的汇编指令只有一条，等链接器 LLD 给它安排好了地址，咱们就用 QEMU 启动虚拟机。至于怎么让处理器停下来，您还记得[头一回跑参考工程](./01-first-boot.md)时装的 `gdb-multiarch` 吗？今天咱们就用这个能调试多种处理器的 GDB。

## 写一条跳回原地的指令

您打开 Ubuntu 终端，回到上回自己建的工程里。咱们用 `ls` 确认原来的文件还在，再用 `mkdir -p` 把放头文件和链接脚本的目录建好。加了 `-p`，缺了中间的 `kernel` 目录也能一并建好。

```bash
cd ~/cppos-lab/mine
ls CMakeLists.txt cmake/compiler.cmake cmake/rv64.cmake boot/kernel.cpp
```

要是 `ls` 没列全上面的文件，请您回到上一篇补齐手写工程。别把 `reference` 里的文件复制过来，里面已经有能打印和关机的代码了。咱们要新建的是 `boot/boot.S`，末尾用大写的 `S`。

```bash
mkdir -p kernel/memory scripts
nano boot/boot.S
```

请您在 nano 里写下四行：

```asm
.section .text.boot,"ax"
.global _start
_start:
    j _start
```

您按 `Ctrl+O`，回车确认了文件名再按 `Ctrl+X`，就回到了终端。往后每次用 nano 写完了文件，咱们都这么保存退出。

写了四行，处理器要执行的居然只有最后一行。您把 `j` 读成英文的 jump 就好，跳到哪里去呢？跳到 `_start`。咱们往上找，带冒号的 `_start:` 给紧跟着它的指令所在的位置起了个名字，汇编里管这样的名字叫标号。紧跟着它的指令恰好就是 `j _start`，所以跳完了还是它自己。

那开头的两行又是给谁看的呢？把汇编翻译成机器指令的工具叫汇编器。咱们在第一行让汇编器把指令放进目标文件里名为 `.text.boot` 的节。后面还带了两个字母，`a` 表示这个节在运行时得有自己的内存空间，`x` 表示里面放的是可执行的指令。第二行的 `.global` 让链接器在这个目标文件外面也能找到 `_start`。

您不妨再找一遍，四行里面哪里写了 `_start` 的地址？连个数字都没有。等一会儿您却可以用 `0x80200000` 找到它，这就要请链接器来帮忙了。

## 怎么选的 0x80200000

咱们把虚拟机内存里的每个字节编个号，这个编号就是地址。以 `0x` 开头的数用十六进制表示，您把 `0x80200000` 加上一个字节，就到了 `0x80200001`。这里说的都是 QEMU 模拟出来的电脑里的地址，跟您在 Ubuntu 里把文件存在哪个目录没关系。

您还记得启动参考工程时，内核打字之前是谁在打字吗？咱们用的固件 OpenSBI 已经占了一部分内存。您一会儿在终端里能找到笔者摘出来的两行：

```text
Firmware Base               : 0x80000000
Firmware Size               : 321 KB
```

咱们沿用参考工程的安排，给固件留了 `0x200000` 字节的地方。您按每 MiB 等于 1024 × 1024 字节来算，咱们一共留了 2 MiB。您从 `0x80000000` 往后数这么远，恰好到了 `0x80200000`。笔者在这里安排内核的代码，再往后留出同样大小的一段地方，到了 `0x80400000` 才开始放可写的数据。换了虚拟机或者固件，咱们可就得重新检查内存够不够用了。

### 一个地址要写几遍

要是咱们在 C++ 里写一次 `0x80200000`，在链接器用的脚本里又写了一次，改地址的时候只改了其中一个怎么办？笔者宁愿只写一次。咱们新建 `kernel/memory/page_config.h`，把两边都会用到的数放到一起。

```bash
nano kernel/memory/page_config.h
```

```cpp
#pragma once

#ifdef __cplusplus
#    include <stddef.h>
#    include <stdint.h>

namespace memory {
#    define CPPOS_LAYOUT(type, name, value) inline constexpr type name = (value)
#else
#    define CPPOS_LAYOUT(type, name, value) PROVIDE(name = (value))
#endif

// C++ 使用带类型的常量，链接脚本使用同名符号。
CPPOS_LAYOUT(size_t, kPageSize, 4096);
CPPOS_LAYOUT(size_t, kStackAlignment, 16);
CPPOS_LAYOUT(uintptr_t, kKernelText, 0x80200000);
CPPOS_LAYOUT(size_t, kKernelRegion, 0x200000);
CPPOS_LAYOUT(uintptr_t, kKernelData, kKernelText + kKernelRegion);
CPPOS_LAYOUT(size_t, kKernelStack, 0x10000);
#undef CPPOS_LAYOUT

#ifdef __cplusplus

static_assert(kKernelText % kKernelRegion == 0);
static_assert(kKernelStack % kStackAlignment == 0);
}
#endif
```

如果您头一回见到带参数的宏，咱们就拿中间写着 `kKernelText` 的一行来试试。`#define` 后面那对括号里写了三个名字，咱们把 `uintptr_t` 代进 `type` 的位置，把 `kKernelText` 和 `0x80200000` 分别代进 `name` 和 `value` 的位置。到底代进哪个 `#define` 呢？得看咱们让 Clang 按什么语言读这个文件了。

咱们让 Clang 按 C++23 来读。下面的命令只做预处理，也就是展开头文件和宏的那一步。`-include` 指定了要读的头文件，`/dev/null` 在这里给咱们充当空的源文件。因为头文件里还包含了别的头文件，您用竖线 `|` 把输出交给 `grep`，让它只显示含有 `kKernelText` 的行。

```bash
clang++ --target=riscv64-unknown-elf -std=c++23 -ffreestanding -E -P -x c++ -include kernel/memory/page_config.h /dev/null | grep kKernelText
```

```text
inline constexpr uintptr_t kKernelText = (0x80200000);
inline constexpr uintptr_t kKernelData = (kKernelText + kKernelRegion);
static_assert(kKernelText % kKernelRegion == 0);
```

您看，Clang 在 C++ 模式下定义了 `__cplusplus`，所以走了 `#ifdef` 下面的分支。将来咱们在 C++ 里包含这个头文件，就能用 `memory::kKernelText` 这个带类型的常量了。这里咱们用无符号整数类型 `uintptr_t` 存放地址，用 `size_t` 表示一块内存的大小。您看输出末尾的 `static_assert`，咱们要求代码的起始地址 `kKernelText` 除以 `kKernelRegion` 的余数为零。那头文件里检查栈大小是不是 16 的整数倍的那句呢？因为那一行里没有 `kKernelText`，刚才咱们用 `grep` 的时候就把它滤掉了。上面的命令只做了预处理，咱们还没让编译器执行检查。

### 让链接器把启动代码放在开头

链接器不懂 C++ 的 `namespace`，咱们稍后换个方式展开同一个头文件。现在请您新建 `scripts/kernel.ld`，写下完整的链接脚本，也就是告诉 LLD 该怎么安排各个节的文件。

```bash
nano scripts/kernel.ld
```

```text
#include "kernel/memory/page_config.h"

OUTPUT_ARCH(riscv)
ENTRY(_start)
SECTIONS {
    . = kKernelText;
    .text : { KEEP(*(.text.boot)) *(.text .text.*) }
    .rodata : { *(.rodata .rodata.* .srodata*) }
    ASSERT(. <= kKernelData, "kernel text exceeds its mapping")
    . = kKernelData;
    .data : { *(.data .data.* .sdata*) }
    .init_array : { KEEP(*(.init_array*)) }
    ASSERT(SIZEOF(.init_array) == 0, "kernel requires constant initialization")
    .bss (NOLOAD) : ALIGN(kPageSize) {
        bss_begin = .;
        *(.bss .bss.* .sbss* COMMON)
        . = ALIGN(kStackAlignment);
        bss_end = .;
        . += kKernelStack;
        stack_top = .;
    }
    ASSERT(stack_top <= kKernelData + kKernelRegion, "kernel data exceeds its mapping")
}
```

笔者建议您从 `SECTIONS` 下面那个孤零零的点读起。这个点表示链接器当前排到了哪个地址，咱们给它赋了 `kKernelText` 的值。紧接着就轮到安排输出文件里的 `.text` 节了。大括号里面的 `*(.text.boot)` 表示从所有输入文件里找名叫 `.text.boot` 的节。您刚才写的四行汇编里，第一行起的名字在这里用上了。

后面的 `*(.text .text.*)` 也能匹配 `.text.boot`，怎么咱们还专门把它写到了前面呢？因为前面已经挑走了放启动指令的节，后面才轮到其他的代码。要是全混到了一起，排在开头的说不定就成了某个普通函数。至于包在外面的 `KEEP`，咱们一会儿要让链接器丢掉用不到的节，写上 `KEEP` 就明确要求它留下启动代码所在的节。排列的次序和要不要保留，您可以分开看。<RefLink :id="1" preview="链接器清理未用节时 KEEP 的作用" />

您回头再看 `ENTRY(_start)`，咱们让链接器把 `_start` 的地址写进可执行文件头的入口栏。这个数之所以是 `0x80200000`，是因为咱们已经把 `_start` 放在了从这个地址开始的 `.text` 最前面。要是您只改 `ENTRY` 括号里的名字，代码会不会跟着换位置呢？文末咱们有个小实验。<RefLink :id="2" preview="如何指定可执行文件的入口符号" />

咱们把只读的数据放在代码后面的 `.rodata` 里。您要是写了太多代码和只读数据，排到的地址已经越过了 `kKernelData`，就过不了第一个 `ASSERT` 的检查。脚本末尾的 `ASSERT` 也干了类似的事，防止可写数据和栈超出咱们划给它们的范围。

到了 `kKernelData`，咱们用 `.data` 放需要带着初值装进内存的可写数据。再往下的 `.init_array` 可以存放启动时要调用的初始化函数的地址。眼下咱们连 `KernelMain` 都还没调用，哪有人负责调用它们呢？所以笔者让链接器把这些条目都留下来，检查它们合起来占了几个字节。只要占了空间，链接的时候就会报错了。

您往后看 `.bss`，咱们给需要清零的变量和函数调用要用的栈都留了地方。`ALIGN(kPageSize)` 要求整个节从 4096 的整数倍地址开始，`bss_begin` 记下了待清零区域的起点。放好了变量以后，咱们把地址向上凑到 16 的整数倍，用 `bss_end` 记下第一个不用清零的地址。然后咱们又把点向后挪了 `0x10000` 字节，给栈留了 64 KiB，末尾的地址就叫 `stack_top`。

这么一来，咱们的内核明明只有一条指令，难道文件里还要跟着 64 KiB 的零吗？您留意一下 `.bss` 旁边的 `NOLOAD`。LLD 会把它做成一个只占内存空间、不在文件里存放相应数据的节。等会儿咱们用工具量一量。<RefLink :id="3" preview="LLD 对链接脚本中 NOLOAD 的处理" />

## 让 CMake 把目标文件链接起来

上回咱们在 `cmake/rv64.cmake` 里配好了编译选项，今天轮到链接选项了。请您打开原文件，把光标移到文件末尾的空行。下面的内容只追加一次，原来的 `add_library` 和编译选项都留着。

```bash
nano cmake/rv64.cmake
```

```cmake
find_program(CPPOS_LLD ld.lld REQUIRED)
target_link_options(rv64 INTERFACE ${isa} -nostdlib "-fuse-ld=${CPPOS_LLD}" -Wl,--gc-sections)

# 地址常量由 C++ 和链接脚本共用。修改头文件也要重新生成脚本并链接。
set(script "${PROJECT_BINARY_DIR}/kernel.ld")
add_custom_command(OUTPUT "${script}"
    COMMAND "${CMAKE_ASM_COMPILER}" -E -P -x assembler-with-cpp
        "-I${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/scripts/kernel.ld" -o "${script}"
    DEPENDS scripts/kernel.ld kernel/memory/page_config.h
    VERBATIM)
add_custom_target(linker_script DEPENDS "${script}")

function(cppos_image target)
    add_executable(${target}
        boot/boot.S
        boot/kernel.cpp)
    target_link_libraries(${target} PRIVATE rv64)
    target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${ARGN}>")
    add_dependencies(${target} linker_script)
    target_link_options(${target} PRIVATE "-Wl,-T,${script}")
    set_target_properties(${target} PROPERTIES LINK_DEPENDS "${script}" SUFFIX .elf)
endfunction()
```

咱们依旧请 `clang++` 来组织最后的链接。`-nostdlib` 让它别带上默认的启动文件和标准库，`-fuse-ld` 指定了刚才用 `find_program` 找到的 LLD。您看到 `-Wl,` 开头的选项，就知道后面的内容是要转交给链接器的了。上面传了 `--gc-sections` 来清理用不到的节，下面又传了 `-T` 和链接脚本的路径。

不过咱们交给链接器的到底是哪个 `kernel.ld` 呢？您顺着 `script` 往上找，`PROJECT_BINARY_DIR` 是咱们选的构建目录 `build`。中间那段 `add_custom_command` 用 Clang 读入了源码目录下的 `scripts/kernel.ld`，把预处理的结果写到了 `build/kernel.ld`。

刚才咱们读 C++ 头文件时也用过 `-E` 和 `-P`。前者让 Clang 做完预处理就停了，后者去掉的是输出里标明源文件和行号的文字。不同的地方在 `-x assembler-with-cpp`，咱们借用了处理汇编源文件时用的预处理器。`-I` 给了查找头文件的起点。因为处理汇编时的 Clang 没有定义 `__cplusplus`，所以轮到 `#else` 里的 `PROVIDE` 了。

光交代怎么生成脚本还不够。假如您明天只改了头文件里的地址，谁通知 Ninja 重新链接呢？`DEPENDS` 列出了生成脚本要读的两个文件，改了其中任意一个都要重新生成脚本。`add_dependencies` 让咱们构建内核时等 `linker_script` 准备好，`LINK_DEPENDS` 又让生成的脚本有了变化时重新链接。

末尾咱们写了个 CMake 函数 `cppos_image`。一会儿传进去的名字是 `kernel`，于是 `add_executable` 就有了名叫 `kernel` 的目标，用的源文件正好是刚写的汇编和上回的 C++。咱们通过 `rv64` 把前面配的编译和链接选项都用上了。要是调用函数时还传了额外参数，`ARGN` 那一行会把它们交给 C++ 的编译器。今天咱们只传目标名，成品加上 `.elf` 后缀就叫 `kernel.elf` 了。

接下来咱们新建 `cmake/qemu.cmake`。因为调试时要给 QEMU 传的参数有点多，笔者索性把命令也写进了工程里。

```bash
nano cmake/qemu.cmake
```

```cmake
find_program(CPPOS_QEMU qemu-system-riscv64 REQUIRED)
set(CPPOS_SBI default CACHE STRING "OpenSBI 固件路径或 default")
set(machine "${CPPOS_QEMU}" -machine virt -m 128M -smp 1 -bios "${CPPOS_SBI}"
    -display none -serial stdio -monitor none -nic none -no-reboot)

add_custom_target(run
    COMMAND ${machine} -kernel $<TARGET_FILE:kernel>
    DEPENDS kernel USES_TERMINAL VERBATIM)
add_custom_target(debug
    COMMAND ${machine} -kernel $<TARGET_FILE:kernel> -S -gdb tcp:127.0.0.1:1234
    DEPENDS kernel USES_TERMINAL VERBATIM)
```

咱们用 `-machine virt` 选了 QEMU 里的一款虚拟开发板，给它配了 128 MiB 内存和一个处理器核心。`-bios default` 选用随 QEMU 提供的默认固件，`-serial stdio` 让您在当前终端里看到串口输出。咱们还关掉了图形显示、监视器和网卡，用 `-no-reboot` 禁止了虚拟机重启。

您比较一下 `run` 和 `debug` 的命令。两边 `-kernel` 后面跟的都是 CMake 查到的 `kernel.elf` 路径。不过 `debug` 多了大写的 `-S`，虚拟机启动时处理器就暂停了。`-gdb` 后面写了本机地址 `127.0.0.1` 和端口 `1234`，一会儿咱们从另一个终端连到这里。<RefLink :id="4" preview="QEMU 怎样暂停虚拟机并等待 GDB 连接" />

现在请您打开工程顶层的 `CMakeLists.txt`，把文件里的内容整份换成下面几行。旧的 `kernel_objects` 目标可以去掉了，编译目标文件的活儿已经交给了 `cppos_image(kernel)`。咱们不用改 `cmake/compiler.cmake` 和 `boot/kernel.cpp`。

```bash
nano CMakeLists.txt
```

```cmake
cmake_minimum_required(VERSION 3.22)
set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/compiler.cmake")
project(cppos LANGUAGES CXX ASM)

include(cmake/rv64.cmake)
cppos_image(kernel)
include(cmake/qemu.cmake)
```

咱们在手写工程里重新配置并构建。要是中途报了错，您可以把出错的文件和上面的代码核对一下，改完再执行同样的命令。等两条命令都成功了，咱们就能用 `head` 读到生成的脚本开头六行了。

```bash
cd ~/cppos-lab/mine
cmake -S . -B build -G Ninja
cmake --build build
head -n 6 build/kernel.ld
```

```text
PROVIDE(kPageSize = (4096));
PROVIDE(kStackAlignment = (16));
PROVIDE(kKernelText = (0x80200000));
PROVIDE(kKernelRegion = (0x200000));
PROVIDE(kKernelData = (kKernelText + kKernelRegion));
PROVIDE(kKernelStack = (0x10000));
```

刚才咱们在 C++ 里见到的 `inline constexpr` 到哪里去了？现在同一个宏展开成了 `PROVIDE`，用到了某个名字而参与链接的目标文件又没给出定义时，链接器就用这里给的值。您以后要改配置，请改头文件里的数字。要是改了 `build/kernel.ld`，下回重新生成脚本的时候就给盖过去了。<RefLink :id="5" preview="链接脚本中 PROVIDE 定义符号的条件" />

## 文件里只有四个字节吗

咱们已经有了 `build/kernel.elf`。ELF 是可执行文件和目标文件都能用的一种文件格式，里面除了机器指令还记录着怎么装载程序。您用 `llvm-readelf` 读一读，`-h` 看的是文件头，`-l` 看的是给装载程序用的程序头表（小写字母 L）。

```bash
llvm-readelf -h -l build/kernel.elf
```

您在文件头里可以找到下面几行。上回咱们编出来的是还等着链接的目标文件，今天类型变成了 `EXEC`，入口栏里也有了 `_start` 的地址。

```text
  Type:                              EXEC (Executable file)
  Machine:                           RISC-V
  Version:                           0x1
  Entry point address:               0x80200000
```

咱们接着找 `Program Headers`。链接时咱们把放指令的节叫 `.text`，装载时 QEMU 需要知道的却是从文件的什么位置取多少个字节，往内存的什么地址放。下面以 `LOAD` 打头的每行记录都描述了一个可装载段（segment）。咱们可以把好几个节放进同一个段里。<RefLink :id="6" preview="ELF 的可装载段和文件、内存大小" />

```text
Program Headers:
  Type           Offset   VirtAddr           PhysAddr           FileSiz  MemSiz   Flg Align
  LOAD           0x001000 0x0000000080200000 0x0000000080200000 0x000004 0x000004 R E 0x1000
  LOAD           0x002000 0x0000000080400000 0x0000000080400000 0x000000 0x010000 RW  0x1000
```

您从第一行 `LOAD` 的 `Offset` 读起。离文件开头 `0x1000` 字节的地方有多长一段内容要搬呢？`FileSiz` 写了 4，表示从文件里取 4 个字节的内容。您再看 `MemSiz`，放进内存以后也只占了 4 个字节。`VirtAddr` 是程序使用的虚拟地址，`PhysAddr` 是内存里的物理地址。咱们还没做地址转换，您读到的两个数都是 `0x80200000`。后面的 `R E` 表示这个段标成了可读、可执行。

第二个段就有意思了。您看 `RW`，咱们给可读写的内存留了 `0x10000` 字节，偏偏 `FileSiz` 是零。您往下翻到 `Section to Segment mapping`，就能找到第一个段里的 `.text` 和第二个段里的 `.bss`。刚才脚本里预留的栈确实占了内存，文件里却省掉了那一大串零。至于内核自己有没有执行过清零的指令，咱们单凭程序头表可看不出来。

咱们可还有个 `KernelMain` 呢。四个字节放了一条跳转指令，C++ 函数放哪儿了？请您用 `llvm-nm` 按数值从小到大的顺序列出符号。最后咱们还要做一次反汇编，也就是用 `llvm-objdump -d` 把文件里的机器指令翻译回汇编。

```bash
llvm-nm -n build/CMakeFiles/kernel.dir/boot/kernel.cpp.obj
llvm-nm -n build/kernel.elf
llvm-objdump -d build/kernel.elf
```

第一条命令查的是 C++ 目标文件，您能在里面找到它。左边的零表示函数在所属节内的偏移，咱们还不能把它当成函数运行时的地址。

```text
0000000000000000 T KernelMain
```

再翻到第二条命令列出的符号。笔者把链接后的结果全贴在这里了，您找得到 `KernelMain` 吗？

```text
0000000000000010 A kStackAlignment
0000000000001000 A kPageSize
0000000000010000 A kKernelStack
0000000000200000 A kKernelRegion
0000000080200000 T _start
0000000080200000 A kKernelText
0000000080400000 B bss_begin
0000000080400000 B bss_end
0000000080400000 A kKernelData
0000000080410000 B stack_top
```

上回咱们给 Clang 加了 `-ffunction-sections`，让它把函数分别放在各自的节里。今天链接时又开了 `--gc-sections`。您从入口 `_start` 往下找，唯一的指令只引用了它自己。咱们既没有引用 `KernelMain`，也没给它的节写 `KEEP`。所以链接器把整个函数所在的节都去掉了。第三条命令的结果里也只剩下了这么一条指令：

```text
Disassembly of section .text:

0000000080200000 <_start>:
80200000: 0000006f     	j	0x80200000 <_start>
```

您把冒号左边的地址和 `j` 右边的地址对一下，再看看中间的 `0000006f`。咱们用两个十六进制数字表示一个字节，这里的八个数字对应的正好是 `FileSiz` 里的四个字节。不过整个 ELF 文件可远远不止四个字节，光是文件头和程序头表也要占地方的。

## 让处理器走一步

咱们从头到尾读的都是文件。等 QEMU 启动了虚拟机，处理器真的能走到 `0x80200000` 吗？现在请您打开同一个 WSL2 发行版的两个 Ubuntu 终端。

### 第一个窗口里启动 QEMU

```bash
cd ~/cppos-lab/mine
cmake --build build --target debug
```

命令敲完了，您可能既没见到 OpenSBI 打字，也没等到 Bash 的提示符。就让它等着吧。咱们给 `debug` 加了 `-S`，处理器连开机后的第一条指令都没执行。要是您反倒看到了 `Address already in use`，那就得检查一下上次调试开的 QEMU 是不是还占着 `1234` 端口了。

### 第二个窗口里连上处理器

请您在第二个窗口的 Bash 里敲下面两行。`-q` 省去了 GDB 开头的一大段介绍，咱们把同一个 `kernel.elf` 交给 GDB，是为了让它知道 `_start` 在哪里、对应哪一行源码。装载内核的工作 QEMU 已经做了。

```bash
cd ~/cppos-lab/mine
gdb-multiarch -q build/kernel.elf
```

等您看到 `(gdb)`，接下来敲的就是给调试器的命令了。每行敲完了按回车，等 `(gdb)` 再次出现了再敲下一行。咱们用 `target remote` 连到第一个窗口里 QEMU 留给调试器的端口。

```text
target remote 127.0.0.1:1234
```

```text
0x0000000000001000 in ?? ()
```

怎么才到 `0x1000`？您刚才在 `Offset` 那一栏也见过 `0x1000`，不过眼前这个数是处理器刚复位时的地址。咱们还在虚拟机的启动代码里。GDB 在咱们给它的内核文件里找不到这个地址对应的函数名，所以显示了两个问号。

处理器里用来存数的小块地方叫寄存器。咱们现在要查的是程序计数器（program counter）的值，GDB 里用的名字叫 `pc`。处理器停着的时候，咱们读它就知道即将执行哪儿的指令了。您在 GDB 里给寄存器名加个 `$`，再用 `x/i` 把这个地址上的内容按指令读出来。

```text
x/i $pc
```

```text
=> 0x1000:	auipc	t0,0x0
```

`=>` 指着的就是将要执行的指令，咱们暂时用不着去学 `auipc`。要是启动代码里的每条指令都得敲一次回车，等到固件的字全打完，您得敲多少次回车呢？咱们不妨告诉 GDB，等处理器走到 `_start` 的时候再停下来。这个让程序停下来的位置就叫断点。

```text
tbreak *_start
```

`tbreak` 设的是命中过一次就自动删除的临时断点。咱们在名字前面加了 `*`，指定的就是 `_start` 本身的地址。等您看到 GDB 报出了 `0x80200000`，再敲下面的命令让处理器继续运行。

```text
continue
```

这回请您回到第一个窗口看一眼。刚才还安安静静的终端里，OpenSBI 已经打完了一大段字。您可以往上翻到 `Firmware Base` 看看固件放在了哪里，再往下找它准备把处理器交给内核时用的地址和运行模式：

```text
Domain0 Next Address        : 0x0000000080200000
Domain0 Next Arg1           : 0x0000000087e00000
Domain0 Next Mode           : S-mode
```

咱们的内核将在主管态（S 模式）运行，对应的就是最后一行的 `S-mode`。OpenSBI 打印的是它准备跳去的地址。要知道处理器到了没有，请您回到第二个窗口。GDB 应当已经停在了 `boot/boot.S` 的第 4 行。咱们再查一下当前指令和寄存器的值。

```text
x/i $pc
info registers pc sp
```

```text
=> 0x80200000 <_start>:	j	0x80200000 <_start>
pc             0x80200000	0x80200000 <_start>
sp             0x80045e30	0x80045e30
```

您对照一下刚才的反汇编，现在 GDB 从虚拟机内存里读到的也是同一条跳转指令了。顺带咱们还查了栈指针 `sp`，函数调用时要靠它找到栈的位置。笔者这里读到的是 `0x80045e30`，您那儿的值可能不同。链接脚本算出来的 `stack_top` 明明是 `0x80410000`，怎么 `sp` 不指向栈顶呢？因为咱们还没写过一行给 `sp` 赋值的代码。

现在请您猜猜，执行一条四字节的指令以后，`pc` 会变成 `0x80200004` 吗？咱们用 `stepi` 让处理器只执行一条机器指令就停下来，然后再查一次 `pc` 的值。

```text
stepi
info registers pc
```

```text
4	    j _start
pc             0x80200000	0x80200000 <_start>
```

您瞧，显示的居然还是第 4 行。刚才咱们用的是临时断点，到达 `_start` 时它就已经删掉了。您再敲一遍 `stepi` 和 `info registers pc` 试试，每次执行 `j` 都跳回了自己所在的地址。刚开机的时候屏幕上没动静，处理器停在了 `0x1000`。现在咱们写的内核也没打一个字，可咱们已经亲手让它执行了跳转指令。

### 退出以后怎么再来一遍

要是您不小心又敲了 `continue`，这回可没有断点让它停下来了。您在第二个窗口按 `Ctrl+C`，等 GDB 的提示符重新出现了，咱们就可以结束虚拟机了。要是您本来就停在 `(gdb)` 下，直接敲下面的命令就好。

```text
kill
```

等 GDB 问您要不要结束调试的程序，您输入 `y` 再回车。等 `(gdb)` 出现了，咱们再退出调试器。

```text
quit
```

第一个窗口里可能会显示调试器终止了 QEMU，或者构建命令中断了。等两个窗口都回到了 Bash，您就可以改源码了。想重来一遍的话，咱们在第一个窗口重新运行 `cmake --build build --target debug`。等 QEMU 启动了，您在第二个窗口重新打开 `gdb-multiarch -q build/kernel.elf`。用 `target remote 127.0.0.1:1234` 连上了以后，还得重新设置断点才能让它停在想看的地方。

## 可选实验：只改 ENTRY，处理器会从哪里进内核

刚才咱们从 ELF 文件头读到了 `0x80200000`，从第一个 `LOAD` 里读到了 `0x80200000`，固件和调试器报的也是这个数。光看这样的结果，您能断定 QEMU 用了文件头里的入口地址吗？

咱们得让两个地址不一样才好判断。笔者这回用的是[第一次启动过的参考工程](./01-first-boot.md)，因为它的汇编里已经有了调用 `KernelMain` 的代码，两个名字都能在链接后的文件里找到。请您确认上次改成 `return` 的地方已经恢复，两个窗口里的调试也结束了，咱们另建一个副本来做实验。

::: warning 请把实验和手写的内核分开
下面请您只编辑 `~/cppos-lab/lab/entry` 里的文件。要是 `mkdir` 提示已经有了 `entry`，请您停下来改用一个新的目录名，两个窗口里出现的 `lab/entry` 也一起改掉。咱们不往旧目录里覆盖文件。
:::

您在第一个窗口的 Bash 里新建实验目录。`mkdir -p` 允许咱们沿用已有的 `lab`，接下来的 `mkdir` 则要求 `entry` 是新建的。

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/entry
```

等目录建好了，咱们只复制参考工程里的源码、脚本和配置。旧的 `build` 里存着原工程的路径，您别把它带过来。

```bash
cd ~/cppos-lab/reference
cp -r CMakeLists.txt boot cmake kernel scripts test ~/cppos-lab/lab/entry/
cd ~/cppos-lab/lab/entry
nano scripts/kernel.ld
```

请您把 `ENTRY(_start)` 单独一行换成下面的内容。包括 `KEEP(*(.text.boot))` 在内的其他代码全部保留。

```text
ENTRY(KernelMain)
```

文件保存好了，咱们在第一个窗口里编译副本。您可以用 `diff` 把两个脚本拿来比较，确认只有入口那行变了。

```bash
cd ~/cppos-lab/lab/entry
diff ~/cppos-lab/reference/scripts/kernel.ld scripts/kernel.ld
cmake -S . -B build -G Ninja
cmake --build build
llvm-readelf -h -l build/kernel.elf
llvm-nm -n build/kernel.elf
```

笔者从 `llvm-readelf` 的输出里摘出来的入口变成了下面这个数：

```text
  Entry point address:               0x8020003a
```

您再找第一个 `LOAD` 的物理地址，读到的仍然是 `0x80200000`。咱们还可以在 `llvm-nm` 的输出里把两个地址跟名字对应起来：

```text
0000000080200000 T _start
0000000080200000 A kKernelText
000000008020003a T KernelMain
```

您用的工具版本不同，`KernelMain` 的具体地址也可能不同。只要文件头的入口跟 `KernelMain` 相同，而 `_start` 仍在最低的装载地址上，咱们就可以做实验了。第一个窗口里还在副本的目录下，请您启动调试。

```bash
cmake --build build --target debug
```

第二个窗口也请您跟着换目录。要是您还在 `mine` 里面打开 GDB，它拿到的就仍是找不到 `KernelMain` 的那个文件了。

```bash
cd ~/cppos-lab/lab/entry
gdb-multiarch -q build/kernel.elf
```

这回请您在 `(gdb)` 后逐行输入。咱们用 `break` 在两个地址都设上断点。您只敲一次 `continue`，等它停了再看 `pc`。

```text
target remote 127.0.0.1:1234
break *_start
break *KernelMain
continue
info registers pc
```

您看第一个窗口里 OpenSBI 准备跳去的地址：

```text
Domain0 Next Address        : 0x0000000080200000
```

笔者在第二个窗口里读到的 `pc` 是：

```text
pc             0x80200000	0x80200000 <_start>
```

明明把文件头的入口改到了 `KernelMain`，咱们头一次停下来的地方却仍然是 `_start`。您翻翻 QEMU 上游修改 RISC-V 启动代码的记录，就能找到它这样做的原因。咱们用 `-kernel` 交给 QEMU 的是 ELF 文件，默认的 OpenSBI 固件采用 `fw_dynamic`，允许前一段启动程序指定固件接下来要跳去的地址。QEMU 用内核装载到内存里的最低地址填写给固件的 `next_addr`，并没有拿 ELF 文件头里的入口地址去填它。<RefLink :id="7" preview="QEMU 修改 RISC-V 启动代码时给出的原因和实现" />

所以咱们在脚本里还得安排好启动指令的位置。假如您把别的代码排在 `.text.boot` 前头，光靠 `ENTRY(_start)` 可不能保证按今天的方式启动时还会从 `_start` 进去。换个装载程序或换了固件，您也别拿今天的观察去猜它怎么选地址。

请您仍在第二个窗口用 `kill` 结束虚拟机，输入 `y` 确认了以后，等 `(gdb)` 回来了再敲 `quit`。等两个窗口都回到了 Bash，咱们在两个窗口里各敲一次下面的命令，回到自己写的工程里。

```bash
cd ~/cppos-lab/mine
```

咱们留在 `mine` 里的还是那四行汇编。您还记得 `stack_top` 和 `sp` 的值没对上吗？[下一篇咱们就把栈指针设好，再用汇编里的调用指令进入 C++ 函数](./04-call-cpp.md)。到时候您再找一找 `kernel.elf` 里的 `KernelMain`。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="GNU Binutils" title="Input Section and Garbage Collection" url="https://sourceware.org/binutils/docs/ld/Input-Section-Keep.html" />
  <ReferenceItem :id="2" author="GNU Binutils" title="Setting the Entry Point" url="https://sourceware.org/binutils/docs/ld/Entry-Point.html" />
  <ReferenceItem :id="3" author="LLVM Project" title="Linker Script implementation notes and policy" url="https://lld.llvm.org/ELF/linker_script.html#output-section-type" />
  <ReferenceItem :id="4" author="QEMU Project" title="GDB usage" url="https://www.qemu.org/docs/master/system/gdb.html" />
  <ReferenceItem :id="5" author="GNU Binutils" title="PROVIDE" url="https://sourceware.org/binutils/docs/ld/PROVIDE.html" />
  <ReferenceItem :id="6" author="Xinuos" title="ELF Object File Format: Program Loading" url="https://gabi.xinuos.com/v42/elf/08-pheader.html#program-header" />
  <ReferenceItem :id="7" author="Jessica Clarke" title="hw/riscv: Use load address rather than entry point for fw_dynamic next_addr" url="https://qemu.googlesource.com/qemu/+/7e322a7f23a60b0e181b55ef722fdf390ec4e463%5e%21" />
</ReferenceCard>
