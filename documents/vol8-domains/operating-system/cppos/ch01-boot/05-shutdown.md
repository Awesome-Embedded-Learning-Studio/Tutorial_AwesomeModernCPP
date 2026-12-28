---
title: "从 C++ 函数返回，为什么关不了机？"
description: "从 KernelMain 的返回地址找到等待循环，用传统 SBI 请求关机，再让 CTest 检查两份内核镜像的串口输出和退出状态。"
chapter: 1
order: 5
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 从 C++ 函数返回，为什么关不了机？

咱们[把字符送到串口](./04-console.md)以后，终端里多了这么一行字：

```text
cppos: supervisor online
```

不过笔者还想看下一行。您平时在终端里跑完一个小程序，下面又会冒出一串带着用户名、目录名的提示符，等着咱们敲命令。现在咱们连 `return` 都写了，怎么还得自己动手把模拟器停下来？

您要是还开着上回的调试器 GDB，就在它的提示符下敲 `kill`。等您答了 `y` 确认以后，就可以敲 `quit` 退出了。运行模拟器的窗口可能会报中断。如果您用的是普通的 `run`，那么按 `Ctrl+C` 就能中断这次运行。

咱们继续用 Linux 终端，拿已经装好的 Clang 编译 C++23，给 QEMU 模拟的 RISC-V 计算机加上关机的代码。等它能自己关机了，咱们就能让电脑替咱们跑启动测试了。

## 咱们从哪个地方调用了 KernelMain？

咱们在终端里敲下面两行。第二行只看文件的末尾，您不用改代码。

```bash
cd ~/cppos-lab/mine
tail -n 3 boot/boot.S
```

```text
2:  call KernelMain
3:  wfi
    j 3b
```

咱们平常写一个函数，想知道这个函数返回以后程序跑到哪里去了，找调用它的那一行就行。换到眼前的汇编里，`call` 在调用 `KernelMain` 的时候留下了返回地址，紧挨着的居然是咱们自己写的 `wfi`！

`wfi` 的全称是 Wait For Interrupt，咱们用它告诉处理器，眼下可以停下来等中断了。比如定时器到点了，处理器就有可能有事可做了。那后面还跟着一句跳转干什么？因为处理器是可以从等待中醒来的，RISC-V 规范甚至允许把 `wfi` 实现成什么也不做的空操作。您看 `3b`，它指的就是往回找最近的数字标号 `3`。即便处理器醒了，咱们也能让它回到原处接着等。<RefLink :id="1" preview="WFI 可以恢复执行，也可以按空操作实现。" />

咱们在终端里写的第一个 C++ 程序，等 `main` 返回了，Linux 还好好地跑着。您完全可以接着开第二个程序。这里要是把 `KernelMain` 返回理解成咱们退出了一个应用程序，那谁来收拾这个程序用过的内存，谁来安排下一个程序运行呢？咱们写的内核连一个应用程序都还没装进去，连返回以后做什么都是咱们自己在 `boot.S` 里安排的。

可是您明明还能按 `Ctrl+C`，把这个内核停下来呀？因为咱们眼前还有一个运行在 Linux 上的程序 `qemu-system-riscv64`。它模拟了一台计算机，跑在里面的才是刚才那几行汇编。咱们从外面结束 QEMU 进程，当然也就看不到里面的程序继续跑了。今天笔者想反过来做，让里面的内核主动要求关机。

## 关机也要调用上回打印字符的函数？

咱们翻一下 `kernel/device/rv64/cpu.hpp`，上回用过的 `Service` 里，除了 `kPutChar = 1`，还留了一个 `kShutdown = 8`。您再往下看 `Firmware` 的实现，咱们把服务号作为第四个参数传给了 `EnvironmentCall`。原来咱们往串口发字符和请求关机用的是同一个入口。

在 QEMU 模拟的计算机上，咱们的内核运行在 Supervisor 态（S 模式），固件 OpenSBI 运行在权限更高的机器态（M 模式）。双方约好了，咱们把想办的事情用数字填进寄存器，等执行到了 `ecall`，就轮到固件来处理了。双方用的接口叫 SBI，它的英文全称是 `Supervisor Binary Interface`。传统 SBI 把关机服务的编号定成了 `0x08`，也就是您在代码里看到的 `8`，关机不需要咱们传参数。<RefLink :id="2" preview="传统 SBI 的 System Shutdown，扩展号为 0x08。" />

