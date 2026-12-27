---
title: "给系统调用编号，内核和程序约好一张号码表"
description: "从第五站的退出请求出发，给 write 分配编号，按寄存器辨认用户请求和固件调用。"
chapter: 6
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

# 给系统调用编号，内核和程序约好一张号码表

请您把[上回写的退出函数](../ch05-elf/07-exit.md)和内核输出一个字符的函数放在一起看。笔者把两边各自调用的那一行摘出来了。

```cpp
// user/runtime/runtime.cpp，Exit 里面
rv64::Invoke(Call::kExit, code);

// kernel/drivers/console.cpp，Put 里面
rv64::Firmware(rv64::Service::kPutChar, static_cast<unsigned char>(byte));
```

咱们给 `kExit` 编了个 1，您再去 `kernel/device/rv64/cpu.hpp` 里看看 `kPutChar` 的值，居然也是同样的 1。更奇怪的是，您顺着 `Invoke` 和 `Firmware` 往下找，咱们两边用的都是 `EnvironmentCall`。那上回用户程序退出时交给内核的 42，怎么没给串口打出个星号来？

## 哪一边执行了 ecall

请您回到 WSL2 的 Bash，跑一回第五站的程序。假如上回把 `g_seed` 改成了 41，您得把它改回 40，也请去掉 `boot/kernel.cpp` 里试验用的打印。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-05 --target run
```

您往上翻几行，找 OpenSBI 打印的 `MEDELEG`。笔者这里读到的是：

```text
Boot HART MEDELEG           : 0x0000000000f4b509
```

咱们以前看过 `scause`，知道它告诉内核刚才发生了什么。可处理器怎么知道这次异常该交给谁呢？咱们从 `medeleg` 里就能读出机器态 M 把哪些异常委托给了主管态 S。您把最低位算作第 0 位，每种异常的编号也就是它在这个寄存器里的位号。用户态 U 执行 `ecall` 引发的异常号是 8，主管态执行同一条指令引发的却是 9。<RefLink :id="1" preview="机器态异常委托和来自不同特权级的环境调用" />

咱们用 Bash 算一下，您可以把下面的数换成自己读到的值。

```bash
d=0x0000000000f4b509
printf 'U: %d  S: %d\n' "$(( (d >> 8) & 1 ))" "$(( (d >> 9) & 1 ))"
```

```text
U: 1  S: 0
```

请您看 `d >> 8`，咱们把原来第 8 位的值挪到了最低位。咱们再和 1 做按位与，就只留下了最低位的值。右边的表达式道理一样，只不过咱们取的是第 9 位。您如果用的固件不同，整个数不一定和笔者的一样，咱们关心的只有第 8 位和第 9 位。

现在咱们知道第 8 位是 1 了。所以用户程序一执行 `ecall`，处理器就进了 S 态，从 `stvec` 指定的 `from_user` 开始执行。咱们的内核读到 `scause` 是 8，才去解释用户的 `a7`。像这样由用户程序按约定向内核提出的请求，咱们就叫它系统调用。

这里笔者想请您留意 `stvec` 是谁写的。您打开 `kernel/device/rv64/trap.S`，找一找 `RunUser` 里挨在一起的两条指令 `la t0, from_user` 和 `csrw stvec, t0`。咱们还没来得及运行用户程序，内核就把回来的入口写好了。那用户程序还能决定什么呢？它可以选在什么时候执行 `ecall`，也可以挑自己要带的参数。至于进入主管态以后的头一条指令在哪儿，咱们可没交给用户程序决定。

如果您写过函数指针，可能会想让 `Main` 直接拿内核的 `Put` 地址跳过去。普通跳转指令改的是接下来执行指令的地址，咱们可没因为跳了一次就从 U 态变成 S 态。再看 `Space::create` 给内核代码建立的映射，咱们只给了读取和执行的权限，没有给用户访问的 `kUser`。所以即使您算出了 `Put` 的地址，处理器在 U 态连它的第一条指令都取不到。要是咱们随便给它加上 `kUser`，还把整个内核代码区变成了用户能直接读取的地方。咱们用 `ecall` 的时候就用不着做这样的让步。<RefLink :id="4" preview="主管态陷入入口与用户页访问权限" />

等咱们的内核自己要输出一个字符，它已经在 S 态了。因为刚才读到的第 9 位是零，所以这回处理器进的是 M 态，轮到 OpenSBI 解释寄存器里的 `a7`。咱们这里用的是旧版 SBI 的控制台服务，编号 1 表示输出 `a0` 里的字符。<RefLink :id="2" preview="旧版 SBI 的 Console Putchar 编号为 1" />

笔者用 OpenSBI 1.8.1 的时候，在启动信息的 `Standard SBI Extensions` 里找到了 `legacy`。可换到 Ubuntu 上的 OpenSBI 1.3，连这一行都找不到了。您别光顾着往上翻，看看刚才的串口末尾还有没有 `user image released`。咱们从内核的 `Print` 跟到开头的 `Put`，这些字符明明就是靠编号 1 打出来的呀。要是您换成了不提供旧接口的固件，咱们才得另写输出的办法。

您也可以从返回的方向再想一遍。固件打完了一个字符，要回到发出请求的 S 态内核，机器态的异常返回用的是 `mepc` 和 `mret`。那咱们在 `from_user` 里保存的 `sepc` 呢？那是用户程序发出请求时留下的地址。等咱们决定让用户程序继续跑的时候，才用得上这个地址。

您看上回咱们只实现了退出，怎么 `ELF entry: 42` 还是一个字也没少？因为固件每打完一个字符就回到了内核，接着请固件打下一个字符的也是内核，根本轮不到已经退出的用户程序。

::: warning 号码相同也不能互相代用
要是您把内核的 `Put` 搬到用户程序里，让它去执行编号 1 的 `ecall`，处理器看到的仍然是从 U 态发出的请求。咱们的内核会把字符值当成退出值。
:::

## 把空出来的 0 号用上

请您打开 `kernel/abi/syscall.hpp`，保留文件开头的 `#pragma once` 和 `<stdint.h>`，把原来的 `enum class Call` 换成下面这样。咱们把 `kReserved` 改成了 `kWrite`，上回的退出编号不用动。

