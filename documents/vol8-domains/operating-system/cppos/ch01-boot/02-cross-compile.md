---
title: "交叉编译，把内核链接到 0x80200000"
description: "从空目录写出内核的 CMake 工程，用链接脚本把一条跳转指令放到 0x80200000，再用 GDB 确认 OpenSBI 把处理器送到了这里。"
chapter: 1
order: 2
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 交叉编译，把内核链接到 0x80200000

哦对了，如果您足够敏感，会问一个这样的问题：不对啊，你这电脑不是x86-64的嘛？为什么能编译出来RISC-V能跑的程序呢？答案是这就是交叉编译的威力。

如果您对交叉编译不感兴趣，那么可以直接跳过，记住我们的电脑可以编译出来其他架构运行的程序就好。

## 同一个加法函数，编给另一种处理器

加法函数就不往内核里塞了。咱们用 `mkdir` 建个空目录 `mine` 留给手写工程，另外建个做实验的目录 `lab/add`。加了 `-p` 以后，中间缺的那层目录也会一块儿建好。您用 `cd` 进到做实验的目录里，新建 `add.cpp`。

```bash
mkdir -p ~/cppos-lab/mine ~/cppos-lab/lab/add
cd ~/cppos-lab/lab/add
```

咱们在 `add.cpp` 里就写这么一个函数：

```cpp
extern "C" unsigned long add(unsigned long left, unsigned long right)
{
    return left + right;
}
```

我们来试试看编译一下，这个指令看起来不是人写的。没事，也不是我写的，AI do it。你只需要复制一下，调整一下文件位置即可。

```bash
# 来，这告诉我们的clang++编译出来我们目标架构的可重定位文件
clang++ --target=riscv64-unknown-elf \
    -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -c add.cpp -o rv64.o
llvm-objdump -d rv64.o
```

你可以在objdump中看到这个东西：

```text
0000000000000000 <add>:
       0: 952e         	add	a0, a0, a1
       2: 8082         	ret
```

管目标平台的是 `--target=riscv64-unknown-elf`。咱们选的是 64 位 RISC-V，中间的 `unknown` 表示没指定厂商，末尾的 `elf` 表示没有操作系统，生成的文件用 ELF 格式存放代码。<RefLink :id="1" preview="Clang 怎样选择交叉编译的目标平台" /> 您要是用 `clang++ -dumpmachine` 问它默认给谁编译，它会报出您这台电脑的平台，所以这一项不能省。

`-march` 指定编译器可以选用哪些指令，`rv64imac` 里的 `c` 允许它用 16 位的压缩指令，后面那串 `zicsr_zifencei` 等到第四站咱们读写控制寄存器时再说。`-mabi=lp64` 约定 `long` 和指针占 64 位。进函数时两个参数放在哪、算完的和从哪儿取，这些也是约定的一部分，咱们等到[第四站处理陷入](../ch04-user-trap/index.md)时对着寄存器讲。

`-ffreestanding` 请 Clang 按独立环境编译，代码可以在没有操作系统的地方运行。C++23 要求独立实现也得提供 `<type_traits>` 这类只靠编译器就能回答的头文件，可 `std::printf` 这样既要有实现、又要有地方写字的就没有保证了。[第二站讲头文件](../ch02-frames/01-headers.md)时咱们还会碰上它。<RefLink :id="2" preview="C++ 的独立实现对 main 和标准库有哪些要求" />

## 从空目录写出工程的骨架

实验目录里的文件就留在那儿。咱们回到开头建的 `mine`，在 `boot` 里写启动时要执行的代码，在 `cmake` 里放工程的编译设置。您用 `pwd` 看一眼当前位置，打印出来的路径应该以 `cppos-lab/mine` 结尾，别改了上回已经跑通的 `reference`。

```bash
cd ~/cppos-lab/mine
pwd
mkdir -p boot cmake
```

咱们在 `boot/kernel.cpp` 里只写下面两行。上回您亲手把关机改成了返回，这回连打印也不做了，咱们就看看一个空函数编译完还剩什么。

```cpp
extern "C" void KernelMain() {
}
```

回想一下刚才给 RV64 编译加法的命令，光是 `--target` 和 `-march` 就写了一长串。等启动代码也写好了，您总不想每添一个文件，都得记着把这些选项补回去吧。