不妨请您回想一下开机时刷过去的那一大段英文。笔者这边的 OpenSBI 打印过这样两行：

```text
Platform Reboot Device      : syscon-reboot
Platform Shutdown Device    : syscon-poweroff
```

咱们在 C++ 里只管提出关机的请求，板子上负责关机的设备，固件已经认出来了。换了板子，您就不一定看得到 `syscon-poweroff` 了。传统 SBI 的这些服务也已经列为弃用，咱们沿用它是因为这里的 OpenSBI 还提供了这套接口。要是您自己更换了固件，可得另外确认它支持的服务里有没有关机。

回到刚才的终端，咱们打开 `kernel/drivers/console.cpp`。文件里的 `Put` 和 `Print` 都保留，您在 `Print` 的右花括号下面补上 `Shutdown`。下面给的是补完以后的整个文件，已经有的部分不用写第二遍。

```cpp
#include "kernel/drivers/console.hpp"

#include "kernel/device/rv64/cpu.hpp"

void Put(char byte) {
    rv64::Firmware(rv64::Service::kPutChar, static_cast<unsigned char>(byte));
}

void Print(const char* text) {
    while (*text != '\0') {
        Put(*text++);
    }
}

void Shutdown() {
    rv64::Firmware(rv64::Service::kShutdown);
    for (;;) {
        rv64::WaitForInterrupt();
    }
}
```

欸，咱们正想绕过汇编里的死循环，怎么笔者在 C++ 里面又写了一个？

您看一下 `kernel/drivers/console.hpp`，里面声明 `Shutdown` 的时候带了 `[[noreturn]]`。咱们用这个属性告诉编译器，调用 `Shutdown` 以后就不会正常返回了。如果您在 C++23 里这么声明了函数，调用它却又正常返回了，那就发生了未定义行为。编译器没义务在调用的位置为您保留正常返回以后的代码。<RefLink :id="3" preview="从声明为 noreturn 的函数正常返回会导致未定义行为。" />

按照传统 SBI 的约定，关机调用是不会返回的。万一固件又回到了 `ecall` 后面的 `ret` 呢？咱们顺着 `ra` 里记下的返回地址找找，`EnvironmentCall` 返回以后处理器该执行哪条指令？

等会儿编译完了，您可以用 `llvm-objdump -d -C build/kernel.elf` 看看 `Shutdown`。笔者这里调用 `EnvironmentCall` 的 `jalr` 在 `0x802000a6`，所以 `ret` 会让处理器回到 `Shutdown` 里的 `0x802000aa`。咱们从这里往下读，紧跟着就要调用 `WaitForInterrupt` 了。您在汇编函数里只写了一次 `wfi`，如果它返回了，就由 C++ 的 `for` 循环安排下一回等待。

那 `boot.S` 里的循环还能不能删？您看上回的 `KernelMain` 里压根就没调用 `Shutdown`，怎么可能走进刚写的这个 `for` 呢？上回咱们从 `KernelMain` 返回，走的是汇编里的循环。现在咱们调用了 `Shutdown`，只有关机请求意外返回了，才会走到 C++ 里的循环。正常关机的话，两个循环咱们都用不着。

咱们打开 `boot/kernel.cpp`，把原来的 `return;` 换成对 `Shutdown` 的调用。改完整个文件是这样的：

```cpp
#include "kernel/drivers/console.hpp"

extern "C" void KernelMain() {
    Print("cppos: supervisor online\n");
    Shutdown();
}
```

咱们现在就可以试了。您在同一个终端里敲：

```bash
cd ~/cppos-lab/mine
cmake -S . -B build -G Ninja
cmake --build build
cmake --build build --target run
echo $?
```

笔者这边串口末尾还是开头那一行。不过这次您不用按 `Ctrl+C` 了。因为模拟的计算机关机以后，按咱们的启动选项运行的 QEMU 也退出了，等它结束的 Ninja 才能完成 `run`，然后 CMake 把执行结果交还给终端里的命令解释器。您看到的提示符就是命令解释器打出来的。

