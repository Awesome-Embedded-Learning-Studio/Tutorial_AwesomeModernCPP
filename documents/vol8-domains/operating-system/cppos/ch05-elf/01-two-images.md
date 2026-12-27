---
title: "用户程序和内核分开编译，各自连成 ELF"
description: "手写一个带全局变量和启动参数的 C++23 程序，让 CMake 把它链接成独立的 ELF，再把它作为只读数据带进内核。"
chapter: 5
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

# 用户程序和内核分开编译，各自连成 ELF

假如咱们把[上一站的两条指令](../ch04-user-trap/index.md)换成一句 `return 40 + 2`，就能考验一下内核会不会装载 C++ 程序了吗？笔者觉得这题出得太容易了。编译器要是把加法做完了，留给处理器的可能又是现成的 42。这回咱们把 40 放在一个全局变量里，另外的 2 要从内核传来的字符串里读。哪怕只装对了代码，漏掉了数据，咱们也算不出 42 来。

咱们在 WSL2 的 Ubuntu 24.04 终端里接着第四站写。请您确认自己还能找到旧的汇编，再给下面要写的程序建好目录。往后提到的源码路径都从 `mine` 算起，您用 `nano` 加路径就能编辑。写完了按 `Ctrl+O`，回车确认了文件名再按 `Ctrl+X`。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
ls kernel/device/rv64/probe.S cmake/rv64.cmake boot/kernel.cpp
mkdir -p kernel/abi kernel/process user/runtime user/diagnostics
```

## 咱们的程序从哪儿返回

您新建 `user/runtime/runtime.hpp`，把程序员要写的函数和退出程序要用的函数放在一起。注意这里的 `Main` 是大写开头，名字是咱们自己取的。

```cpp
#pragma once

/** @brief The kernel passes only the argument tail, without the program name. */
int Main(const char* args);

[[noreturn]] void Exit(int code);
```

咱们新建 `user/diagnostics/probe.cpp`，这就是今天要交给内核运行的程序。

```cpp
#include "user/runtime/runtime.hpp"

namespace {
volatile int g_seed = 40;
volatile int g_result;
}

int Main(const char* args) {
    if (g_result != 0 || args[0] != '2' || args[1] != '\0') {
        return 1;
    }
    g_result = g_seed + (args[0] - '0');
    return g_result;
}
```

您看，`g_seed` 的初值是 40，咱们得在文件里给它找个地方。笔者没给 `g_result` 写初值，进 `Main` 时咱们要能读到零。因为声明两个变量时都加了 `volatile`，一会儿咱们还能在优化后的指令里找到对它们的读写。

那咱们给 `args` 传个 `"20"` 行不行？头一个字符倒是对了，可第二个字符就不是字符串末尾的零了，所以还没做加法就会返回 1。笔者要的恰好是一个字符的 `"2"`，咱们连程序名 `probe` 都不往里放。

那 `Main` 返回给谁呢？您平时在 Ubuntu 里写完 `main`，用不着自己写调用它的启动代码。咱们给裸机链接时用了 `-nostdlib`，连默认的启动文件都没带。这回请您新建 `boot/user.cpp`，把用户程序的入口写在这里：

```cpp
#include "user/runtime/runtime.hpp"

extern "C" [[noreturn]] void UserStart(const char* args) {
    Exit(Main(args));
}
```

您看 `Main` 有个普普通通的调用者 `UserStart`，可是又有谁调用了 `UserStart` 呢？咱们从主管态用 `sret` 进入它的时候，根本就没留下给它 `return` 用的地址。所以 `Main` 返回的整数交给 `Exit`，由它发出上一站用过的 `ecall`。

这回咱们和内核约好把退出的整数放进 `a0`，把表示退出的调用号 1 放进 `a7`。请您把两边共用的编号写进新文件 `kernel/abi/syscall.hpp`。

```cpp
#pragma once

#include <stdint.h>

enum class Call : uintptr_t {
    kReserved = 0,
    kExit     = 1,
    kInvalid  = UINTPTR_MAX,
};
```

请您打开 `kernel/device/rv64/cpu.hpp`，在已有的 `#include <stdint.h>` 下方加上 `#include "kernel/abi/syscall.hpp"`。咱们往下找到 `namespace rv64` 里的 `Firmware`，在它的注释前面插入下面这个函数：