### 准备写CMake了

实在没有办法，如果您对CMake如何组织起来一个程序其实不感兴趣，直接抄也是无所谓的，但是笔者仍然建议你稍微关心一下内部的一些选项，否则的话，做出来的操作系统使用的ABI你两眼一黑，这个门槛你绕不过去。

```cmake
# 在 project() 探测编译器之前选好工具。内核不依赖 Linux 的启动文件。
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR riscv64)
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_ASM_COMPILER clang)
set(CMAKE_CXX_COMPILER_TARGET riscv64-unknown-elf)
set(CMAKE_ASM_COMPILER_TARGET riscv64-unknown-elf)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# 我们用C++23写
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# 如果你是古法编程选手，请打开这个玩意
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
```

开头的 `Generic` 表示咱们不指定具体的操作系统，目标处理器选的是 `riscv64`。您看下面的 `CXX` 和 `ASM`，前者是咱们要用 `clang++` 编译的 C++，后者是交给 `clang` 处理的汇编。因为两边用的是同一个目标平台，所以刚才 `--target` 后面的名字写了两遍。

然后你往下看，欸，咱们这个 `STATIC_LIBRARY` 倒值得咱们停一下。这个小Features是我当时搭建工程的时候，发现 CMake 启用 C++ 的时候，会拿一小段代码试试咱们选的编译器。按默认的做法，试编译还得把编译出来的目标文件链接成可执行文件。可咱们能编译 `add.cpp`，哪能保证手边就有链接 RV64 程序用的启动文件和库呢？所以咱们把这类试编译改成生成静态库，也就是把目标文件打个包就行了。<RefLink :id="3" preview="如何让 CMake 的源码试编译不必链接可执行文件" />

后面咱们要求编译器支持 C++23，不让 CMake 悄悄换成旧的标准。紧跟着的两个 `OFF`，`CMAKE_CXX_EXTENSIONS` 关掉了各家编译器私有的方言扩展，让 Clang 严格按标准的 C++23 来，`CMAKE_CXX_SCAN_FOR_MODULES` 关掉了 CMake 对 C++ 源文件的模块扫描，咱们不用 `import`，省得它配置的时候多扫一遍。末尾的 `ON` 则让 CMake 把各个源文件的编译命令写进 `build/compile_commands.json`，回头您就能查到实际用了哪些选项。

接下来咱们新建 `cmake/rv64.cmake`，写入下面的内容。最后一行的选项有点多，哪怕编辑器里已经看不到开头了，您也得把双引号里的内容写在同一行，末尾的右括号可别漏了。

```cmake
add_library(rv64 INTERFACE)
target_include_directories(rv64 INTERFACE "${PROJECT_SOURCE_DIR}")

# 做好了！我要开始加速了！
set(isa -march=rv64imac_zicsr_zifencei -mabi=lp64 -mno-relax)
target_compile_options(rv64 INTERFACE ${isa} -mcmodel=medany -g -Wall -Wextra -Werror
    "$<$<COMPILE_LANGUAGE:CXX>:-O2;-ffreestanding;-fno-exceptions;-fno-rtti;-fno-stack-protector;-fno-threadsafe-statics;-msmall-data-limit=0;-ffunction-sections;-fdata-sections>")
```

咱们明明在写编译选项，怎么上来就要 `add_library` 呢？这里笔者用 `INTERFACE` 建了一个叫 `rv64` 的接口库。咱们没给它添任何源文件，您也找不到一个叫 `rv64` 的库文件。它有什么用呢？比方说第二行把工程的根目录加进了头文件搜索路径，往后哪个构建目标用上了 `rv64`，咱们在它的源码里就能从工程根目录算起写头文件的路径了。这个小features的使用让我们把编译选项等内容也打包成一个库一样的东西，嘿，谁需要，喂给谁，到时候编译器编译这些C++源文件的时候，也就自动带上了这些编译的flags了！

请您看 `set(isa ...)` 这一行，咱们把指令集和 ABI 选项收在了变量 `isa` 里，还加了个 `-mno-relax`，不让工具在链接时把一些指令组合改写成更短的形式，往后拿写过的汇编跟反汇编对照就少了一处变化。下一行的 `${isa}` 会把这一组选项放回编译命令里。紧挨着的 `-mcmodel=medany` 管的是怎么找地址，比如要从当前指令所在的地址出发，加上到某个全局变量的距离。咱们后面给内核安排的代码和数据离得很近，前后各 2 GiB 够用了。<RefLink :id="4" preview="RISC-V 的 medany 寻址范围" />