这里的 `$?` 存着上一条命令的退出状态，您要紧接着 `run` 那行敲。即使您读到了表示成功的 `0`，这个数也是外面构建命令的退出状态。咱们的 `KernelMain` 明明连返回值都没有呀。

## 让调试器略过那一串字符

如果您想亲眼看看固件收到的是几号请求，咱们用 GDB 在 `ecall` 上停一下。您在第一个终端窗口里敲：

```bash
cd ~/cppos-lab/mine
cmake --build build --target debug
```

这次 QEMU 会停下来等您接上调试器。咱们另外开一个终端窗口进入刚才的目录，给 GDB 看这次编出来的内核镜像：

```bash
cd ~/cppos-lab/mine
gdb -q build/kernel.elf
```

咱们在 GDB 的提示符后面逐行敲下面的命令。您可以打开 `kernel/device/rv64/cpu.S` 数一下，文件的第 7 行正好是 `ecall`。要是您自己添过注释，就把下面的 `7` 换成您那边的行号。

```text
target remote 127.0.0.1:1234
tbreak kernel/device/rv64/cpu.S:7 if $a7 == 8
continue
info registers pc a0 a7
```

咱们用 `Print` 每发一个字符，就得执行一次 `ecall` 的指令。如果您在这里下个普通断点，光是为了把这句话打完，就得敲好多回 `continue` 了。咱们给临时断点 `tbreak` 加上条件，等服务号等于 `8` 的时候再停。笔者这回读到的是：

```text
pc             0x8020005a	0x8020005a <EnvironmentCall+4>
a0             0x0	0
a7             0x8	8
```

您那边的程序计数器 `pc` 可能指向另一个地址。咱们要看的是，`mv a7, a3` 已经把第四个参数搬给了 `a7`，而 `a0` 里放的是 `Firmware` 的默认参数 `0`。您要是把断点下在函数入口，停下来的时候还没执行 `mv`，就得去看 `a3` 了。

咱们在 GDB 里再敲一回 `continue`。笔者这边看到了下面的提示，这时您就可以敲 `quit` 退出了。

```text
[Inferior 1 (process 1) exited normally]
```

::: warning
如果您已经看见了串口那行字，但是普通运行迟迟不结束，咱们可以用这个断点区分一下。要是程序一直没停在请求关机的地方，您就回去看 `KernelMain` 末尾是不是还留着 `return`，也核对一下断点的行号。如果已经停在了 `8` 上，您得再敲 `continue` 才执行这次请求。需要中途结束的话，您在 GDB 里按 `Ctrl+C` 让程序停下来，再用开头的 `kill`、`y` 和 `quit` 结束调试。改了代码以后，咱们重新构建并重开两边的调试命令。
:::

## 每改一次代码都要开两个窗口吗？

笔者倒是很喜欢用 GDB 看寄存器。不过咱们以后每加一点东西，要是都得这么检查一遍内核能不能启动，那可就麻烦了。现在外面能等到 QEMU 退出了，咱们把串口的字也存下来，让一个程序替咱们检查好了。

咱们用 CMake 自带的测试工具 CTest。您在终端里敲 `cd ~/cppos-lab/mine`，回到了工程根目录再打开 `CMakeLists.txt`。咱们在原来的 `include(cmake/qemu.cmake)` 下面添上测试的部分。改完的文件如下：

```cmake
cmake_minimum_required(VERSION 3.22)
set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/compiler.cmake")
project(cppos LANGUAGES CXX ASM)

include(cmake/rv64.cmake)
cppos_image(kernel)
include(cmake/qemu.cmake)

include(CTest)
if(BUILD_TESTING)
    cppos_image(kernel_ubsan -fsanitize=undefined -fsanitize-trap=all)
    add_subdirectory(test)
endif()
```

咱们前面写的 `cppos_image` 在这里又用了一次。同样的源码，除了原来的 `kernel.elf`，咱们还要得到一份 `kernel_ubsan.elf`。您看第二次调用时多出来的参数，咱们在 `cmake/rv64.cmake` 里把它们交给了 Clang 编译 C++ 源文件用。

