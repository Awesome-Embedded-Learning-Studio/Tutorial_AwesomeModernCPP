---
title: "十毫秒以后，怎么让处理器通知内核？"
description: "从 OpenSBI 的启动信息读出计时频率，写出 RV64 的读时间指令和 SBI TIME 调用，核对时间片的绝对截止值。"
chapter: 9
order: 2
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 十毫秒以后，怎么让处理器通知内核？

上回咱们[在循环里添了一次 Yield](./01-busy.md)，写条件的时候还算了一下，等 `i` 到了循环上限的一半才让出处理器。要是笔者把循环上限从一亿改成十亿，您看，光是等到这一半就得多跑多少轮？换个咱们没见过的程序，连它要算几轮都不知道了，总不能要求内核挨个去看程序里面的循环吧？

那咱们换个问法。现在轮到 `busy` 了，咱们打算让它跑十毫秒。要是过了十毫秒它还在算，处理器能不能通知内核一声？这样内核就有机会保存它算到一半的结果，另挑个程序来跑了。咱们管分给一个进程的这段时间叫作时间片。

笔者想请您把上回留下的串口记录往开头翻翻。每回开机咱们都急着看自己打印的那几句话，这次要用的数，OpenSBI 早就替咱们打印出来了。

## 开机画面上，哪一个数能拿来算时间？

咱们回到 Ubuntu 终端，还是从原来的 `mine` 里动手。要是您刚才没留下串口记录，请把[上回带 tee 的 QEMU 命令](./01-busy.md)再跑一次。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
grep -aE 'Platform Timer Device|Runtime SBI Version|Standard SBI Extensions' build-09/coop.log
```

笔者在 QEMU 的 `virt` 上看到了这几行，您用 Ubuntu 自带的固件，后面的扩展清单和版本号可能跟这里不一样。

```text
Platform Timer Device       : aclint-mtimer @ 10000000Hz
Runtime SBI Version         : 3.0
Standard SBI Extensions     : time,rfnc,ipi,base,hsm,srst,pmu,dbcn,fwft,legacy,dbtr,sse
```

咱们看第一行末尾的 `10000000Hz`。这里的 10 MHz 说的是计时器一秒钟走一千万格。咱们以后把走一格叫作一个 tick。要是计时器的读数从 31 变成了 41，前后差了十格，那就是过了一微秒。至于这段时间里处理器执行了多少条指令，您单看计时器的差值可回答不了。

笔者想给 `busy` 十毫秒。一秒钟的一千毫秒够分多少回？您一算就知道能分一百回了。咱们拿刚才的一千万除以一百，就知道十毫秒里计时器走了十万格。这里有两个容易混的数，一个是平台告诉咱们的计时频率，另一个是咱们打算把一秒钟分成几份。想试试二十毫秒的时间片，咱们应该把一百改成五十，不能把平台的频率也改了。

请您新建 `kernel/drivers/timer_config.h`，把刚才的换算写在里面。咱们以前把页大小单独写进了配置文件，这回也把实验板用到的数集中放好，等换了平台就知道该去哪里找了。

```cpp
#pragma once

#include <stdint.h>