咱们还用 `-g` 留下调试信息，好让调试器把指令跟对应的源码行对起来。要不然到时候出事了，Man，对着空气调试代码！

`-Wall` 和 `-Wextra` 打开了两组警告，再加上了 `-Werror` 以后，原本只会收到警告的代码也编译不过去了。毕竟有时候，你的警告会成为你巨大的绊脚石。这几项和前面的架构选项，咱们给 C++ 和汇编都带上。

您再看末尾的 `COMPILE_LANGUAGE:CXX`，只有编译 C++ 的时候，CMake 才会带上后面用分号隔开的选项。`-O2` 和 `-ffreestanding` 咱们已经试过了。后面几个 `-fno-` 是笔者给这个小内核做的取舍：暂时不用异常和运行时类型识别，栈保护检查失败时要有配套的处理函数咱们还没写，启动代码里也没有多个线程，就不让编译器为函数里的 `static` 变量加同步。剩下的 `-ffunction-sections` 和 `-fdata-sections` 让编译器把每个函数和数据分别放到各自的节里，待会儿您能直接看到 `KernelMain` 所在的节名。

现在咱们可以在工程根目录新建 `CMakeLists.txt` 了。请您留意文件名里的大写字母。您把下面几行写进去就可以保存退出了。

```cmake
cmake_minimum_required(VERSION 3.22)
set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/compiler.cmake")
project(cppos LANGUAGES CXX ASM)

include(cmake/rv64.cmake)
add_library(kernel_objects OBJECT boot/kernel.cpp)
target_link_libraries(kernel_objects PRIVATE rv64)
```

请您留意 `project` 前面的 `CMAKE_TOOLCHAIN_FILE`，咱们在这里指定了工具链文件，也就是刚才选编译器的 `compiler.cmake`。`${CMAKE_CURRENT_SOURCE_DIR}` 是 CMake 正在处理的源码目录，在咱们这里就是 `~/cppos-lab/mine`。怎么 `rv64.cmake` 又放到 `project` 后面去了呢？因为 CMake 读到 `project` 就要启用咱们指定的 C++ 和汇编，咱们得赶在它探测编译器之前告诉它工具链文件在哪儿。而 `rv64.cmake` 用到了工程根目录 `PROJECT_SOURCE_DIR`，咱们等 `project` 把工程建好了，才用 `include` 读进来。

这次您看到的 `add_library` 后面跟着 `OBJECT`，意思是把 `boot/kernel.cpp` 编译成目标文件就够了，咱们给这个构建目标起名叫 `kernel_objects`。末尾那句虽然带了个 `link`，在这里咱们用它让 `kernel_objects` 取得 `rv64` 的编译设置，咱们可没要求 CMake 链接出可执行文件。

咱们来编译一下。配置的时候，`-S .` 指定当前目录就是咱们的源码目录，`-B build` 让 CMake 把构建用的文件写到 `build` 里，`-G Ninja` 则选用了 Ninja。

```bash
cd ~/cppos-lab/mine
cmake -S . -B build -G Ninja
cmake --build build
grep 'kernel.cpp' build/compile_commands.json
```

您在 `grep` 找到的那一行里，应该有咱们手敲过的 `--target=riscv64-unknown-elf`。要是您又跑了一遍构建，Ninja 发现要编译的文件没变，就不会再编译了。咱们再用 `find` 在 `build` 下按名字找到生成的目标文件，把它存进 Bash 变量 `obj`，用 `llvm-objdump` 把函数里的指令读出来。

```bash
obj=$(find build -name kernel.cpp.o -o -name kernel.cpp.obj)
echo "$obj"
llvm-objdump -d "$obj"
```

笔者这里找到了一份，反汇编出来是这样的：

```text
build/CMakeFiles/kernel_objects.dir/boot/kernel.cpp.obj

Disassembly of section .text.KernelMain:

0000000000000000 <KernelMain>:
       0: 8082         	ret
```