`UBSan` 是 UndefinedBehaviorSanitizer 的缩写。您可以让 Clang 在编译时插入一些检查，比如检查两个有符号整数相加的结果有没有溢出。咱们还指定了 `-fsanitize-trap=all`，让启用的检查在发现问题时用陷阱指令引发异常。这样就不用给内核另外链接一套打印错误报告的运行库了。相应的，您也别指望串口一定会告诉咱们哪一行溢出了，有可能咱们只看到启动测试超时。<RefLink :id="4" preview="Clang UBSan 的检查范围、陷阱模式和运行库要求。" />

接着咱们要在 `test` 目录里新建两个文件。您在工程根目录敲下面的命令：

```bash
mkdir -p test
```

这回您打开的应该是空文件。咱们把下面的内容写进去，保存以后就可以退出了：

```cmake
foreach(image IN ITEMS kernel kernel_ubsan)
    set(command ${machine} -icount shift=2,sleep=off -kernel "$<TARGET_FILE:${image}>")
    add_test(NAME rv64.${image} COMMAND "${CMAKE_COMMAND}"
        "-DMACHINE=${command}" "-DLOG=$<TARGET_FILE:${image}>.serial.log"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/boot.cmake")
    set_tests_properties(rv64.${image} PROPERTIES TIMEOUT 30)
endforeach()

add_custom_target(check COMMAND "${CMAKE_CTEST_COMMAND}" --output-on-failure
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
    DEPENDS kernel kernel_ubsan USES_TERMINAL VERBATIM)
```

咱们拿普通镜像跟一趟这个循环。`machine` 里面放的就是 `cmake/qemu.cmake` 里配好的 QEMU 命令和那一串参数，咱们额外用 `-icount` 让模拟器按执行的指令数推进虚拟时间，再用 `-kernel` 指定这一次要装进去的镜像。您看到的 `$<TARGET_FILE:...>` 会让 CMake 填上生成文件的实际路径，咱们顺便在这个路径后面接上 `.serial.log`，就有了每份镜像各自的日志文件。

您再看 `add_test`，它登记的测试叫 `rv64.kernel`，要运行的程序却是 CMake 本身。因为咱们想在模拟器退出以后读它的日志，所以用 `-P` 让 CMake 执行一份脚本，前面的两个 `-D` 分别把命令和日志路径传进去。等循环走到了 `kernel_ubsan`，咱们就又登记了一项测试。

循环下面的 `add_custom_target(check ...)` 给咱们添了一个叫 `check` 的目标。`COMMAND` 里跑的 `ctest` 就是 CMake 自带的测试工具，`--output-on-failure` 让没通过的测试把它捕获到的输出打出来，省得您再去翻日志。`DEPENDS kernel kernel_ubsan` 是先把两份镜像编出来再去测，`WORKING_DIRECTORY` 把 CTest 的工作目录设成 `build`，`USES_TERMINAL` 跟上篇一样，让它直接用咱们的终端。等一下您敲 `cmake --build build --target check`，跑的就是这一串。

您在同一个终端里新建 `test/boot.cmake`，把下面的脚本写进去：

```cmake
cmake_minimum_required(VERSION 3.22)

set(expected
    "cppos: supervisor online")

math(EXPR limit "256 * 1024")
execute_process(COMMAND ${MACHINE} OUTPUT_FILE "${LOG}" RESULT_VARIABLE result TIMEOUT 20)

file(READ "${LOG}" output LIMIT ${limit})
string(REPLACE "\r" "" output "${output}")
file(SIZE "${LOG}" size)
if(NOT result STREQUAL "0" OR size GREATER_EQUAL limit OR output MATCHES "panic:")
    message(FATAL_ERROR "Boot failed (${result}, ${size} bytes):\n${output}")
endif()
foreach(event IN LISTS expected)
    string(FIND "${output}" "${event}" position)
    if(position EQUAL -1)
        message(FATAL_ERROR "Missing or out-of-order event '${event}' in ${LOG}:\n${output}")
    endif()
    string(LENGTH "${event}" length)
    math(EXPR next "${position} + ${length}")
    string(SUBSTRING "${output}" ${next} -1 output)
endforeach()
```

