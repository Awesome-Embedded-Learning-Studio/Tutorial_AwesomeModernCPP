---
title: "把内存池搬到 Blue Pill：从链接错误到串口验证"
description: "给 ZerOS 的 Blue Pill 固件加一次内存块复用实验，查清链接时谁提供 memset、谁负责初始化对象，再从符号表和 Renode 串口核对内存用量与运行结果。"
chapter: 1
order: 5
tags:
  - stm32f1
  - intermediate
  - 内存管理
  - 链接器
  - renode
difficulty: intermediate
platform: stm32f1
cpp_standard: [23]
reading_time_minutes: 18
prerequisites:
  - "Make/Destroy:类型化的出生入死与编译期防线"
related:
  - "一秒钟的定义权:tick、回绕算术与到期队列"
---

# 把内存池搬到 Blue Pill：从链接错误到串口验证

您把 ZerOS 编成 Blue Pill 的固件，放进 Renode 跑，串口每秒都能打出一行 `tick`。那咱们刚写完的 `Make` 和 `Destroy`，在这块模拟的 Blue Pill 上也能用了吧？

您打开 `example/main.cpp` 看看，原来的 `main` 连内存池都没用到。哪怕咱们把归还内存块的代码写错了，串口照样会报时。这回咱们给 `main` 加一小段代码，拿一块内存存下 `42`，归还后再申请一块，把 `7` 写进去。两次拿到的地址相同，新值也读对了，咱们才让串口报喜。