您看开头的节名就叫 `.text.KernelMain`，咱们刚才让它把函数各放各的节，这里就看到了。咱们连一句 `return` 都没写，编译器却给咱们留了一条 `ret`。要是 `echo` 打印出来的是空行，得回头看刚才的编译有没有报错。打印出好几行的话，请您把下面两行里的 `"$obj"` 换成编译器实际写入的那一个路径。

## 第一条指令放在内存的哪儿

咱们把虚拟机内存里的每个字节编个号，这个编号就是地址。我相信大家在学习地址和指针这个概念的时候早就知道了。这里给您复建下。以 `0x` 开头的数用十六进制表示，您把 `0x80200000` 加上一个字节，就到了 `0x80200001`。这里说的都是 QEMU 模拟出来的电脑里的地址，跟您在终端里把文件存在哪个目录没关系。

您还记得启动参考工程时，内核打字之前是谁在打字吗？咱们用的固件 OpenSBI 已经占了一部分内存。您一会儿在终端里能找到笔者摘出来的两行：

```text
Firmware Base               : 0x80000000
Firmware Size               : 321 KB
```

咱们沿用参考工程的安排，给固件留了 `0x200000` 字节的地方。您按每 MiB 等于 1024 × 1024 字节来算，咱们一共留了 2 MiB。您从 `0x80000000` 往后数这么远，恰好到了 `0x80200000`。笔者在这里安排内核的代码，再往后留出同样大小的一段地方，到了 `0x80400000` 才开始放可写的数据。换了虚拟机或者固件，咱们可就得重新检查内存够不够用了。

咱们回到 `~/cppos-lab/mine`，新建 `boot/boot.S`，末尾用大写的 `S`。请写下四行：

```asm
.section .text.boot,"ax"
.global _start
_start:
    j _start
```

别看写了四行，处理器要执行的其实只有最后一行。

这个j别怕，您把 `j` 读成英文的 jump 就好，跳到哪里去呢？跳到 `_start`。咱们往上找，带冒号的 `_start:` 给紧跟着它的指令所在的位置起了个名字，汇编里管这样的名字叫标号。**紧跟着它的指令恰好就是 `j _start`，所以跳完了还是它自己。**

那开头的两行又是给谁看的呢？把汇编翻译成机器指令的工具叫汇编器。咱们在第一行让汇编器把指令放进目标文件里名为 `.text.boot` 的节。后面还带了两个字母，`a` 表示这个节在运行时得有自己的内存空间，`x` 表示里面放的是可执行的指令。第二行的 `.global` 让链接器在这个目标文件外面也能找到 `_start`。

您不妨再找一遍，四行里面哪里写了 `_start` 的地址？连个数字都没有。等一会儿您却可以用 `0x80200000` 找到它，这就要请链接器来帮忙了。

### 一个地址只写一遍

要是咱们在 C++ 里写一次 `0x80200000`，在链接器用的脚本里又写了一次，改地址的时候只改了其中一个怎么办？笔者宁愿只写一次。咱们新建 `kernel/memory/page_config.h`，把两边都会用到的数放到一起。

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

如果您头一回见到带参数的宏，咱们就拿中间写着 `kKernelText` 的一行来试试。`#define` 后面那对括号里写了三个名字，咱们把 `uintptr_t` 代进 `type` 的位置，把 `kKernelText` 和 `0x80200000` 分别代进 `name` 和 `value` 的位置。到底代进哪个 `#define` 呢？得看咱们让 Clang 按什么语言读这个文件了。咱们让 Clang 按 C++23 来读，它在 C++ 模式下定义了 `__cplusplus`，所以走了 `#ifdef` 下面的分支，将来咱们在 C++ 里就能用 `memory::kKernelText` 这个带类型的常量。这里咱们用无符号整数类型 `uintptr_t` 存放地址，用 `size_t` 表示一块内存的大小。

### 让链接器把启动代码放在开头

链接器不懂 C++ 的 `namespace`，咱们换个方式展开同一个头文件。现在请您新建 `scripts/kernel.ld`，写下完整的链接脚本，也就是告诉 LLD 该怎么安排各个节的文件。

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