```cpp
enum class Call : uintptr_t {
    kWrite   = 0,
    kExit    = 1,
    kInvalid = UINTPTR_MAX,
};
```

您还记得咱们怎么把 42 交给内核的吗？一个数放进 `a0` 就够了。可要请内核打印 16 个字节的文字，咱们光给个起始地址行不行？笔者要是只想打印这一行的前五个字节，内核一直读到字符串结尾可就多打了。所以咱们还得给个长度。

| 用户要做什么 | 交给 `a7` 的编号 | 进入内核时的 `a0` | 进入内核时的 `a1` | 回到用户程序时的 `a0` |
| --- | --- | --- | --- | --- |
| `Write` | 0 | 用户缓冲区的地址 | 字节数 | 成功时是写入的字节数，失败时是 -1 |
| `Exit` | 1 | 退出值 | 不用 | 不再返回 |

这里的编号都是咱们自己定的。您在 `kernel/device/rv64/cpu.hpp` 里能看到，`Invoke` 把调用编号挪到了普通函数的第四个参数上。假如咱们写的是 `rv64::Invoke(Call::kWrite, address, 16)`，实际交给汇编函数的就相当于下面这一句：

```cpp
rv64::detail::EnvironmentCall(address, 16, 0, 0);
```

咱们用 RV64 的整数调用约定，前四个这样的参数依次进 `a0` 到 `a3`。您再打开 `kernel/device/rv64/cpu.S`，就知道为什么还要把 `a3` 搬到 `a7` 了。普通函数调用和咱们约好的系统调用把编号放在了不同的位置。<RefLink :id="3" preview="整数参数和返回值所用的寄存器" />

```asm
EnvironmentCall:
    mv a7, a3
    li a6, 0
    ecall
    ret
```

您可以对着 `kernel/device/rv64/trap.hpp` 数数看，`Arguments` 的 `first` 和 `second` 对应的正好是 `a0` 和 `a1`，中间的 `third` 和 `reserved[4]` 占了五个位置，咱们才能从末尾的 `call` 拿到 `a7`。这次咱们仍然不用改保存寄存器的汇编。

## 改了共享头文件，退出还能用吗

咱们在新的目录里构建 C++23 工程。跑的还是上回的 `probe`，所以您应该仍能看到 42。要是您换了个终端就找不到裸机头文件了，请核对下面导出的目录。目录改对了还不行的话，您再给配置命令加上 `-DCPPOS_RV64_CXX_HEADERS="$CPPOS_RV64_CXX_HEADERS"`，把缓存中的旧值也改掉。