namespace timer {
inline constexpr uint64_t kTicksPerSecond  = 10'000'000;
inline constexpr uint64_t kSlicesPerSecond = 100;
static_assert(kSlicesPerSecond > 0 && kSlicesPerSecond <= kTicksPerSecond);
inline constexpr uint64_t kSliceTicks = kTicksPerSecond / kSlicesPerSecond;
}
```

您不妨想想，假如咱们手一滑，给 `kSlicesPerSecond` 多添了几位数，除完的整数连一格都不到，咱们要把下一次中断约在什么时候？所以笔者在这里加了个 `static_assert`，要是分母为零或者分出来的时间还不到一格，编译的时候就得报错。您要是改成一秒分三份，这个检查倒是能过，不过整数除法会舍去余数，三份加起来就比一秒少了一格。

您别看这个常量叫 `kSlicesPerSecond`，就以为内核每秒一定得调度一百次了。上篇那个 `mark` 只写了一行字就退出了，咱们难道还得等它剩下的时间用完，才能去运行别的程序吗？咱们约定的是这回准备给它多久，至于它什么时候主动回来，得看程序自己做了什么。

## 从现在起再过十万格，现在的读数是多少？

咱们在第一站请求关机的时候，给 OpenSBI 传过一个关机用的服务号。笔者的输出里第三行的 `time` 也是 OpenSBI 提供的服务，咱们这回用的就是 SBI TIME。请您看一下规范里 `sbi_set_timer` 的参数，那里有这么一句话：`stime_value is in absolute time`。固件要咱们告诉它的是计时器走到哪个数的时候通知内核。<RefLink :id="1" preview="SBI TIME 的扩展号、函数号和绝对时间参数。" />

假定咱们这次读到的是 `2'300'000`。您把 `100'000` 原样传给固件，它理解成的就是“等走到十万的时候通知一声”。可十万早就过去了呀！咱们应该告诉它的是 `2'400'000`。等下一回换进程的时候，计时器已经走到了另一个地方，咱们还得再读一回。

那这里的“现在”去哪里读？RISC-V 给咱们准备了一个叫 `time` 的寄存器，`rdtime` 就能把它的读数取出来。咱们用的是 RV64，一次能拿回整个 64 位的值。您以后看指令手册，还会看到名字很像的 `rdcycle` 和 `rdinstret`，前者读的是周期数，后者读的是已经执行完的指令数。咱们给固件报的是一个时刻，所以这里选 `rdtime`。<RefLink :id="2" preview="Zicntr 里的 RDTIME、RDCYCLE 和 RDINSTRET。" />

请您打开 `kernel/device/rv64/cpu.S`，找到原来的 `EnvironmentCall`。咱们在它返回以后插入下面两段，后面的 `WaitForInterrupt` 留在原处。新加的两个函数各自那行 `.global` 都别漏了。

```asm
.section .text.ReadTime,"ax"
.global ReadTime
ReadTime:
    rdtime a0
    ret

.section .text.EnableInterrupt,"ax"
.global EnableInterrupt
EnableInterrupt:
    csrs sie, a0
    ret
```

第一段里咱们往 `a0` 里面写了一个值，紧跟着就返回了。您拿普通的 C++ 函数想一下，调用者要的那个返回值，刚好就是咱们放在 `a0` 里的读数。到了第二段，方向反了，这回 `a0` 里放的是调用者传进来的参数，请汇编帮忙把 `sie` 里相应的位设成一。

您看 `sie` 这个名字，`s` 指的是主管态，后面的 `ie` 是中断使能的意思。咱们把哪一类中断的开关打开，处理器才有机会把对应的请求交给主管态处理。请您注意这里写的是 `csrs`，它按传进来的数把相应的位设起来，别的位保留原样。要是咱们像写 `satp` 那样来一句 `csrw`，就把整个寄存器都重写了。<RefLink :id="3" preview="CSRRS 的置位操作和 CSRS 简写。" />

## 同一条 ecall，这回往哪几个寄存器里填数？

请您打开同目录的 `cpu.hpp`。笔者把改完的文件放在下面，您对着原来的内容加就行。您看这回的服务号，足足写了八位十六进制数。原来 `Service` 用的 `uint8_t` 只有一个字节，放不下了，咱们给它换成 `uint32_t`。

```cpp
#pragma once

#include <stdint.h>

#include "kernel/abi/syscall.hpp"

namespace rv64 {
inline constexpr uintptr_t kUserEcall      = 8;
inline constexpr uintptr_t kEcallBytes     = 4;
inline constexpr uintptr_t kTimerCause     = 5;
inline constexpr uintptr_t kInterruptBit   = 1ULL << 63U;
inline constexpr uintptr_t kTimerInterrupt = kInterruptBit | kTimerCause;

enum class Service : uint32_t {
    kPutChar  = 1,
    kShutdown = 8,
    kTime     = 0x54494d45,
};

extern "C" uint64_t ReadTime();
extern "C" void     WaitForInterrupt();
extern "C" void     EnableInterrupt(uintptr_t mask);

namespace detail {
extern "C" long EnvironmentCall(uintptr_t first, uintptr_t second, uintptr_t third,
                                uintptr_t number);
}

inline long Invoke(Call call, uintptr_t first = 0, uintptr_t second = 0, uintptr_t third = 0) {
    return detail::EnvironmentCall(first, second, third, static_cast<uintptr_t>(call));
}

inline long Firmware(Service service, uintptr_t value = 0) {
    return detail::EnvironmentCall(value, 0, 0, static_cast<uintptr_t>(service));
}

inline void EnableTimer() {
    EnableInterrupt(1ULL << kTimerCause);
}
}
```