笔者建议您从 `SECTIONS` 下面那个孤零零的点读起。这个点表示链接器当前排到了哪个地址，咱们给它赋了 `kKernelText` 的值。紧接着就轮到安排输出文件里的 `.text` 节了。大括号里面的 `*(.text.boot)` 表示从所有输入文件里找名叫 `.text.boot` 的节。

您刚才写的四行汇编里，第一行起的名字在这里用上了。后面的 `*(.text .text.*)` 也能匹配 `.text.boot`，怎么咱们还专门把它写到了前面呢？因为前面已经挑走了放启动指令的节，后面才轮到其他的代码，要是全混到了一起，排在开头的说不定就成了某个普通函数。这个事情就尴尬了，一下子我们的内核就会跳到别的地方上去了。

至于包在外面的 `KEEP`，咱们一会儿要让链接器丢掉用不到的节，写上 `KEEP` 就明确要求它留下启动代码所在的节，要不然的话保留一大堆我们用不上的东西导致体积膨胀，如果完全放任裁剪又会导致东西找不到，闹出来链接器裁剪完了链接的时候说找不到的笑话了，哈哈！<RefLink :id="5" preview="链接器清理未用节时 KEEP 的作用" />

咱们把只读的数据放在代码后面的 `.rodata` 里。您要是写了太多代码和只读数据，排到的地址已经越过了 `kKernelData`，就过不了第一个 `ASSERT` 的检查。到了 `kKernelData`，咱们用 `.data` 放需要带着初值装进内存的可写数据。再往下的 `.init_array` 存放启动时要调用的初始化函数的地址，眼下咱们没人负责调用它们，所以那句 `ASSERT` 要求它必须是空的，[下一篇](./03-boot-asm.md)咱们再回来看它。

您往后看 `.bss`，咱们给需要清零的变量和函数调用要用的栈都留了地方。`ALIGN(kPageSize)` 要求整个节从 4096 的整数倍地址开始，`bss_begin` 记下了待清零区域的起点。放好了变量以后，咱们把地址向上凑到 16 的整数倍，用 `bss_end` 记下第一个不用清零的地址。然后咱们又把点向后挪了 `0x10000` 字节，给栈留了 64 KiB，末尾的地址就叫 `stack_top`。

这么一来，咱们的内核明明只有一条指令，难道文件里还要跟着 64 KiB 的零吗？您留意一下 `.bss` 旁边的 `NOLOAD`，LLD 会把它做成一个只占内存空间、不在文件里存放相应数据的节。所以文件不会多出来64KB，是到时候代码从存储芯片搬运到内存的时候，我们必须要留出来这些buffer！<RefLink :id="6" preview="LLD 对链接脚本中 NOLOAD 的处理" />

## 让链接器把内核拼出来

今天轮到链接选项了。请您打开 `cmake/rv64.cmake`，把下面的内容追加到文件末尾。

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

不过咱们交给链接器的到底是哪个 `kernel.ld` 呢？您顺着 `script` 往上找，`PROJECT_BINARY_DIR` 是咱们选的构建目录 `build`。中间那段 `add_custom_command` 用 Clang 读入了源码目录下的 `scripts/kernel.ld`，把预处理的结果写到了 `build/kernel.ld`。刚才咱们读 C++ 头文件时没定义 `__cplusplus`，处理汇编时的 Clang 也没有定义它，所以轮到 `#else` 里的 `PROVIDE` 了。`DEPENDS` 列出了生成脚本要读的两个文件，改了其中任意一个都要重新生成脚本。`add_dependencies` 让咱们构建内核时等 `linker_script` 准备好，`LINK_DEPENDS` 又让生成的脚本有了变化时重新链接。

末尾咱们写了个 CMake 函数 `cppos_image`。一会儿传进去的名字是 `kernel`，于是 `add_executable` 就有了名叫 `kernel` 的目标，用的源文件正好是刚写的汇编和上回的 C++。要是调用函数时还传了额外参数，`ARGN` 那一行会把它们交给 C++ 的编译器。今天咱们只传目标名，成品加上 `.elf` 后缀就叫 `kernel.elf` 了。

接下来咱们新建 `cmake/qemu.cmake`。因为调试时要给 QEMU 传的参数有点多，笔者索性把命令也写进了工程里。