刚才咱们跑的是 `build-05` 里的内核，下面却要新建 `build-06` 了。要是您手动指定过 OpenSBI，咱们每换一个构建目录就得重新告诉 CMake 固件在哪儿。请您给 `cmake -S` 那行再加上 `-DCPPOS_SBI=...`，把省略号换成原来用的固件绝对路径。您直接运行 QEMU 的时候，就把 `-bios default` 里的 `default` 换成同一个绝对路径。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake -S . -B build-06 -G Ninja
cmake --build build-06 --target run
```

```text
ELF: .data + .bss + stack argument verified
ELF entry: 42
user image released
```

## 让两个 1 号请求都带着 42 跑一次

刚才咱们读的是寄存器的设置。如果您跟笔者一样，觉得光看一个十六进制的数还不够直观，咱们不妨真在用户程序里调一次 `Firmware`。笔者要故意把两个调用的参数也写成一样的。等它们都执行过了，您数数屏幕上到底打出来几个星号。

试完咱们还要接着用第五站的 `probe`。请您在 Bash 里把马上要动的两个文件各存一份。这里笔者用 `mktemp -d` 在实验目录下另建一个空目录，您哪怕做过好几次也不会盖掉上回的备份。

```bash
cd ~/cppos-lab/mine
mkdir -p ~/cppos-lab/lab/ch06
save=$(mktemp -d ~/cppos-lab/lab/ch06/numbers.XXXXXX)
cp boot/kernel.cpp user/diagnostics/probe.cpp "${save:?}/"
printf '%s\n' "$save" > ~/cppos-lab/lab/ch06/numbers.path
printf '%s\n' "$save"
```

请您在 `boot/kernel.cpp` 的 `run_image` 里找到调用 `RunUser` 的那一行。咱们要看它刚返回时的寄存器值，所以就紧接着这行、赶在定义 `kExpected` 之前插入下面几行。这里咱们用内核原有的 `Decimal` 打印数字，末尾的 `Put` 则单独打一个星号。

```cpp
    Print("cause=");
    Decimal(kTrap.cause);
    Print(" call=");
    Decimal(static_cast<uintptr_t>(context.args.call));
    Print(" a0=");
    Decimal(context.args.first);
    Print(" a1=");
    Decimal(context.args.second);
    Print("\n");
    Put('*');
    Print("\n");
```

您可以用 `cmake --build build-06 --target run` 再看一眼原来的 `probe`。笔者在第五站的输出上面多看见了两行：

```text
cause=8 call=1 a0=42 a1=0
*
```

请您别忙着改 `Put`。咱们现在读到的 42 还是 `probe` 用 40 加 2 算出来的，打印星号则是内核自己的决定。您看 `Put` 的实参就知道，哪怕 `probe` 算出的是别的数，咱们也让它打一个 `'*'`。这个字符在咱们用的编码里正好就是十进制的 42。

下面请您把 `user/diagnostics/probe.cpp` 全文临时换掉。笔者把最后的 `return` 故意写成了 7。假如用户程序真的能请固件打出一个星号，按咱们平时调用函数的经验，打完就该轮到下一行的 `return 7` 了。那样的话内核就该收到退出值 7，原来要求等于 42 的 `Require` 也该报错了。

```cpp
#include "user/runtime/runtime.hpp"
#include "kernel/device/rv64/cpu.hpp"

int Main([[maybe_unused]] const char* args) {
    rv64::Firmware(rv64::Service::kPutChar, 42);
    return 7;
}
```

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-06 --target run
llvm-objdump -d build-06/kernel-programs/probe.elf
```

```text
cause=8 call=1 a0=42 a1=0
*
ELF: .data + .bss + stack argument verified
ELF entry: 42
user image released
```

您数数看，怎么还是只有一个星号？更奇怪的是，咱们连 `.data` 和 `.bss` 的检查都删了，终端居然还敢说验证通过了！您回头看内核的 `Require`，它能判断的只有陷入原因、请求编号和退出值。至于用户程序怎么得到这个 42，咱们的内核并不知情。那句英文是内核按第五站的实验写好的，换了用户程序，您就不能再把它当成实验结果了。

