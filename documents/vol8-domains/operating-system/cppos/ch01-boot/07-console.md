---
title: "从一个小写的 c 开始，给内核写个控制台"
description: "给 RV64 内核写一个能逐字节输出的控制台，在 GDB 里把第一个 c 改成 C，看看 OpenSBI 怎么接到内核的请求。"
chapter: 1
order: 7
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 从一个小写的 c 开始，给内核写个控制台

[上回咱们给全局对象做初始化](./06-static-init.md)，为了看个 `42`，咱们开了两个 WSL 窗口，还请出了调试器 GDB 来读 `witness` 的值。要是您在写一个普通的 C++ 程序，估计早就拿 `std::cout` 把它打印出来了。

不过您再瞧瞧运行 QEMU 的那个窗口。咱们一行输出都没写呢，怎么上面密密麻麻的全是字？

```text
Platform Console Device     : uart8250
```

笔者从 OpenSBI 的启动信息里摘了这么一行。OpenSBI 是在咱们的内核之前运行的那段固件，它已经找到了一个能往外发字符的设备，连设备的名字都打出来了。那等轮到咱们运行的时候，还能不能请它再打几个字呢？

咱们今天就借用这个设备，给内核写个只能输出的控制台。您只要会用 C++ 的指针遍历字符串，就能跟着写了。等咱们看到了 `cppos: supervisor online`，笔者还想请您在 GDB 里改一个数字，让这行字开头的 `c` 变成大写，咱们连源文件都不用改。

## 串口在哪儿，终端又在哪儿

咱们在 WSL 的 Ubuntu 24.04 里编译一个普通的 C++ 程序时，标准库替咱们实现了 `std::cout`。等程序运行起来了，往标准输出写数据的活儿还可以请 Linux 帮忙。比如您从终端启动程序，又保留了默认的输出去向，那通常您就在这个终端里看到它打印的字。

现在咱们用 Clang 编译的还是 C++23，程序却要在 QEMU 模拟的 64 位 RISC-V 机器上跑。您看工程里的 `-nostdlib`，咱们链接的时候连默认的标准库都没带上。就算您给它找来了 `iostream` 头文件，虚拟机里也没有一个跑在 cppos 底下的 Linux，等着替咱们把字写出去。

那笔者刚才是在哪儿看到 `uart8250` 的呢？就在敲命令的终端里。您打开 `cmake/qemu.cmake`，会发现咱们启动 QEMU 的时候带了这么几个参数（您看看就好）。

```text
-display none -serial stdio -monitor none
```

咱们从虚拟机里面看，`uart8250` 是固件用来收发字节的串口设备。要是您接过单片机的串口线，这回咱们连线都不用买了。因为 QEMU 模拟了这个设备，咱们又用 `-serial stdio` 把它接到了 QEMU 进程的标准输入和标准输出上。咱们在终端里运行 QEMU，终端收到输出的字节，才把它们显示成了字。<RefLink :id="1" preview="QEMU 的串口可以接到标准输入输出，也可以接到别处。" />

您看，咱们用 `-display none` 关了虚拟机的图形显示，串口发出来的字节照样能看见。`-monitor none` 又关掉了 QEMU 自己的管理控制台。待会儿您看见 cppos 打印了一行字，可别在下面敲 `ls` 等着看目录呀，咱们连收一个字符的代码都还没写。

既然固件已经能操作串口了，咱们能不能自己写个串口驱动？可以呀，只要主管态有访问设备的权限，咱们就能照着设备手册，查它什么时候能接收下一个字节，再把数据写到指定的位置。今天咱们借用固件，省掉的正是这一段跟具体设备打交道的代码。

## 给 Print 一段字符串，给固件什么呢

咱们回到上回手写的工程。要是 GDB 还连着上回的 QEMU，请您在 GDB 里输入 `kill`。等它问您是否确认，答了 `y` 就可以用 `quit` 退出了。运行 QEMU 的窗口可能会报告任务中断，等两个窗口都回到了命令行，咱们就可以改代码了。

