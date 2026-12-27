---
title: "把寄存器排进上下文结构，0 号位置放内核栈指针"
description: "用 C++23 写出 Context，在编译时检查汇编将用到的字节偏移，给用户程序准备自己的栈。"
chapter: 4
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

# 把寄存器排进上下文结构，0 号位置放内核栈指针

请您看一眼[上回写的程序](./02-probe.md)。用户程序一上来就把 `a0` 改成了 `42`。要是这会儿 `a0` 里面恰好装着咱们要用的指针呢？

平常咱们在 C++ 里调用函数，编译器会替咱们想办法。比如您有个局部变量在函数返回以后还要用，编译器可以把它放在调用者的栈上，或者选一个被调用的函数必须负责恢复的寄存器。可上回咱们写的用户程序连 `ret` 都没有，笔者凭什么指望它替内核把寄存器恢复好呢？

## 从 C++ 这边看，咱们还想像调用函数一样用它

笔者想在 `KernelMain` 里写这么一行。您不用急着往工程里添，咱们看看调用前后各缺什么。

```cpp
const auto kTrap = RunUser(&context, space.satp());
```

进入 `RunUser` 的时候，咱们在内核栈上，`ra` 里留着回到 `KernelMain` 的地址。待会儿用户程序要用自己的 `ra`，那就请 `RunUser` 把内核的返回地址和其他要恢复的寄存器放到内核栈里。可用户程序也得用自己的栈呀。要是咱们只把内核的栈指针存回内核栈里，等 `sp` 换成了用户的栈指针，咱们又该从哪儿找回原来的内核栈呢？

笔者打算另外准备一个 C++ 对象，专门记下用户程序停下来时的指令地址和整数寄存器的值。哪天咱们想让它接着跑，就把保存的值装回去。平时说的上下文（context），指的就是接着运行需要的状态。眼前这个程序一次就跑完了，咱们倒过来用它，把第一次运行需要的初值填进去。

您可能要问了，这个对象也是 `KernelMain` 的局部变量，不还在内核栈上吗？没错。咱们得另外找个用户程序改不了的寄存器存对象的地址。有了这个地址，咱们就能找到对象里保存的内核栈指针了。

咱们照着 RV64 整数寄存器的编号，从 `x0` 一直排到了 `x31`。可您给 `x0` 写个数试试？下回读出来的还得是零。所以咱们根本不用保存用户的 `x0`，空出来的 0 号位置正好给内核用。<RefLink :id="1" preview="标准整数寄存器的编号、别名和跨调用保存要求。" />

## 让汇编能按编号找到 a0

请您在 Ubuntu 里新建头文件，咱们分两段写。第一段把寄存器在内存里面的位置定下来。

```bash
cd ~/cppos-lab/mine
nano kernel/device/rv64/trap.hpp
```

```cpp
#pragma once

#include <stddef.h>
#include <stdint.h>

struct Arguments {
    uintptr_t first;
    uintptr_t second;
    uintptr_t third;
    uintptr_t reserved[4];
    uintptr_t call;
};

struct Context {
    uintptr_t kernel_sp;
    uintptr_t ra;
    uintptr_t sp;
    uintptr_t gp;
    uintptr_t tp;
    uintptr_t temp[3];
    uintptr_t saved[2];
    Arguments args;
    uintptr_t saved_high[10];
    uintptr_t temp_high[4];
    uintptr_t pc;
};
```

笔者建议您现在就在纸上写下 `0 1 2 3 4`，在每个编号下面写上对应的成员名 `kernel_sp`、`ra`、`sp`、`gp` 和 `tp`。最后的 `gp` 和 `tp` 分别是全局指针和线程指针，咱们这个用户程序暂时用不着。再数过三个临时寄存器和两个要跨调用保存的寄存器，您就数到了 `x10`，它的别名正是 `a0`。

请您再数一回 `Arguments`。开头的 `first`、`second` 和 `third` 依次对应 `a0`、`a1` 和 `a2`。中间咱们给 `a3` 到 `a6` 留了四格，末尾的 `call` 对应 `a7`。以后咱们可以在这里找用户填的调用号。眼下的程序没给 `a7` 赋值，您可别去 `call` 里找异常编号 8，那是处理器报告的陷入原因。

再往后咱们还有 `s2` 到 `s11` 和 `t3` 到 `t6`。您会发现 `s0` 和 `s1` 放在了 `args` 前面，剩下的却跑到后面去了。因为这些别名对应的编号本来就不连续，笔者宁愿多写两个数组。这样咱们在汇编里拿寄存器编号乘以 8 就能算出它的偏移。最后的 `pc` 不属于这 32 个寄存器，咱们把它放在偏移 `32 × 8 = 256` 的地方。

纸上这么数当然没问题。那 C++23 编译器把这些成员排完了，真的把 `args` 放在离开头 80 字节的地方了吗？请您在同一个头文件后面接着写：

```cpp
inline constexpr size_t kRegisters             = 32;
inline constexpr size_t kFirstArgumentRegister = 10;
inline constexpr size_t kCallRegister          = 17;
static_assert(offsetof(Context, pc) == kRegisters * sizeof(uintptr_t));
static_assert(offsetof(Context, args) == kFirstArgumentRegister * sizeof(uintptr_t));
static_assert(offsetof(Context, args) + offsetof(Arguments, call) ==
              kCallRegister * sizeof(uintptr_t));

struct Trap {
    uintptr_t cause;
    uintptr_t value;
};

extern "C" Trap RunUser(Context* context, uintptr_t satp);
```