```cpp
inline long Invoke(Call call, uintptr_t first = 0, uintptr_t second = 0, uintptr_t third = 0) {
    return detail::EnvironmentCall(first, second, third, static_cast<uintptr_t>(call));
}
```

咱们明明要把编号放进 `a7`，怎么传给 `EnvironmentCall` 的却是第四个实参？按 RV64 的调用约定它会进 `a3`。您翻一下原来的 `kernel/device/rv64/cpu.S`，`EnvironmentCall` 的头一条指令恰好是 `mv a7, a3`。内核和用户程序各自链接了一份相同的汇编，前者用它请机器态的固件帮忙，后者找的就是咱们的内核了。处理器分得清 `ecall` 是从哪个特权级发出来的。<RefLink :id="1" preview="RISC-V 的整数参数寄存器和返回值" />

请您新建 `user/runtime/runtime.cpp`。正常情况下咱们发出第一次请求就该结束程序了。笔者在 `Exit` 里套了个循环，万一内核又让用户程序接着跑了，咱们就再请求一回退出，免得走到了函数末尾。

```cpp
#include "user/runtime/runtime.hpp"

#include "kernel/abi/syscall.hpp"
#include "kernel/device/rv64/cpu.hpp"

[[noreturn]] void Exit(int code) {
    for (;;) {
        rv64::Invoke(Call::kExit, code);
    }
}
```

## 为什么还要一份链接脚本

咱们第一站把内核放在了 `0x80200000`，您要是把用户程序也安排到这儿，咱们上一站写的页表可不允许用户态来取内核的指令。还记得 `kernel/memory/page_config.h` 里留给用户程序的 `kImageBegin` 吗？现在请您新建 `scripts/user.ld`，让链接器从咱们选好的 `0x10000` 开始排。

```text
#include "kernel/memory/page_config.h"

OUTPUT_ARCH(riscv)
ENTRY(UserStart)
PHDRS {
    text PT_LOAD FLAGS(5);
    data PT_LOAD FLAGS(6);
}
SECTIONS {
    . = kImageBegin;
    .text : { *(.text .text.*) } :text
    .rodata : { *(.rodata .rodata.* .srodata*) } :text
    . = ALIGN(kPageSize);
    .data : { *(.data .data.* .sdata*) } :data
    .init_array : { KEEP(*(.init_array*)) } :data
    ASSERT(SIZEOF(.init_array) == 0, "user programs require constant initialization")
    .bss (NOLOAD) : { *(.bss .bss.* .sbss* COMMON) } :data
    ASSERT(. <= kImageEnd, "user image too large")
}
```

咱们在 `ENTRY` 里指定 `UserStart`，所以它才写了 `extern "C"`，方便脚本直接用函数的名字。您再看 `.text` 那行，开头的 `.text` 和结尾的 `:text` 怎么还差一个点？

链接器收集各个目标文件里的指令时，咱们把它们合到一个叫 `.text` 的节里。可等内核拿到了文件，它关心的是哪些字节要装到哪儿、能给用户什么权限。所以咱们又在 `PHDRS` 里安排了两个可装载段。末尾的 `:text` 就把代码节分给了名叫 `text` 的段，有只读数据的话也往里放。另一个段放可写的数据，包括只占内存的 `.bss`。读、写、执行的权限位分别是 4、2、1，所以咱们给前者写了 5，后者写了 6。<RefLink :id="2" preview="ELF 段类型和权限位" />

您留意一下中间那句 `ALIGN`。假如代码只占了半页，可写的数据紧跟在后半页，咱们该不该让用户往这一页里写呢？页表只能给整页设权限。所以咱们宁可把数据挪到下一页。

咱们的 `UserStart` 还不会逐个调用初始化函数。要是链接器在 `.init_array` 里发现了等着调用的函数，笔者宁可让链接失败。

## 把两次链接写进 CMake

请您打开 `cmake/rv64.cmake`，找到原来的 `foreach(script IN ITEMS kernel.ld)`，把它换成下面的写法。原有的循环体会把两个脚本里共用的地址常量展开，咱们也不用改 `cppos_link_script`。

```cmake
foreach(script IN ITEMS kernel.ld user.ld)
```

接下来您从 `function(cppos_image kernel)` 起一直换到这个函数的 `endfunction()`。下边连续三段合起来就是咱们要写的新函数。咱们把启动和退出用到的源文件编成一组目标文件，有了 `OBJECT` 就不用给它们单独做一次链接。