咱们用 `execute_process` 启动 QEMU。因为 `-serial stdio` 把模拟的串口接到了标准输入输出上，所以咱们把标准输出存到 `LOG` 指定的文件里，就能在里面翻到开机时看到的那些字了。要是您忘了调用 `Shutdown`，程序一直留在汇编的等待循环里，脚本给 QEMU 的 20 秒用完了就会终止它，`result` 里会留下描述超时的文字。外面 CTest 给整项测试留的是 30 秒。<RefLink :id="5" preview="execute_process 如何重定向输出、处理超时并记录结果。" />

咱们最多读出日志开头的 256 KiB，再去掉里面的回车符。您看后面判断大小的地方，文件只要达到这个大小就算失败了。这里限制的是读多少和多大的日志算合格，QEMU 在运行期间仍然可以往文件里写更多的内容。要是 QEMU 的退出状态不对，或者日志里面出现了咱们留给内核报错用的 `panic:`，测试也就失败了。

笔者想请您多看一眼末尾的 `foreach`。咱们明明只要找一句话，怎么还要费劲把找过的部分截掉呢？假如以后咱们还想检查内核在宣布启动以前做了什么，就可以把那件事的输出写在 `expected` 的前面。每找到一段要找的文字，咱们只在余下的文字里找下一段，这样连两件事情发生的顺序也能检查了。

## 让咱们的工程自己跑一遍

咱们回到终端里，把新添的测试交给 CMake。`include(CTest)` 默认打开了 `BUILD_TESTING`，如果您以前手动关过，就在下面的配置命令末尾补上 `-DBUILD_TESTING=ON`。测试没有直接写在根目录的 `CMakeLists.txt` 里，`add_subdirectory(test)` 让 CMake 接着去读 `test` 目录里自己那份 `CMakeLists.txt`，刚才那两段就是从那儿来的。

```bash
cd ~/cppos-lab/mine
cmake -S . -B build -G Ninja
cmake --build build
cmake --build build --target check
```

笔者这边的 CTest 打印了下面几行。您那边的时间和统计行的写法可能会有出入：

```text
    Start 1: rv64.kernel
1/2 Test #1: rv64.kernel ......................   Passed    0.10 sec
    Start 2: rv64.kernel_ubsan
2/2 Test #2: rv64.kernel_ubsan ................   Passed    0.10 sec

100% tests passed out of 2
```

咱们给 `check` 指定了 `DEPENDS kernel kernel_ubsan`，所以日后只改了源码，您直接敲最后一行就行了。Ninja 把需要重编的镜像编好以后，就轮到 CTest 了。`--output-on-failure` 让 CTest 在失败时把测试的输出显示出来。要是两项都通过了，您想看看刚才写到文件里的字，也可以自己把日志的末尾调出来：

```bash
tail -n 1 build/kernel.elf.serial.log
tail -n 1 build/kernel_ubsan.elf.serial.log
```

这两回咱们都应当看到开头那句 `cppos: supervisor online`。如果您能用 `run` 看到这句话，`check` 却说少了某段文字，就对照一下 `test/boot.cmake` 里的大小写和空格。咱们用的是 `string(FIND)`，哪怕您把开头的小写 `c` 改成了大写，它也找不到原来的字符串了。

现在笔者想请您翻回 `boot/boot.S`，看一下调用 `KernelMain` 以前那段清零的循环。假如咱们漏写了里面往内存存零的指令，刚才这两项测试能看出来吗？您把已经能正常关机的工程留好，咱们[另取一份副本试试看](./06-boot-lab.md)。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="RISC-V International" title="Machine-Level ISA: Wait for Interrupt" url="https://docs.riscv.org/reference/isa/v20260120/priv/machine.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Supervisor Binary Interface: Legacy Extensions" url="https://docs.riscv.org/reference/sbi/v2.0/ext-legacy.html" />
<ReferenceItem :id="3" author="cppreference" title="C++ attribute: noreturn" url="https://en.cppreference.com/w/cpp/language/attributes/noreturn.html" />
<ReferenceItem :id="4" author="Clang" title="UndefinedBehaviorSanitizer" url="https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html" />
<ReferenceItem :id="5" author="CMake" title="execute_process" url="https://cmake.org/cmake/help/latest/command/execute_process.html" />
</ReferenceCard>