```bash
cd ~/cppos-lab/mine
ls boot cmake
mkdir -p kernel/drivers kernel/device/rv64
```

您应该能在 `boot` 里找到 `boot.S` 和 `kernel.cpp`，而 `rv64.cmake` 在 `cmake` 里。如果您没找到这些文件，咱们就回上篇核对工程目录。`mkdir -p` 会把路径里缺的目录一并建好，已经有的目录咱们照常用。

笔者习惯从调用的地方往下写。请您执行 `nano boot/kernel.cpp`，把上篇为了观察初始化写的 `BootValue` 和 `witness` 一起换掉，整个文件就剩下这么几行了。

```cpp
#include "kernel/drivers/console.hpp"

extern "C" void KernelMain() {
    Print("cppos: supervisor online\n");
    return;
}
```

您在 nano 里按 `Ctrl+O`，看清了文件名就按回车，保存好了再按 `Ctrl+X` 退出。后面的文件咱们也这样保存。如果您这时候就编译，编译器当然找不到 `console.hpp`，因为咱们还没写嘛。请您用 `nano kernel/drivers/console.hpp` 新建这个头文件。

```cpp
#pragma once

void              Put(char byte);
void              Print(const char* text);
[[noreturn]] void Shutdown();
```

您可能已经注意到了，笔者在这里把下一篇要用的 `Shutdown` 也声明了。咱们用 `[[noreturn]]` 告诉编译器这个函数不会正常返回。因为今天咱们用不到它，所以定义也留到下篇再写。笔者特意保留了 `KernelMain` 末尾的 `return`，待会儿还有个地方要请您回去看一眼。

咱们要打印的这串英文，开头的几个字节依次是 `c`、`p`、`p`。如果固件愿意替咱们输出一个字节，那写 `Print` 可就容易了。请您用 `nano kernel/drivers/console.cpp` 新建下面这个文件。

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
```

咱们慢一点看 `*text++`。如果您把它写成 `*(text++)`，就容易看出来了：这回取字符用的是 `text` 原来的地址，等咱们执行到下一轮循环，`text` 就指向后面那个字符了。头一回咱们取到的是 `c`，第二回才轮到 `p` 了。要是写成了 `(*text)++`，您试图改的就是指针所指的字符了，这里的 `const char*` 可不允许咱们这么干。

您算算 `Put` 一共会调用多少回？笔者数到 `online` 的 `e`，连空格和冒号在内已经有了 24 个字符。后面的换行符 `\n`，咱们也要送出去。再后面才是编译器给字符串字面量补的那个零字节 `\0`，循环在这里结束了。所以咱们一共送了 25 个字节，而存这串字却需要 26 个字节。

咱们写这个小函数的时候约好了，传进来的指针得指向一段能读到 `\0` 的内存。您要是把一块恰好装满了 25 个字节的数组交给它，又忘了留地方放结尾的零，`Print` 可不知道数组的长度，接下来就可能越界读了。

那 `Put` 里为什么还要转成 `unsigned char` 呢？咱们传给固件的是这个字节的数值。按咱们用的 ASCII 编码，`c` 的值是十六进制的 `0x63`，也就是十进制的 `99`。换成最高位为 1 的字节，如果某个平台的 `char` 带符号，您直接把负值转成一个很宽的无符号整数，得到的数可就大了。咱们经过 `unsigned char` 再把它传下去，这里送的就是 0 到 255 之间的数。

## 固件怎么知道咱们要打印字符

如果笔者只给您一个 `99`，您怎么知道是要打印 `c`，还是要做别的事呢？所以咱们得跟固件约好，除了传数据，还得指明咱们想用哪项服务。RISC-V 给主管态软件规定的这套接口叫作 SBI（Supervisor Binary Interface），咱们用的 OpenSBI 就是这套接口的一种实现。

您再翻一下 OpenSBI 的启动信息。笔者这回用的是 OpenSBI 1.8.1，下面两行里有个挺容易忽略的 `legacy`。

```text
Runtime SBI Version         : 3.0
Standard SBI Extensions     : time,rfnc,ipi,base,hsm,srst,pmu,dbcn,fwft,legacy,dbtr,sse
```

咱们用的就是这组传统接口。您在规范里找到 Console Putchar，会看到它的扩展编号是 `0x01`。咱们下文把这个编号叫作服务号。按 SBI 的约定，咱们把 `1` 放在处理器的 `a7` 寄存器里，把字符的数值放在 `a0` 里，然后执行一条叫 `ecall` 的指令，请固件处理咱们的请求。<RefLink :id="2" preview="SBI 规定请求的编号和参数各放在哪个寄存器里。" />
<RefLink :id="3" preview="传统的 Console Putchar 使用编号 1，忽略 a6。" />

::: warning 换一份固件还打得出字吗？
咱们用的传统接口已经弃用，新版规范给调试控制台另设了 DBCN 扩展。您换了固件，不能光看 SBI 的版本号就断定它还提供传统接口。有的启动信息也不列扩展，您可以用第一篇能正常打印的参考工程，在相同的固件上对照着跑。如果您打算改用 DBCN，咱们还得按新接口准备扩展号和功能号，不能只把下面的 `1` 换掉。<RefLink :id="4" preview="新版调试控制台提供了写字节和成批读写的接口。" />
:::

知道了固件要什么，咱们就能把 `Firmware` 补上了。请您用 `nano kernel/device/rv64/cpu.hpp` 新建这个头文件。

```cpp
#pragma once