后面咱们还要故意改坏几处，让链接器报错。请您另外选个目录，取一份 [ZerOS 的实验版本](https://github.com/Awesome-Embedded-Learning-Studio/ZerOS/commit/b4a5daffe8d8e963c8e44ebbcd85da67a59c1175)，保留您一路跟写的工程。下文咱们都在这个新副本的根目录里操作。

```shell
git clone https://github.com/Awesome-Embedded-Learning-Studio/ZerOS.git zeros-pool
cd zeros-pool
git switch --detach b4a5daf
```

## 准备设备头 {#device-headers}

您在 `example/main.cpp` 里能看到 `#include "stm32f1xx.h"`。咱们要通过这个设备头拿到芯片的寄存器定义。它藏得有点深，ZerOS 把 STM32CubeF1 当作子模块，STM32CubeF1 又把 CMSIS 设备库当作自己的子模块。

咱们用上面正常克隆、没有启用稀疏检出的新副本来做。普通的 `submodule update --init` 只取一层，所以取完 STM32CubeF1，咱们还要用 `git -C` 让 Git 到它的目录里取设备库。您在副本根目录执行下面的命令，看看最后能不能列出 `stm32f1xx.h`：

```shell
git submodule update --init third_party/STM32CubeF1
git -C third_party/STM32CubeF1 submodule update --init Drivers/CMSIS/Device/ST/STM32F1xx
ls third_party/STM32CubeF1/Drivers/CMSIS/Device/ST/STM32F1xx/Include/stm32f1xx.h
```

## 第二次申请，还能拿到原来那块内存吗

咱们沿用[搭建工程时的环境](../00-why-rtos/02-bringup-and-linker-bans.md)，用 Arm GNU 工具链编译 C++23，目标是 STM32F103C8T6。下面咱们让 CMake 生成 Ninja 的构建文件，请您确认已经装好了 Ninja。趁着还没动源码，您把原来的固件编一遍，记下链接器报的 Flash 和 RAM 用量。等会儿咱们拿同一套工具编加了内存池的固件，才好比较。

```shell
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arch/arm-none-eabi.cmake
cmake --build build --target zeros-bluepill -j 4
```

现在请您打开 `example/main.cpp`，在原有的 `#include "uart.hpp"` 下面，`SysTick_Handler` 的定义之前，插入这段代码：

```cpp
#include "ZerOS/kernel/mem/bitmap_allocate.hpp"
#include "ZerOS/kernel/mem/typeable.hpp"

constinit ZerOS::memory::BitmapPool<64, 8, true> pool{};

bool check_pool()
{
    using namespace ZerOS::memory;
    auto first = Make<unsigned>(pool, 42u);
    if (!first || **first != 42u) {
        return false;
    }
    auto* address = *first;
    if (Destroy(pool, address) != MemoryAllocationError::Ok) {
        return false;
    }
    auto second = Make<unsigned>(pool, 7u);
    if (!second) {
        return false;
    }
    const bool reused = *second == address && **second == 7u;
    return Destroy(pool, *second) == MemoryAllocationError::Ok && reused;
}
```

这里您会看到两种取值的写法。`Make<unsigned>` 返回的 `std::expected` 里装着指针，所以咱们检查成功后，用 `*first` 拿到地址，再用 `**first` 读出 `42`。调过 `Destroy`，原来那个 `unsigned` 的寿命就结束了。咱们留下地址作比较，下一次读数用的是新拿到的 `**second`。

池里明明有八块，咱们凭什么要求它发回同一块呢？您回想一下[定长块池找空位的办法](./03-block-pool.md)，它从编号最小的空闲块找起。咱们在空池里拿走第 0 块，随即归还，中间也没人来申请，那下一次找到的仍然是第 0 块。要是以后您改成轮流发块的算法，这个判断就得跟着改。

咱们把结果送到串口。在 `main` 里找到 `ZerOS::board::uart1_init();`，紧挨着在下一行加上：

```cpp
    ZerOS::board::print(check_pool() ? "pool: reuse OK\r\n" : "pool: FAIL\r\n");
```

这样咱们跑 `check_pool()` 时，串口已经能用了，`SysTick_Config` 还没执行。您再编一次：

```shell
cmake --build build --target zeros-bluepill -j 4
```

我用这次实验的 GCC 编译刚改好的 `main.cpp`，还没到链接那一步，编译器就报错了。下面摘录的是两条诊断的正文：

```text
error: 'constinit' variable 'pool' does not have a constant initializer
error: 'ZerOS::memory::BitmapPool<64, 8, true>()' is not a constant expression because it refers to an incompletely initialized variable
```

`pool{}` 后面这对花括号，咱们明明已经写了。您再看第二条的末尾，编译器说还有东西没初始化完整。这个提交里，`BitmapPool` 的构造函数写的是 `constexpr BitmapPool() = default;`，但放八个块的字节数组还没有[上一篇末尾加的那对花括号](./04-make-destroy-and-guards.md)。

不同工具链在这里的表现可能有差别。即使您编过了，也请打开 `include/ZerOS/kernel/mem/bitmap_allocate.hpp`，把第 169 行的数组声明改成下面这样，后面的实验都保留这一改动：

```cpp
    ALL_ALIGNED std::byte buffer_[BUFFER_SIZE]{};
```

现在咱们明确给数组里的每个字节都填了初值零。`constinit` 要求这个全局池能在静态初始化阶段准备好，要是做不到，编译器就报错。您把刚才的构建命令再跑一遍，这回能链接出 `zeros-bluepill.elf` 了。可咱们在开发电脑上跑单元测试的时候，压根儿没写过启动代码，到这里是谁在替咱们干活呢？

## 归还一块内存，怎么还得找 `memset`

咱们沿着 `Destroy` 往下找。它把块交给 `raw_deallocate`，后者更新完位图，接着就调用 `poison_block`。咱们实例化池时把第三个模板参数写成了 `true`，所以它会执行 `bitmap_allocate.hpp` 第 151 行：

```cpp
            memset(p, std::to_integer<int>(POISON_VALUE), BLOCK_SIZE);
```

这回咱们归还的虽然只是一个 `unsigned`，`memset` 却要把整块 64 字节都写成 `0x67`。等咱们再次申请这块内存，池会检查这些字节有没有变。要是有人在归还之后又写了这块内存，检查发现内容变了，第二次 `Make` 就会失败。

您在 `src/board/stm32f103_bluepill/startup.cpp` 里找一下 `memset`，它就在 `extern "C"` 里面。咱们做个对照，在 `void* memset(` 那一行上方加 `#if 0`，在这个函数结尾的右花括号下方加 `#endif`。记得让 `extern "C"` 自己的右花括号留在外面。重新构建：

```shell
cmake --build build --target zeros-bluepill -j 4
```

这回咱们能编出目标文件，等链接器要给调用指令找地址时，才报了错。下面摘的是链接诊断里给出的函数名和缺少的符号：

```text
in function `ZerOS::memory::BitmapPool<64u, 8u, true>::poison_block(unsigned int)':
undefined reference to `memset'
```

`bitmap_allocate.hpp` 明明已经包含了 `<cstring>`，怎么还会找不到 `memset`？您看，头文件里的声明够编译器检查咱们传的参数，可链接器得找到函数的实现。咱们翻到板包 `src/board/stm32f103_bluepill` 下的 `CMakeLists.txt`，就能看到链接命令里有个 `-nostdlib`。加了它，GCC 就不会自动带上标准启动文件和标准库了。<RefLink id="1" preview="GCC 链接选项：-nostdlib 与 memset" />

所以这个工程自己在 `startup.cpp` 里实现了 `memset`，还用 `extern "C"` 让它按 C 的方式链接。请您去掉刚加的 `#if 0` 和 `#endif`，让这个实现重新参加编译。接下来咱们只动 `main.cpp`，看一个根本没有调用 `Make` 的变量，怎么也能让链接失败。

## 谁来替全局变量读这一次值

咱们在 `example/main.cpp` 的 `pool` 定义和 `bool check_pool()` 之间加两行：

```cpp
volatile unsigned seed = 7;
unsigned ticket = seed;
```

要是直接写 `unsigned ticket = 7;`，编译器早就知道该放什么值了。这里咱们偏要读一次 `volatile` 变量，让 `ticket` 的初值取决于运行时那次读取。您再编一遍：

```shell
cmake --build build --target zeros-bluepill -j 4
```

这次您会在链接诊断里读到这么一句，原文摘录如下：

```text
runtime global constructors banned (use constinit)
```

咱们连个类都没写，哪儿来的构造函数？您在板包的 `link.ld` 里搜这句话就明白了。报错的文字是工程自己写的，它检查的是 `.init_array` 这段有没有内容：

```text
    .init_array :
    {
        KEEP(*(.init_array*))
    } > FLASH

    ASSERT(SIZEOF(.init_array) == 0, "runtime global constructors banned (use constinit)")
```

为了在进入 `main` 前给 `ticket` 赋值，编译器生成了初始化函数，还把函数入口放进了 `.init_array`。可咱们回头去读 `startup.cpp` 里的 `reset_handler`，它把 `.data` 从 Flash 复制到 RAM，给 `.bss` 清零，设好 `SystemCoreClock` 的值就调用了 `main`。您找不到哪段代码会遍历 `.init_array`，逐个调用那些函数。

连启动代码都不引用 `.init_array`，咱们又开着 `--gc-sections`，链接器会不会把它当作没人用的内容丢了？这正是咱们要写 `KEEP` 的缘故。它让 GNU ld 在清理无用段时，保留名字匹配 `.init_array*` 的输入段。<RefLink id="2" preview="GNU ld：用 KEEP 保留输入段" /> 这样 `ASSERT` 才能查到表里多了入口，拒绝生成一份会漏掉初始化的固件。

请您删掉刚加的 `seed` 和 `ticket` 两行。咱们这次能用 `constinit` 声明池，是因为池的初值都能静态确定。要是您确实需要在运行时读一个数，给 `ticket` 加上 `constinit` 也没法替您读。那把读取推迟到有人调用 `check_pool()` 时，行不行呢？

## 第二次进函数，局部 `static` 还会再读吗

这次咱们把 `ticket` 放进 `check_pool()` 的函数体，在 `using namespace ZerOS::memory;` 上面插入两行：

```cpp
    static unsigned ticket = SystemCoreClock;
    ZerOS::board::printdec(ticket);
```

咱们让它在执行到这行声明时，读出当时的 `SystemCoreClock`，以后再进函数就沿用这个值。您回头看看 `SysTick_Handler` 里 `ticks` 的声明，同样是局部 `static`，它怎么没碰到麻烦呢？那个 `ticks` 的初值是常量 `0`。这里要读的却是个会变的数，编译器得另外找个地方记录初始化有没有做过。

工程里有个编译选项专门管局部静态变量的初始化。为了看看不用它会怎样，请您打开 `cmake/arch/arm-none-eabi.cmake`，暂时在下面一行的行首加 `#`：

```cmake
    $<$<COMPILE_LANGUAGE:CXX>:-fno-threadsafe-statics>
```

因为这回咱们改的是编译选项，得让 CMake 重新生成构建命令：

```shell
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arch/arm-none-eabi.cmake
cmake --build build --target zeros-bluepill -j 4
```

咱们在 `check_pool()` 里只多读了一个数，链接器却找不到两个函数了。下面摘录的是两条诊断的正文：

```text
undefined reference to `__cxa_guard_acquire'
undefined reference to `__cxa_guard_release'
```

咱们没写过 `__cxa_guard_acquire` 和 `__cxa_guard_release`，调用它们的代码是 GCC 生成的。多个线程同时执行到 `ticket` 的声明时，GCC 默认要借助运行库来协调，保证只初始化一次。可咱们链接固件时没带上相应的运行库。加上 `-fno-threadsafe-statics`，GCC 就不再为局部静态变量生成保证线程安全的调用。<RefLink id="3" preview="GCC C++ 选项：-fno-threadsafe-statics" />

请您把工具链文件里那个 `#` 去掉，暂时保留 `check_pool()` 里新增的两行。咱们重新配置并编译，用 `nm` 看看固件里还有什么跟 `ticket` 有关。`-C` 能把 C++ 符号还原成咱们认得的名字。

```shell
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arch/arm-none-eabi.cmake
cmake --build build --target zeros-bluepill -j 4
elf=build/src/board/stm32f103_bluepill/zeros-bluepill.elf
arm-none-eabi-nm -C "$elf"
```

我从符号表里摘出了这两行：

```text
2000000c b guard variable for check_pool()::ticket
20000010 b check_pool()::ticket
```

您看，`ticket` 旁边还有个 `guard variable`，也就是记录初始化状态的标志。这样咱们第二次进函数时，仍然能知道这次读取已经做过了。

::: warning 如果中断也能调用这个函数
咱们保留下来的这个标志不能保证并发安全。假如主程序还没完成初始化，中断又进了同一个函数，您就不能指望这套代码能让其中一方等到另一方完成。确实要共享这个值，咱们可以在启用相关中断、启动调度器之前，显式读好它，之后只让双方读取结果。
:::

## 八块内存一共占了多少 RAM

现在请您删掉 `check_pool()` 开头的 `static unsigned ticket` 和 `printdec` 两行。咱们保留数组的 `{}`、检查内存池的函数和 `main` 里的串口输出，重新构建。给 `nm` 再加个 `-S`，这次咱们要看每个符号占多少字节。

```shell
cmake --build build --target zeros-bluepill -j 4
elf=build/src/board/stm32f103_bluepill/zeros-bluepill.elf
arm-none-eabi-nm -S -C "$elf"
arm-none-eabi-size "$elf"
```

我从 `nm` 的输出里摘出几行，左边是地址，紧挨着的那列是大小，两列都用十六进制表示：

```text
08000344 00000010 T memset
20000010 00000210 B pool
20000000 00000004 D SystemCoreClock
20000008 00000004 b SysTick_Handler::ticks
```

咱们找的是 `pool` 那一行，`0x210` 换成十进制是 **528 字节**。八块内存，每块 64 字节，数组一共占 512 字节。您再翻到数组声明下面，记录每块是否占用的 `bitmap_l2_`、记录整组是否已满的 `bitmap_l1_`，还有记录哪些块归还过的 `ever_poisoned_`，在这里各占一个 4 字节的字。再算上 `used_` 的 4 字节，正好是 `512 + 3 × 4 + 4 = 528`。

可您要是看 `size` 的输出，连 `bss` 这一列都比池大了 8 字节：

```text
   text	   data	    bss	    dec	    hex	filename
    980	      4	    536	   1520	    5f0	build/src/board/stm32f103_bluepill/zeros-bluepill.elf
```

咱们按地址数一遍。`B` 和 `b` 都表示符号在 `.bss` 里。`ticks` 从 `0x20000008` 起占了 4 字节，后面空出 4 字节，到 `0x20000010` 才轮到 `pool`。这样 `.bss` 就占了 `4 + 4 + 528 = 536` 字节。

您还记得开头让您记下的链接报告吗？我把两次报告里同样的两行摘了出来。原来只跑心跳时是这样：

```text
           FLASH:         556 B        64 KB      0.85%
             RAM:           8 B        20 KB      0.04%
```

咱们加完内存池和检查代码后，链接器给出的数字是：

```text
           FLASH:         984 B        64 KB      1.50%
             RAM:         544 B        20 KB      2.66%
```

这 544 字节，您从 RAM 的起点 `0x20000000` 数就清楚了。`.data` 里的 `SystemCoreClock` 占 4 字节，到 `.bss` 开头又空了 4 字节，接着才是刚算出的 536 字节。咱们算到这里得到的是整份固件静态占用的 RAM，运行时栈要用多少空间，还得另测。

那咱们给 `buffer_` 加了 `{}`，还得往 Flash 里塞 512 字节的零吗？您看 `link.ld`，`.bss` 标的是 `NOLOAD`，启动时 `reset_handler` 会把这段 RAM 清零，Flash 里不用再存一份零。清零要花时间，固件里也多了检查代码和提示字符串。这次整个实验让 Flash 用量增加了 `984 − 556 = 428` 字节。

## 串口里的 `pool: reuse OK` 从哪儿来 {#pool-uart}

符号表能告诉咱们内存池放在哪儿，却看不出第二次申请时发回了哪块内存。现在请您启动 Renode，让刚编好的固件在 Blue Pill 模型里跑一遍。第一次运行时，请您保持联网，Renode 需要下载描述芯片寄存器的 SVD 文件。

```shell
cmake --build build --target renode-bluepill -j 4
```

我用 Renode 1.17.1 加载平台描述时，日志里有一句报错，原文摘录如下：

```text
Error E04: Could not resolve type: 'I2C.STM32F4_I2C'.
```

如果您也看到 `E04` 提到了 `I2C.STM32F4_I2C`，Renode 还停在加载外设模型这一步，根本没执行到 `main`。咱们这次不用 I2C，可以只在实验副本里改 `src/board/stm32f103_bluepill/sim/renode/bluepill.repl`。请您在第 44 到 50 行的行首加 `//`，把 `i2c1` 和 `i2c2` 连同它们各自的两条中断连线一起注释掉，再跑一次上面的命令。要是您能直接加载模型，就不必改这个文件。

我从 Renode 的 `usart1` 日志里摘了几行，保留了仿真时间 `virt`，您可以对照一下输出顺序：

```text
[13:20:57.3033] [INFO] usart1: [host: 91.36ms (+91.36ms)|virt: 0s (+0s)] pool: reuse OK
[13:20:57.3040] [INFO] usart1: [host:  92.13ms (+0.29ms)|virt: 0s (+0s)] ZerOS baseline: C++23 @ STM32F103C8T6 (Blue Pill, Renode)
[13:20:58.2773] [INFO] usart1: [host:     1.07s (+0.97s)|virt: 1s (+1s)] tick 1
[13:20:59.2734] [INFO] usart1: [host:        2.06s (+1s)|virt: 2s (+1s)] tick 2
```

现在您看到 `pool: reuse OK`，就知道两次 `Make` 都拿到了预期的值，两次 `Destroy` 都成功了，第二次拿到的地址也确实跟第一次相同。如果您看到的是 `pool: FAIL`，后面又照常打印 `tick`，也不矛盾。咱们在 `main` 里只让检查结果决定打印哪句话，没有让它决定是否开启 SysTick。

这次咱们验证的是 Renode 里的这段分配和归还过程，还没有在实体开发板上测时钟和串口。您要是顺着 `tick 1` 往回找，会发现眼下的 `SysTick_Handler` 只会数到一千就报一次数。要让任务等上几个节拍，到点了再叫醒它，咱们还缺个记下到期时间的地方。[下一篇咱们来写到期队列](../02-time-kernel/01-ticks-and-timer-queue.md)。

<ReferenceCard>
  <ReferenceItem id="1" author="GCC" title="Options for Linking" chapter="-nostdlib" url="https://gcc.gnu.org/onlinedocs/gcc/Link-Options.html" />
  <ReferenceItem id="2" author="GNU ld" title="Input Section and Garbage Collection" chapter="KEEP" url="https://sourceware.org/binutils/docs/ld/Input-Section-Keep.html" />
  <ReferenceItem id="3" author="GCC" title="Options Controlling C++ Dialect" chapter="-fno-threadsafe-statics" url="https://gcc.gnu.org/onlinedocs/gcc/C_002b_002b-Dialect-Options.html" />
</ReferenceCard>