```cmake
find_program(CPPOS_QEMU qemu-system-riscv64 REQUIRED)
set(machine "${CPPOS_QEMU}" -machine virt -m 128M -smp 1 -bios default
    -display none -serial stdio -monitor none -nic none -no-reboot)

add_custom_target(run
    COMMAND ${machine} -kernel $<TARGET_FILE:kernel>
    DEPENDS kernel USES_TERMINAL VERBATIM)
add_custom_target(debug
    COMMAND ${machine} -kernel $<TARGET_FILE:kernel> -S -gdb tcp:127.0.0.1:1234
    DEPENDS kernel USES_TERMINAL VERBATIM)
```

咱们用 `-machine virt` 选了 QEMU 里的一款虚拟开发板，给它配了 128 MiB 内存和一个处理器核心。`-bios default` 选用随 QEMU 提供的默认固件，`-serial stdio` 让您在当前终端里看到串口输出。您比较一下 `run` 和 `debug` 的命令，`debug` 多了大写的 `-S`，虚拟机启动时处理器就暂停了，`-gdb` 后面写了本机地址 `127.0.0.1` 和端口 `1234`，一会儿咱们从另一个终端连到这里。<RefLink :id="7" preview="QEMU 怎样暂停虚拟机并等待 GDB 连接" />

剩下的几个选项也顺便交代了。`-display none` 和 `-monitor none` 关掉了虚拟机的图形窗口和 QEMU 自己的管理控制台，下一篇讲串口时再细说。`-nic none` 是不给虚拟机接网卡，`-no-reboot` 让它关机以后直接退出，别自动重启。开头的 `find_program` 跟刚才找 LLD 是一个意思，这回找的是 QEMU。`run` 目标里的 `$<TARGET_FILE:kernel>` 由 CMake 填上 `kernel.elf` 的实际路径，`DEPENDS kernel` 让您敲 `run` 之前先把内核编好，`USES_TERMINAL` 则让 QEMU 直接接管当前这个终端，串口的字才打得出，键盘也才敲得进去。

现在请您打开工程顶层的 `CMakeLists.txt`，把文件里的内容整份换成下面几行。旧的 `kernel_objects` 目标可以去掉了，编译目标文件的活儿已经交给了 `cppos_image(kernel)`。咱们不用改 `cmake/compiler.cmake` 和 `boot/kernel.cpp`。

```cmake
cmake_minimum_required(VERSION 3.22)
set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/compiler.cmake")
project(cppos LANGUAGES CXX ASM)

include(cmake/rv64.cmake)
cppos_image(kernel)
include(cmake/qemu.cmake)
```

这份比上回的短，编译目标文件的 `kernel_objects` 并进了 `cppos_image`，文件里就剩调用它这一句。`qemu.cmake` 放在它后面是有讲究的，`run` 和 `debug` 两个目标都写着 `DEPENDS kernel`，得等 `kernel` 这个目标定义出来，CMake 才认得它。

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

刚才咱们在 C++ 里见到的 `inline constexpr` 到哪里去了？现在同一个宏展开成了 `PROVIDE`，用到了某个名字而参与链接的目标文件又没给出定义时，链接器就用这里给的值。您以后要改配置，请改头文件里的数字。要是改了 `build/kernel.ld`，下回重新生成脚本的时候就给盖过去了。<RefLink :id="8" preview="链接脚本中 PROVIDE 定义符号的条件" />

咱们已经有了 `build/kernel.elf`。您要是用 `llvm-nm -n build/kernel.elf` 列一下符号，能找到 `_start` 在 `0x80200000`，却找不到 `KernelMain`。因为咱们既没有引用它，也没给它的节写 `KEEP`，链接器把整个函数所在的节都去掉了。等下一篇咱们的汇编调用它，它就会回来了。

## 处理器真的到了 0x80200000 吗