咱们在 `Context` 和 `Arguments` 这样的标准布局结构体上用 `offsetof`，得到的是成员离对象开头的字节数，编译器为了对齐而填进去的字节也算在内。您看第三个检查，`call` 在 `Arguments` 里面偏了 56 字节，还得加上 `args` 在 `Context` 里面的 80 字节，才是汇编要用的 136 字节。<RefLink :id="2" preview="C++23 的 offsetof 以字节计入成员前面的填充。" />

这几个检查也有管不到的地方。比如您把 `ra` 和 `sp` 两行对调，后面的 `args` 仍然在原处，刚才写的三个断言都会放行。所以笔者想请您在 Ubuntu 里单独验算一下 `sp` 和末尾的 `t6`，用的是工程外的小文件：

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
mkdir -p ~/cppos-lab/lab
nano ~/cppos-lab/lab/layout-04.cpp
```

```cpp
#include "kernel/device/rv64/trap.hpp"

static_assert(sizeof(uintptr_t) == 8);
static_assert(offsetof(Context, kernel_sp) == 0);
static_assert(offsetof(Context, sp) == 16);
static_assert(offsetof(Context, temp_high) + 3 * sizeof(uintptr_t) == 248);
```

```bash
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei \
    -mabi=lp64 -std=c++23 -ffreestanding -I. -fsyntax-only \
    ~/cppos-lab/lab/layout-04.cpp
```

咱们这里只用 Clang 随带的基础头文件。`-I.` 把当前目录加到了头文件搜索路径里，这样编译器才能找到工程里的 `kernel`。加了 `-fsyntax-only` 以后，咱们检查完就停下来了。您也可以故意把实验文件里的 `16` 改成 `8` 再编一遍，看看编译器把哪个比较式报了出来。试完请您改回 `16`，重新编到不报错了再往下写。

## 把用户栈顶填进去

咱们回到 `boot/kernel.cpp`。请您找到原来包含 `console.hpp` 的那一行，咱们在它上面添上刚写好的头文件，改完了这两行挨在一起：

```cpp
#include "kernel/device/rv64/trap.hpp"
#include "kernel/drivers/console.hpp"
```

请您保留原来的两个外部声明。咱们再往下找到 `KernelMain` 里面那层花括号。出了这层花括号，咱们检查页数和关机的代码都不用改。现在请您从 `Space space;` 一直选到 `Print(" bytes ready\n");`，把选中的内容换成下面这段：

```cpp
        Context context{};
        context.pc = memory::kImageBegin;
        context.sp = memory::kUserTop;
        Space space;
        Require(space.create() && space.map(context.pc, Access::kExecute, kProbe, kProbeSize),
                "code");
        Require(space.map(context.sp - memory::kPageSize, Access::kWrite), "stack");
        Print("entry: ");
        Decimal(context.pc);
        Print(" stack: ");
        Decimal(context.sp);
        Print("\n");
```

您打开 `kernel/memory/page_config.h` 就能找到入口 `0x10000` 和栈顶 `0x800000`。欸，咱们在 `Space::walk` 里面刚写过，大于等于 `kUserTop` 的地址都得拒绝，怎么现在还给 `sp` 填了这么个数？

咱们回忆一下第 1 站看过的函数开头。刚进函数就从 `sp` 里减掉了栈帧的大小，然后才往腾出来的地方存东西。栈往低地址长，空栈的 `sp` 指在末尾再往后一个字节，所以此时还没人去读写 `0x800000`。

假如咱们的函数要用 16 字节，减完以后 `sp` 就落到了 `0x7ffff0`。从这儿数到 `0x7fffff` 正好是咱们要的 16 字节，都在刚才映射的 `0x7ff000` 到 `0x7fffff` 里面。您别看配置里还有 `kStackPages`，这回咱们只调了一次 `map`，就只给了一页。

::: warning
请您别把 `context.sp` 填成 `&context`，那是内核栈上一个对象的地址，用户态连访问它的权限都没有。要是您拿 `0x800000` 直接去 `map`，就超出了允许映射的范围，串口报的会是 `panic: stack`。咱们要减掉一页的是传给 `map` 的起点，用户的初始栈顶仍留在上界。
:::

```bash
cd ~/cppos-lab/mine
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
cmake --build build-04 --target run
```

笔者读到的是 `entry: 65536 stack: 8388608`。咱们的 `Decimal` 用十进制打印，所以您看到的入口和栈顶换了个写法。到这儿咱们也只是在给一个对象的成员赋值，处理器的 `sp` 还好好地指着内核栈呢。

您再看一眼开头那行 `RunUser`。按这里 RV64 的 LP64 调用约定，咱们用 `a0` 传上下文指针，用 `a1` 传 `satp` 的值。等用户程序跑起来了，`a0` 又归用户用了。要是咱们还指望靠 `a0` 找到上下文，读出来的怕是个 `42`。

等 `RunUser` 返回的时候，咱们又得把 `a0` 腾出来了。因为它返回的 `Trap` 只有两个机器字，按同一个约定咱们就用 `a0` 和 `a1` 带回去。前者装的是处理器报告的陷入原因 `cause`，后者装的是附加信息 `value`。您想在 C++ 里读到用户的 `42`，要找的地方是 `context.args.first`。<RefLink :id="3" preview="整数参数及不超过两个机器字的聚合类型如何传递和返回。" />

咱们现在有了函数声明，也准备好了两个实参。下一篇请您[动手写 RunUser 的前半截](./04-satp.md)，让处理器用上咱们建好的页表。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="RISC-V International" title="RISC-V ABIs: Register Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-register-convention.html" />
<ReferenceItem :id="2" author="cppreference" title="offsetof" url="https://en.cppreference.com/w/cpp/types/offsetof.html" />
<ReferenceItem :id="3" author="RISC-V International" title="Procedure Calling Convention: Integer Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
</ReferenceCard>