#include <stdint.h>

namespace rv64 {

enum class Service : uint8_t {
    kPutChar  = 1,
    kShutdown = 8,
};

extern "C" void WaitForInterrupt();

namespace detail {
extern "C" long EnvironmentCall(uintptr_t first, uintptr_t second, uintptr_t third,
                                uintptr_t number);
}

// 打印字符和关机都用传统 SBI 接口，至多传一个参数。
inline long Firmware(Service service, uintptr_t value = 0) {
    return detail::EnvironmentCall(value, 0, 0, static_cast<uintptr_t>(service));
}

}
```

您从 `Put` 那一行跟过来，传给 `Firmware` 的头一个参数是 `kPutChar`，后面跟着的才是 `0x63`。可到了 `EnvironmentCall`，咱们把它们调了个位置，写成了 `EnvironmentCall(0x63, 0, 0, 1)`。中间两个位置咱们留给别的参数，这次用不上就填了零。您要是自己设计这个小函数，当然也可以只留一个数据参数和一个服务号，不过下面的汇编就得跟着改了。

为什么呢？咱们从 C++ 调一个汇编函数，编译器把参数放在了哪里，写汇编的人就得去哪里取。这是普通函数的调用约定。对咱们这儿的 RV64 目标来说，`uintptr_t` 是一个能装下指针数值的无符号整数，跟一个通用寄存器的宽度相同。咱们连续传了四个这样的整数，编译器就按顺序用了 `a0` 到 `a3`。<RefLink :id="5" preview="RISC-V 的整数调用约定从 a0 开始分配参数寄存器。" />

您看出问题了吧？字符已经在 `a0` 了，可排在第四个位置的服务号在 `a3` 里，而固件却要到 `a7` 去找。咱们缺的就是这么一次寄存器之间的复制。请您执行 `nano kernel/device/rv64/cpu.S`，注意后缀是大写的 `S`。

```asm
# 两个函数分别放进独立的输入节，链接时可以去掉没用到的函数。
.section .text.EnvironmentCall,"ax"
.global EnvironmentCall
EnvironmentCall:
    mv a7, a3
    li a6, 0
    ecall
    ret