```cmake
function(cppos_image kernel)
    set(dir "${CMAKE_CURRENT_BINARY_DIR}/${kernel}-programs")
    add_library(${kernel}_runtime OBJECT boot/user.cpp user/runtime/runtime.cpp
        base/bytes.cpp kernel/device/rv64/cpu.S)
    target_link_libraries(${kernel}_runtime PUBLIC rv64)
    target_compile_options(${kernel}_runtime PUBLIC "$<$<COMPILE_LANGUAGE:CXX>:${ARGN}>")
```

咱们现在只有 `probe`，但顶层还会构建带运行时检查的 `kernel_ubsan`。所以您会看到两份程序目录，编译选项里的 `ARGN` 也得传给用户程序。接着咱们用源文件去掉目录和扩展名以后的名字给程序命名。

```cmake
    set(images ".section .rodata.images,\"a\"\n")
    set(table ".balign 8\n.global kPrograms\nkPrograms:\n")
    set(programs "")
    foreach(source IN ITEMS
            user/diagnostics/probe.cpp)
        get_filename_component(app "${source}" NAME_WE)
        set(target ${kernel}_app_${app})
        add_executable(${target} "${source}")
        target_link_libraries(${target} PRIVATE ${kernel}_runtime)
        target_link_options(${target} PRIVATE -s)
        cppos_link_script(${target} user.ld)
        set_target_properties(${target} PROPERTIES OUTPUT_NAME ${app} SUFFIX .elf
            RUNTIME_OUTPUT_DIRECTORY "${dir}")
        list(APPEND programs ${target})
        string(APPEND images "name_${app}: .asciz \"${app}\"\n"
            "data_${app}: .incbin \"$<TARGET_FILE:${target}>\"\nend_${app}:\n")
        string(APPEND table ".quad name_${app}, data_${app}, end_${app} - data_${app}\n")
    endforeach()
```

您代入一次 `kernel` 和 `probe` 看看。CMake 里的目标叫 `kernel_app_probe`，链接用的是 `user.ld`，生成的文件却叫 `kernel-programs/probe.elf`。为了省点空间，咱们传了 `-s` 让链接器去掉符号表。内核还能找到入口吗？能，链接器已经把地址写进文件头了。

可咱们连文件系统都没写，内核怎么打开 Ubuntu 里的这个文件呢？笔者让汇编器用 `.incbin` 把整个用户 ELF 原封不动地放到内核的只读数据里。刚才那段 CMake 拼出来的是汇编源代码，`$<TARGET_FILE:...>` 等 CMake 生成构建文件时才会变成程序的实际路径。请您把函数写完：

```cmake
    file(GENERATE OUTPUT "${dir}/images.in" CONTENT "${images}${table}.quad 0, 0, 0\n")
    add_custom_command(OUTPUT "${dir}/images.S"
        COMMAND ${CMAKE_COMMAND} -E copy "${dir}/images.in" "${dir}/images.S"
        DEPENDS "${dir}/images.in" ${programs} VERBATIM)
    add_executable(${kernel} ${PORTABLE_SOURCES} "${dir}/images.S"
        boot/boot.S
        boot/kernel.cpp
        kernel/device/rv64/trap.S
        kernel/device/rv64/cpu.S
        base/bytes.cpp
        kernel/drivers/console.cpp
        kernel/memory/page_access.cpp)
    target_link_libraries(${kernel} PRIVATE rv64)
    target_compile_options(${kernel} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${ARGN}>")
    cppos_link_script(${kernel} kernel.ld)
    set_target_properties(${kernel} PROPERTIES SUFFIX .elf)
endfunction()
```

假如您明天把 40 改成了 41，用户程序的文件名没变，汇编源代码里的路径也没变。谁通知汇编器再读一回呢？咱们让生成 `images.S` 的命令依赖 `programs` 里的可执行目标。这样只要用户程序重新链接了，复制 `images.S` 的命令就要再跑一次，汇编器也就会重新读入修改过的文件再交给内核链接。<RefLink :id="3" preview="CMake 对可执行目标的文件依赖" />

::: warning 第四站的指令不要再编进内核
您可以留着 `kernel/device/rv64/probe.S` 作对照。咱们换掉整个函数以后，内核源文件列表里就只有新生成的 `images.S` 带着用户程序了。旧的 `boot/kernel.cpp` 还引用着原来的汇编标号，所以咱们此时只构建用户目标。
:::