咱们从头到尾读的都是文件。等 QEMU 启动了虚拟机，处理器真的会走到 `0x80200000` 吗？现在请您打开两个终端。还记得[头一回跑参考工程](./01-first-boot.md)时装的能调多种处理器的 GDB 吗？今天就用它。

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
gdb -q build/kernel.elf
```

等您看到 `(gdb)`，接下来敲的就是给调试器的命令了。每行敲完了按回车，等 `(gdb)` 再次出现了再敲下一行。咱们用 `target remote` 连到第一个窗口里 QEMU 留给调试器的端口，再设一个临时断点，让处理器走到 `_start` 时停下来。名字前面加的 `*` 指定的就是 `_start` 本身的地址。

```text
target remote 127.0.0.1:1234
tbreak *_start
continue
```

这回请您回到第一个窗口看一眼。刚才还安安静静的终端里，OpenSBI 已经打完了一大段字。您往下找它准备把处理器交给内核时用的地址和运行模式：

```text
Domain0 Next Address        : 0x0000000080200000
Domain0 Next Mode           : S-mode
```

咱们的内核将在 Supervisor 态（S 模式）运行，对应的就是最后一行的 `S-mode`。OpenSBI 打印的是它准备跳去的地址。要知道处理器到了没有，请您回到第二个窗口。GDB 应当已经停在了 `boot/boot.S` 的第 4 行。您在 GDB 里给寄存器名加个 `$` 读程序计数器 `pc`，再用 `x/i` 把这个地址上的内容按指令读出来。

```text
x/i $pc
```

```text
=> 0x80200000 <_start>:	j	0x80200000 <_start>
```

现在 GDB 从虚拟机内存里读到的就是咱们写的那条跳转指令了，地址正是咱们在链接脚本里安排的 `0x80200000`。您要是接着敲 `stepi` 让处理器执行一条指令，它跳完还在原地。

::: tip 固件看的是装载地址，不是文件头的入口
咱们在脚本里写了 `ENTRY(_start)`，可 QEMU 交给 OpenSBI 的并不是 ELF 文件头里的那个入口地址，它填的是内核装载到内存里的最低地址。所以咱们才要把 `.text.boot` 排在 `.text` 的最前面，再用 `KEEP` 留住它。换了装载程序或换了固件，您也别拿今天的观察去猜它怎么选地址。<RefLink :id="9" preview="QEMU 修改 RISC-V 启动代码时给出的原因和实现" />
:::

请您在第二个窗口用 `kill` 结束虚拟机，GDB 问您要不要结束调试的程序时输入 `y` 再回车，等 `(gdb)` 回来了再敲 `quit`。第一个窗口里可能会显示调试器终止了 QEMU，等两个窗口都回到了 Bash 就可以改源码了。想重来一遍的话，咱们在第一个窗口重新运行 `cmake --build build --target debug`，第二个窗口重新打开 GDB，连上以后还得重新设断点。

咱们留在 `mine` 里的还是那四行汇编，连栈指针 `sp` 都还没设。[下一篇咱们就把栈指针设好，清掉 `.bss`，再用汇编里的调用指令进入 C++ 函数](./03-boot-asm.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="The Clang Team" title="Cross-compilation using Clang" url="https://clang.llvm.org/docs/CrossCompilation.html" />
  <ReferenceItem :id="2" author="cppreference" title="Freestanding and hosted implementations" url="https://en.cppreference.com/cpp/freestanding" />
  <ReferenceItem :id="3" author="Kitware" title="CMAKE_TRY_COMPILE_TARGET_TYPE" url="https://cmake.org/cmake/help/latest/variable/CMAKE_TRY_COMPILE_TARGET_TYPE.html" />
  <ReferenceItem :id="4" author="RISC-V International" title="Code models" url="https://docs.riscv.org/reference/abi/v1.0/riscv-elf-code-models.html" />
  <ReferenceItem :id="5" author="GNU Binutils" title="Input Section and Garbage Collection" url="https://sourceware.org/binutils/docs/ld/Input-Section-Keep.html" />
  <ReferenceItem :id="6" author="LLVM Project" title="Linker Script implementation notes and policy" url="https://lld.llvm.org/ELF/linker_script.html#output-section-type" />
  <ReferenceItem :id="7" author="QEMU Project" title="GDB usage" url="https://www.qemu.org/docs/master/system/gdb.html" />
  <ReferenceItem :id="8" author="GNU Binutils" title="PROVIDE" url="https://sourceware.org/binutils/docs/ld/PROVIDE.html" />
  <ReferenceItem :id="9" author="Jessica Clarke" title="hw/riscv: Use load address rather than entry point for fw_dynamic next_addr" url="https://qemu.googlesource.com/qemu/+/7e322a7f23a60b0e181b55ef722fdf390ec4e463%5E%21" />
</ReferenceCard>