.section .text.WaitForInterrupt,"ax"
.global WaitForInterrupt
WaitForInterrupt:
    wfi
    ret
```

咱们写 `mv a7, a3`，就是把 `a3` 的值复制给 `a7`，原来 `a3` 里的 `1` 还在。您可能还想问 `li a6, 0` 是干什么的。新版 SBI 会拿 `a6` 区分同一个扩展下的不同功能，咱们用的传统服务却忽略了这个寄存器。所以这回把它清零，选中打印服务的仍然是 `a7` 里的 `1`。

咱们给汇编入口起的名字是 `EnvironmentCall`，头文件里也用 `extern "C"` 声明了这个名字。您看普通函数的调用到这里就够了，链接器能帮咱们找到这个入口。可咱们没把 OpenSBI 链进内核，接下来的 `ecall` 又是怎么找到固件的呢？

## 从主管态执行 ecall，处理器会去哪儿

您在启动信息里应该见过这么一行。

```text
Domain0 Next Mode           : S-mode
```

咱们写的内核从主管态（S 模式）开始跑。处理器有不同的特权级，您能执行哪些指令，执行了又由谁来处理，跟当时所处的特权级有关。咱们以后写的普通应用程序可以跑在权限更低的用户态（U 模式），而虚拟机里还有个比主管态权限更高的机器态（M 模式），OpenSBI 就在那里处理咱们的请求。

咱们在主管态执行 `ecall` 就会引发一个同步异常。您平时看到“异常”，大概会想是哪行程序写错了。这里咱们是有意这么做的。为什么叫“同步”呢？因为咱们能指出引发异常的具体指令，就是刚才执行的 `ecall`。哪怕启动代码已经关掉了主管态的中断，咱们仍旧可以执行 `ecall`。<RefLink :id="6" preview="特权架构规定了环境调用的异常原因和机器态的处理入口。" />

在咱们目前的环境里，处理器会把引发异常的指令地址记在 `mepc` 里，把异常的原因记在 `mcause` 里，然后转到 OpenSBI 设置好的机器态处理入口。这个过程咱们叫作陷入。到这里处理器只知道咱们从主管态发起了一次环境调用。至于咱们想不想往串口写一个 `c`，得等 OpenSBI 查看了 `a7` 和 `a0` 才知道。

您不妨想一下，如果固件处理完了请求，原样回到 `mepc` 记下的地址，接下来会发生什么？咱们又执行了一遍 `ecall`！所以正常处理完这次调用，固件要把返回位置调到 `ecall` 后面的 `ret`。等咱们回到主管态，才由 `ret` 回到调用 `EnvironmentCall` 的地方，接着就可以处理下一个字节了。

<CpposBootWalk scene="console" />

## 把刚才写的两个实现文件编进内核

咱们已经在 `kernel.cpp` 里包含了头文件，可编译器读到 `Print` 的声明，只能知道该怎么调用它。您要是忘了告诉 CMake 还有个 `console.cpp`，链接的时候就找不到 `Print` 的定义。要是只加了它，漏了 `cpu.S`，这回找不到的就成了 `EnvironmentCall`。

请您用 `nano cmake/rv64.cmake` 整份替换成下面的内容。跟上篇的配置比，咱们只在 `add_executable` 里多写了两个文件名，原来跟在 `boot/kernel.cpp` 后面的右括号也挪到了 `console.cpp` 后面。

```cmake
add_library(rv64 INTERFACE)
target_include_directories(rv64 INTERFACE "${PROJECT_SOURCE_DIR}")
set(isa -march=rv64imac_zicsr_zifencei -mabi=lp64 -mno-relax)
target_compile_options(rv64 INTERFACE ${isa} -mcmodel=medany -g -Wall -Wextra -Werror
    "$<$<COMPILE_LANGUAGE:CXX>:-O2;-ffreestanding;-fno-exceptions;-fno-rtti;-fno-stack-protector;-fno-threadsafe-statics;-msmall-data-limit=0;-ffunction-sections;-fdata-sections>")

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
        boot/kernel.cpp
        kernel/device/rv64/cpu.S
        kernel/drivers/console.cpp)
    target_link_libraries(${target} PRIVATE rv64)
    target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${ARGN}>")
    add_dependencies(${target} linker_script)
    target_link_options(${target} PRIVATE "-Wl,-T,${script}")
    set_target_properties(${target} PROPERTIES LINK_DEPENDS "${script}" SUFFIX .elf)