您把 `kTime` 的值按字节写成 `54 49 4d 45`，再去查一下 ASCII 表里对应的字母，拼出来的刚好是 `TIME`。这次咱们用的 SBI 接口除了要在 `a7` 里放扩展号，还得在 `a6` 里放这个扩展下面的函数号。设置定时器用的函数号正好是零，咱们把原来的 `EnvironmentCall` 再读一遍就明白了。<RefLink :id="4" preview="SBI 的寄存器传参及 a0 返回错误码的约定。" />

```asm
EnvironmentCall:
    mv a7, a3
    li a6, 0
    ecall
    ret
```

您沿着 `Firmware` 的参数 `value` 往下找，到了 `EnvironmentCall` 它就排在了最前面，所以绝对截止时间进了 `a0`。咱们把扩展号放在了末尾，进来的时候在 `a3`，`mv` 又把它送到了 `a7`。您再看紧接着的 `li`，原来早就把 `a6` 填成零了。传统的串口服务用不着它，这次倒是恰好合用。要是以后碰到了函数号不为零的服务，咱们就得另外传这个数了。

您再看看 `EnableTimer`，这里给 `EnableInterrupt` 的数是 `1ULL << 5`，写成十六进制就是咱们要的 `0x20`。因为主管态定时器中断的开关在 `sie` 的第 5 位，咱们只要把第 5 位设成一。那文件开头的 `kTimerInterrupt` 又是做什么的？等[下一篇辨认中断原因](./03-interrupt.md)的时候，咱们得拿它去跟 `scause` 里的读数比较，可别把它当成打开中断的参数传进去了。<RefLink :id="5" preview="主管态中断使能寄存器 sie 和原因寄存器 scause。" />

## 写一个开始计时的函数

咱们回到 `kernel/drivers` 里新建 `timer.hpp`。外面的调度程序只用知道这一回要开始计时了。至于用哪个寄存器读时间、怎么跟固件打交道，咱们留到 `timer.cpp` 里去写。

```cpp
#pragma once

void StartSlice();
```

接着请您在旁边新建 `timer.cpp`。咱们把刚才拿笔算的加法写进来，整个文件就这么长。

```cpp
#include "kernel/drivers/timer.hpp"

#include "kernel/device/rv64/cpu.hpp"
#include "kernel/drivers/console.hpp"
#include "kernel/drivers/timer_config.h"

void StartSlice() {
    const auto kDeadline = rv64::ReadTime() + timer::kSliceTicks;
    Require(rv64::Firmware(rv64::Service::kTime, kDeadline) == 0, "SBI TIME");
    rv64::EnableTimer();
}
```

您看，咱们刚把截止时间交给固件，马上就检查了返回值。这个零表示固件接受了请求，可没说十毫秒已经过去了。要是 `Firmware` 非得等够了十毫秒才肯返回，咱们选中的程序岂不是连一条指令都还没跑，时间就用完了？咱们得让它尽快回来，把定时器中断的开关打开，接着才好运行这次选中的用户程序。

上一个时间片要是已经到期了，那次中断请求怎么办？您回到 SBI TIME 的说明里看，把截止时间设到将来的时候，固件必须清掉待处理的定时器中断。咱们每次重新安排一个将来的时刻，也就把上回到期的事情处理掉了。不过固件只替咱们安排下一回，往后的每一回还得由咱们自己安排。