笔者把用户 ELF 里跟 7 有关的几条指令也摘了出来。请您按自己文件里的 `li a0, 0x2a` 找到调用的位置。

```text
   1003c: 02a00513     li a0, 0x2a
   10040: 4685         li a3, 0x1
   10042: 4581         li a1, 0x0
   10044: 4601         li a2, 0x0
   10046: 00000097     auipc ra, 0x0
   1004a: fe8080e7     jalr -0x18(ra) <.text+0x2e>
   1004e: 451d         li a0, 0x7
```

您看，编译器确实替咱们生成了准备返回 7 的指令。问题出在它前面的跳转，`0x10046 - 0x18` 把咱们送到了 `0x1002e` 的 `EnvironmentCall`。等里面的 `ecall` 把处理器交给内核，内核看到的仍然是来自 U 态的 1 号请求。它按第五站的写法处理完退出就收回了用户页，哪里还有机会让用户程序跑到 `0x1004e`？

您也许觉得刚才那句 `#include` 就不该写。要是咱们不把 `kernel/device/rv64/cpu.hpp` 给用户程序用，是不是就能禁止它随便请求服务了？您看上面的几行机器指令，处理器执行它们的时候，哪里还找得到头文件？用户程序完全可以按自己的想法准备寄存器。咱们给 C++ 程序员起的 `Service` 和 `Call` 两个类型名，方便的是编译时把两套接口用对。到了运行时，能把这两次请求送往不同地方的是处理器当时的特权级和异常委托设置。

## 试着发一个内核还不会处理的请求

请您再改一次刚才的 `Main`，仅把调用 `Firmware` 的一行换成下面这句，后面的 `return 7` 仍然留着。

```cpp
    rv64::Invoke(Call::kWrite, 42, 16);
```

咱们还是用同一个 42，只是它现在表示从地址 42 开始取 16 个字节。您也许要问，咱们在第零页根本没有映射，为什么还敢传这个地址？请您看清楚这里传的是整数，用户程序自己没有去读地址 42 的内容。至于内核怎么处理用户给的地址和长度，咱们马上就能看到。

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-06 --target run
```

```text
cause=8 call=0 a0=42 a1=16
*
panic: ELF entry
```

您把现在的 `cause` 跟上回的对照一下，咱们虽然把调用编号从 1 改成了 0，处理器报告的异常号却没有跟着变。它只报告用户程序执行了 `ecall`，并不负责检查 `a7` 里的请求咱们实现过没有。内核倒是认出了不对劲。咱们上回给 `Require` 写的条件是 `context.args.call == Call::kExit`，现在光是比较编号就失败了，哪儿还有机会去读地址 42 的内容？

要是您得到的是 `cause=8 call=0 a0=16 a1=42`，请您查一查传给 `Invoke` 的后两个参数。地址和长度用的都是 `uintptr_t`，所以就算您把顺序写反，编译器也未必能替咱们发现。等内核真要取文字了，这个差别可就大了。

请您用刚才的备份把两个文件恢复。咱们改好的 `syscall.hpp` 不在备份里，所以这回重新构建时还会保留新增的 `kWrite`。

```bash
cd ~/cppos-lab/mine
read -r save < ~/cppos-lab/lab/ch06/numbers.path
cp "${save:?}/kernel.cpp" boot/kernel.cpp
cp "${save:?}/probe.cpp" user/diagnostics/probe.cpp
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-06 --target run
```

等您看到 `ELF entry: 42`，也看不到试验时的星号了，咱们再回到刚才那个地址。要是用户真让咱们从 42 开始读，内核怎么判断它有没有权利读？请您接着看[内核从哪张页表里找文字](./02-user-address.md)。

<ReferenceCard title="参考文献">
  <ReferenceItem :id="1" author="RISC-V International" title="Machine-Level ISA: Machine Trap Delegation Registers, Environment Call and Breakpoint" url="https://docs.riscv.org/reference/isa/v20250508/priv/machine.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="SBI v3.0: Legacy Extensions" url="https://docs.riscv.org/reference/sbi/v3.0/ext-legacy.html" />
  <ReferenceItem :id="3" author="RISC-V International" title="Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
  <ReferenceItem :id="4" author="RISC-V International" title="Supervisor-Level ISA: stvec and Sv39 page permissions" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
</ReferenceCard>