endfunction()
```

咱们这就编译。要是中途有文件名写错了，您改好以后从配置那行重新跑就行。等编译成功了再执行最后一行，咱们就能看到串口的输出了。

```bash
cd ~/cppos-lab/mine
cmake -S . -B build -G Ninja
cmake --build build
cmake --build build --target run
```

笔者在 OpenSBI 的启动信息下面看到了一行小写开头的字。

```text
cppos: supervisor online
```

您等一会儿，命令提示符回来了吗？没有吧。咱们的 `return` 只是从 `KernelMain` 返回了启动代码，后面还有个等中断的循环。请您在这个窗口按 `Ctrl+C` 结束这次运行，要是看到了任务中断的提示，这是咱们手动停的。

## 在第一个 c 送出去之前改掉它

咱们用 `debug` 目标重新启动 QEMU。您会发现第一个窗口连 OpenSBI 的启动信息都没打出来，因为 `-S` 让虚拟处理器停下来等调试器了。

```bash
cd ~/cppos-lab/mine
cmake --build build --target debug
```

您再开一个 WSL 的 Ubuntu 窗口，咱们用刚编出来的内核文件启动 GDB。

```bash
cd ~/cppos-lab/mine
gdb-multiarch -q build/kernel.elf
```

下面的命令请您在第二个窗口的 GDB 里逐行输入。咱们用 `tbreak` 设临时断点，停过一回它自己就取消了。要是您给 `EnvironmentCall` 设了个普通断点，这一行字够咱们按上 25 回继续了。

```text
target remote 127.0.0.1:1234
tbreak KernelMain
continue
```

这时请您看看运行 QEMU 的窗口，OpenSBI 的字都出来了，唯独没有咱们的那一行。

咱们再给 `boot/boot.S` 里 `3:  wfi` 所在的那一行设个断点，笔者这里是第 17 行，如果您多写了几行注释，请按自己的行号改。随后咱们去 `EnvironmentCall` 的第一条指令那儿等着，函数名前的星号表示直接用这个地址。

```text
tbreak boot/boot.S:17
tbreak *EnvironmentCall
continue
info registers a0 a3
```

笔者这里停下来的时候，GDB 显示的是还没执行的那一行汇编。

```text
5	    mv a7, a3
a0             0x63	99
a3             0x1	1
```

咱们现在看到的是普通函数收到的参数。您用 `si 2` 再走两条机器指令，刚好走过了 `mv` 和 `li`。咱们用 `x/i $pc` 看看程序计数器指向的指令。

```text
si 2
x/i $pc
info registers a0 a7
```

```text
7	    ecall
=> 0x8020004e <EnvironmentCall+4>:	ecall
a0             0x63	99
a7             0x1	1
```

您看，字符的值没动，服务号已经到了 `a7`。笔者特地停在这里，因为这时候 `Print` 已经从字符串里读出了 `c`，而固件还没来得及取走它。咱们只改这一次调用的参数，把 `a0` 改成大写 `C` 的编码 `0x43`。

```text
set $a0 = 0x43
```

### 想去固件里看一眼吗

如果您只想看改字的结果，跳到下一小节就好了。笔者还想看看刚才提到的 `mepc` 到底记了哪个地址。咱们可以让 GDB 读一下 `mtvec`，这个寄存器里存着机器态处理陷入的入口信息。低两位表示入口的工作方式，咱们用 `& ~3` 把低两位清零，得到这次同步异常要去的地址。

```text
info registers mtvec
tbreak *($mtvec & ~3)
continue
info registers pc mepc mcause
```

笔者用 QEMU 11.2.0 和 GDB 18.1 跑了一遍，读到了下面的值。如果您用的调试器没有提供这些寄存器，看到报错就可以跳到下一小节了。要是已经停在了 `wfi`，您连下一小节的 `continue` 也不用敲了。

```text
pc             0x800004f8	0x800004f8
mepc           0x8020004e	2149580878
mcause         0x9	9
```

您对一下刚才 `x/i $pc` 打印的地址，`0x8020004e` 就是 `ecall` 的地址。现在咱们的 `pc` 却到了 `0x800004f8`，已经在固件里了。`mcause` 里的 `9` 表示环境调用来自主管态，跟咱们放在 `a7` 里的服务号 `1` 是两回事。哪怕您下回请求的是关机，只要咱们还是从主管态执行 `ecall`，这里的异常原因就没变。

### 后面的字母也会变吗

咱们还在 GDB 里输入下面的命令，让处理器继续运行到启动代码里的临时断点，再看当前位置往后的两条指令。

```text
continue
x/2i $pc
```

您看第一个窗口，笔者这里这一行的开头已经变了。

```text
Cppos: supervisor online
```

后面的 `ppos` 怎么没变呢？咱们改的是 `a0` 里这一次要送出去的字节，压根没动字符串所在的内存。等循环又走了一轮，`Print` 读到了 `p`，下回调用自然就把 `p` 的值放进了 `a0`。您再看第二个窗口，咱们也确实回到了原来等中断的地方。

```text
=> 0x80200034 <_start+52>:	wfi
   0x80200038 <_start+56>:	j	0x80200034 <_start+52>