::: warning
请您暂时别在 `run_slice` 里调用 `StartSlice`。第八站的代码认得用户的 `ecall`，可咱们还没写过处理定时器中断的分支。您这会儿就把中断放进来，等到时间片用完了，咱们原来的 `Require` 就要报 `unexpected user trap` 了。
:::

## 函数还没用上，怎么知道编对了？

请您打开 `cmake/rv64.cmake`，找到给内核列源码的那一段。开头写的是 `add_executable(${kernel}`，别改到上回的用户程序清单里去了。您对着下面几行看，咱们只在 `output.cpp` 后面添了一行，编进刚写的 `timer.cpp`。

```cmake
        kernel/core/dispatch.cpp
        kernel/drivers/console.cpp
        kernel/drivers/output.cpp
        kernel/drivers/timer.cpp
        kernel/memory/page_access.cpp)
```

咱们重新构建内核，直接去看链接以前的目标文件。您要是跑到 `kernel.elf` 里去找，因为咱们给链接器开了 `--gc-sections`，没用到的函数很可能已经让它去掉了。

```bash
cd ~/cppos-lab/mine
cmake --build build-09 --target kernel
llvm-objdump -d --no-show-raw-insn build-09/CMakeFiles/kernel.dir/kernel/device/rv64/cpu.S.o
llvm-objdump -drC --no-show-raw-insn build-09/CMakeFiles/kernel.dir/kernel/drivers/timer.cpp.o
```

前一份输出里请您找 `rdtime a0` 和 `csrs sie, a0`。后一份多加了 `-r`，这样哪怕链接器还没给函数填好地址，咱们也能从旁边写的名字看出编译器想调谁。笔者从 `ReadTime` 那里往下找到了这几行。

```text
0000000000000004:  R_RISCV_CALL_PLT ReadTime
       8:       jalr    ra <StartSlice()+0x4>
       c:       lui     a1, 0x18
       e:       addi    a1, a1, 0x6a0
      12:       add     a0, a0, a1
```

说好加十万的，怎么连个 `100000` 都看不到？咱们拿 Ubuntu 终端算一下，`lui` 把 `0x18` 放到了高处，低十二位填的是零，接着 `addi` 又添了 `0x6a0`。

```bash
printf '%d\n' "$(( (0x18 << 12) + 0x6a0 ))"
```

这回您应该能看到 `100000` 了。再看 `add` 的两个来源，一个是 `ReadTime` 返回的 `a0`，一个是刚算出来的 `a1`。到这一步咱们能核对的是编出来的指令，固件还没接到过咱们的请求。

## 把现在的读数和打算约的时刻都打印出来

刚才笔者举例子用的 `2'300'000` 是随手取的。开了机等咱们真的选到 `busy`，计时器到底已经走到了哪里呢？请您给刚刚写完的工程做个副本。这回咱们不去调用 `StartSlice`，只拿出里面算截止时间的一行，借上一站的打印函数把加法两边的数都看一眼。

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/read-clock && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/read-clock/
cd ~/cppos-lab/lab/read-clock
pwd
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano kernel/core/dispatch.cpp
```

请您确认改的是 `lab/read-clock` 里的文件。如果目录已经用过了，咱们另外起个名字再做。文件头部已经有了 `cpu.hpp` 和 `console.hpp`，请您在包含 `output.hpp` 的那一行下面添上这句：

```cpp
#include "kernel/drivers/timer_config.h"
```

咱们再找到 `Kernel::run_slice` 的定义，把下面几行放在函数开头、原来的 `while` 上面。

```cpp
    const auto kNow = rv64::ReadTime();
    Print(current.name);
    Print(" now=");
    Decimal(kNow);
    Print(" deadline=");
    Decimal(kNow + timer::kSliceTicks);
    Print("\n");