这会儿咱们倒是用不着启动 QEMU，不过等会儿跑内核，`run` 用的就是现在给 `build-05` 配的固件。要是您上回手动指定过 OpenSBI，请您在下面 `cmake -S` 那行末尾加上 `-DCPPOS_SBI=...`，把省略号换成原来的固件绝对路径。上回的路径还在 `build-04` 里呢，咱们每换一个构建目录就得加一回。您要是直接运行 QEMU，就把 `-bios default` 里的 `default` 换成这个绝对路径。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-05 -G Ninja
cmake --build build-05 --target kernel_app_probe
llvm-readelf -h build-05/kernel-programs/probe.elf
```

笔者读到了下面这行，您要是看到 `0x80200000`，请核对 `cppos_link_script` 给用户目标用的是哪份脚本。

```text
  Entry point address:               0x10000
```

## 让内核报出收到的文件大小

您回头找一下 `string(APPEND table ...)`。咱们用一行 `.quad` 写了三个八字节的数，依次放名字的地址、文件开头的地址和文件长度。最后咱们还加了一行 `.quad 0, 0, 0`，往后哪怕放进了好几个程序，读到空名字指针就知道目录到头了。请您新建 `kernel/process/elf.hpp`，把文件的起点和长度合成一个 `Image`，往后咱们就用它表示一段字节。

```cpp
#pragma once

#include <stddef.h>
#include <stdint.h>
struct Image {
    const unsigned char* data;
    size_t               size;
};
```

再请您新建 `kernel/process/program.hpp`，把程序的名字也加进来。您看最后的编译期检查，咱们在 RV64 上正好能用 24 字节读一条记录。

```cpp
#pragma once

#include "kernel/process/elf.hpp"

struct Program {
    const char* name;
    Image       image;
};
static_assert(sizeof(Program) == 24);
```

现在请您把 `boot/kernel.cpp` 整份换成下面的内容。咱们暂时只读第一条记录，等装载器写好了再运行用户程序。

```cpp
#include "kernel/drivers/console.hpp"
#include "kernel/process/program.hpp"

extern "C" const Program kPrograms[];

extern "C" void KernelMain() {
    Print(kPrograms[0].name);
    Print(" bytes: ");
    Decimal(kPrograms[0].image.size);
    Print("\n");
    Shutdown();
}
```

请您还在刚才的终端里构建内核。这时咱们才有 `images.S`，您可以直接打开看看 `.incbin` 用的路径。

```bash
cmake --build build-05 --target kernel
cat build-05/kernel-programs/images.S
stat -c %s build-05/kernel-programs/probe.elf
cmake --build build-05 --target run
```

您在 `images.S` 里找到 `end_probe:`，往下就是咱们刚才在 C++ 里声明的目录了。笔者把末尾几行摘出来，您对着 `Program` 的成员次序读一遍：

```asm
end_probe:
.balign 8
.global kPrograms
kPrograms:
.quad name_probe, data_probe, end_probe - data_probe
.quad 0, 0, 0
```

您看，汇编器把文件后面紧跟着的位置记作 `end_probe`，减去文件起点 `data_probe` 就有了长度。笔者用 `stat` 读到 `8840`，等固件打印完了，串口末尾也出现了同一个数：

```text
probe bytes: 8840
```

您若看不到 `kPrograms`，请检查内核的 `add_executable` 里有没有 `"${dir}/images.S"`，生成的汇编里有没有 `.global kPrograms`。眼下咱们还没有改第四站的串口测试，所以咱们用 `run` 看串口，等写完了最后一篇再跑 `check`。

您编出来的文件未必也是 8840 字节，咱们要比的是 `stat` 和串口打印的数。可这么多字节里，到底从哪儿开始才是要执行的指令呢？咱们[从文件头读起](./02-file-header.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="RISC-V International" title="Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
  <ReferenceItem :id="2" author="Xinuos" title="ELF Object File Format: Program Loading" url="https://gabi.xinuos.com/v42/elf/08-pheader.html" />
  <ReferenceItem :id="3" author="Kitware" title="CMake: add_custom_command" url="https://cmake.org/cmake/help/latest/command/add_custom_command.html" />
</ReferenceCard>