```

您如果不小心走过了第一条 `ecall`，就别再改那个 `a0` 了。咱们刚陷入机器态的时候，处理器才到了固件入口，连入口处的第一条指令都还没执行呢。您要是又往下走了几步，也可能已经从固件返回了。两处都不是咱们刚才给第一个 `c` 改值的地方。

咱们在 GDB 里输入 `kill`，等它问您是否确认，答了 `y` 再输入 `quit`。您正常做完实验也这样退出。

如果您想重来一遍，从两个窗口启动调试的地方重新做就行，连编译都不用了。只要您不改寄存器，咱们又会看到小写的 `cppos`。

可笔者每次看完输出都得手动结束 QEMU。要是咱们想让电脑代劳，编译完了自动跑一下内核，检查打印出来的字对不对，总得让它跑完能退出来吧？[下一篇咱们就把关机函数补上，再给内核的启动过程写个测试](./08-shutdown.md)。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="QEMU Project" title="QEMU User Documentation: Invocation" url="https://www.qemu.org/docs/master/system/qemu-manpage.html" />
<ReferenceItem :id="2" author="RISC-V International" title="SBI Specification: Binary Encoding" url="https://docs.riscv.org/reference/sbi/v3.0/binary-encoding.html" />
<ReferenceItem :id="3" author="RISC-V International" title="SBI Specification: Legacy Extensions" url="https://docs.riscv.org/reference/sbi/v3.0/ext-legacy.html" />
<ReferenceItem :id="4" author="RISC-V International" title="SBI Specification: Debug Console Extension" url="https://docs.riscv.org/reference/sbi/v3.0/ext-debug-console.html" />
<ReferenceItem :id="5" author="RISC-V International" title="RISC-V ABIs Specification: Calling Convention" url="https://riscv-non-isa.github.io/riscv-elf-psabi-doc/" />
<ReferenceItem :id="6" author="RISC-V International" title="Machine-Level ISA, Version 1.13" url="https://docs.riscv.org/reference/isa/v20250508/priv/machine.html" />
</ReferenceCard>