```

为什么笔者要把读数单独存一次？要是只想看看现在的读数，您这么写倒是省了个变量：

```cpp
Decimal(rv64::ReadTime());
```

可您等打印完了再读一次，拿第二次的读数算截止时间，起点就变了。咱们拿截止时间减去头一次的读数，除了那十万格，还得算上中间往串口写字符的时间。

```bash
cmake -S . -B build-09 -G Ninja -DBUILD_TESTING=ON
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tail -n 10
```

笔者把从 `test` 开始的几行留在下面。您那儿开机所用的时间未必一样，咱们只对照同一行里两个数的差，再看看换行以后读数是怎么变的。

```text
test now=447102 deadline=547102
busy now=449954 deadline=549954
busy: begin
busy: end
mark now=12451400 deadline=12551400
mark: running
test now=12452761 deadline=12552761
test: both children exited
parent now=12454331 deadline=12554331
all processes reaped, free pages: 256
```

请您看 `test` 那一行。它要是用足了十毫秒，计时器的读数就该走到 `547102`。可您看下一行才 `449954`，咱们已经在给 `busy` 算时间了。因为 `test` 自己调了 `Wait`，内核早就可以把处理器给别的进程了。假如这回继续沿用原来的 `547102`，那就等于把 `test` 用剩下的时间给了 `busy`。咱们想每回选中进程都重新给足十毫秒，所以又从 `449954` 开始算了一次。

您再往下看，咱们明明已经算出了 `549954`，怎么一直到了 `12451400` 才轮到 `mark` 呀？因为笔者只把这个数打出来了，压根没告诉固件该什么时候通知内核。咱们取出选中 `mark` 和选中 `busy` 时的两次读数，再到 Ubuntu 终端里算一下差了多少格：

```bash
echo $((12451400 - 449954))
```

笔者算出来是 `12001446` 格。照刚才一秒一千万格的走法，模拟的时间已经过了一秒多。这里头还算上了打印和处理退出的时间，您不能把它全当成循环本身用掉的时间。

咱们顺便再看一眼后面的 `test`。父进程在 `Wait` 里面睡了这么久，醒过来用的还是原来的进程编号，可您看它旁边的 `deadline`，已经从 `547102` 变成了 `12552761`。原来那个截止时间早就过了，咱们当然不能拿它限制这一次的运行。您可以在 `Process` 的定义里找一找，咱们特意没有给每个进程再加个永久保存截止时间的成员。眼下咱们只有一个处理器，正在跑的进程也只有一个，等轮到别的进程，咱们给这个处理器另约一个时刻就行了。

您要是对着屏幕数打印的次数，还能发现点儿别的事情。`busy` 明明打了两次字，咱们怎么只看到一次 `busy now=`？请您回到副本里的 `run_slice`，看看打印名字的这一句在 `while` 里面还是外面：

```cpp
Print(current.name);
```

咱们每进一次 `run_slice` 才打印一次名字，可在 `while` 里面却能来来回回地进出用户态。写完开头的一行字，`busy` 还是运行中的进程，咱们就从 `while` 那儿接着绕，压根没有经过打印名字的地方。

这也是笔者想请您在这里读时间的原因。要是把打印挪到循环里的 `RunUser` 前面，您看到的就变成了每次返回用户态时的读数。两个位置中间只隔了个循环条件，可咱们打算给一次调度分配时间，还是打算给每一次系统调用之后的程序再分配时间，写出来的效果可不一样。下一篇接上定时器的时候，您不妨拿刚才的输出对着代码想一想。

请您敲 `cd ~/cppos-lab/mine` 回原工程，副本里的打印不用带回来。下一篇咱们回到[从用户态返回的那段汇编](./03-interrupt.md)，把新的返回原因认出来，再去调用刚写好的 `StartSlice`。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="RISC-V International" title="SBI v3.0: Timer Extension" url="https://docs.riscv.org/reference/sbi/v3.0/ext-time.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Zicntr and Zihpm Extensions for Counters" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/counters.html" />
<ReferenceItem :id="3" author="RISC-V International" title="Zicsr Extension for Control and Status Register Instructions" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/zicsr.html" />
<ReferenceItem :id="4" author="RISC-V International" title="SBI v3.0: Binary Encoding" url="https://docs.riscv.org/reference/sbi/v3.0/binary-encoding.html" />
<ReferenceItem :id="5" author="RISC-V International" title="Supervisor-Level ISA, Version 1.13" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
</ReferenceCard>
