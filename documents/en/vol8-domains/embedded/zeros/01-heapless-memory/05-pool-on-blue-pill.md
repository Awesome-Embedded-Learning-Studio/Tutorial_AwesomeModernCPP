---
title: "Moving the Pool to the Blue Pill: From Link Errors to Serial Output"
description: "Add a block reuse test to the ZerOS Blue Pill firmware, find out who provides memset and initializes objects, then check the memory footprint and behavior with the symbol table and Renode’s serial console."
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
  - "Make/Destroy: Typed Birth and Death, and the Compile-Time Line of Defense"
related:
  - "The Right to Define a Second: Ticks, Wraparound Arithmetic, and Expiry Queues"
translation:
  source: documents/vol8-domains/embedded/zeros/01-heapless-memory/05-pool-on-blue-pill.md
  source_hash: 7ca86d1878aff1a12b72b0c3f7de18671e1c3aacecddd4b94f22708363153fc0
  translated_at: '2026-12-26T05:58:45+00:00'
  engine: anthropic
  token_count: 4100
---

# Moving the Pool to the Blue Pill: From Link Errors to Serial Output

Suppose you build ZerOS for the Blue Pill and run it in Renode. The serial port prints `tick` every second. Does that mean the `Make` and `Destroy` we just wrote work on the STM32F103 too?

Open `example/main.cpp`. The original `main` never touches the pool. Even if we got deallocation wrong, the clock would keep ticking. Let’s add a test to `main`. We’ll store `42` in a block, return it, request another block, and store `7` there. We’ll report success only if we get the same address back and read the right value.

We’ll deliberately break the build a few times to see what the linker reports. Keep the project you’ve been working on and get [the ZerOS revision for this experiment](https://github.com/Awesome-Embedded-Learning-Studio/ZerOS/commit/b4a5daffe8d8e963c8e44ebbcd85da67a59c1175) in a separate directory. Run the remaining commands from the root of that checkout.

```shell
git clone https://github.com/Awesome-Embedded-Learning-Studio/ZerOS.git zeros-pool
cd zeros-pool
git switch --detach b4a5daf
```

## Set Up the Device Headers {#device-headers}

In `example/main.cpp` you’ll see `#include "stm32f1xx.h"`. We use this device header to get the chip’s register definitions. It’s nested two levels deep: ZerOS includes STM32CubeF1 as a submodule, and STM32CubeF1 includes the CMSIS device library as a submodule of its own.

We’re using a regular clone with no sparse checkout. A plain `submodule update --init` fetches only one level. After fetching STM32CubeF1, we use `git -C` to run Git inside it and fetch the device library. Run these commands from the checkout root and check that the last one lists `stm32f1xx.h`:

```shell
git submodule update --init third_party/STM32CubeF1
git -C third_party/STM32CubeF1 submodule update --init Drivers/CMSIS/Device/ST/STM32F1xx
ls third_party/STM32CubeF1/Drivers/CMSIS/Device/ST/STM32F1xx/Include/stm32f1xx.h
```

## Does the Second Allocation Return the Same Block

We’ll use the [setup from the bring-up article](../00-why-rtos/02-bringup-and-linker-bans.md) to build C++23 firmware for the STM32F103C8T6 with the Arm GNU toolchain. Make sure you have Ninja installed, as we’ll ask CMake to generate Ninja build files. Before editing the source, build the original firmware and note the linker’s flash and RAM figures. We’ll use the same tools to build the version with the pool so we can compare the two.

```shell
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arch/arm-none-eabi.cmake
cmake --build build --target zeros-bluepill -j 4
```

Open `example/main.cpp` and insert the following code after `#include "uart.hpp"` and before the definition of `SysTick_Handler`:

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

Notice the two ways we read the result. On success, the `std::expected` returned by `Make<unsigned>` holds a pointer. We use `*first` to get the address and `**first` to read `42`. Calling `Destroy` ends the lifetime of the original `unsigned`. We keep the address for comparison, but we read the new value through `**second`.

With eight blocks in the pool, why expect the same one back? Remember [how the fixed-size pool searches for a free block](./03-block-pool.md): it picks the lowest free index. We take block 0 from an empty pool and immediately return it. With no other allocation in between, the next search finds block 0 again. If you switch to round-robin allocation, you’ll need to change this test too.

Let’s send the result to the serial port. In `main`, add this line immediately after `ZerOS::board::uart1_init();`:

```cpp
    ZerOS::board::print(check_pool() ? "pool: reuse OK\r\n" : "pool: FAIL\r\n");
```

The serial port is ready when `check_pool()` runs, and `SysTick_Config` hasn’t run yet. Rebuild:

```shell
cmake --build build --target zeros-bluepill -j 4
```

With the GCC used for this experiment, the modified `main.cpp` failed to compile before we even got to the linker. Here are excerpts from two diagnostics:

```text
error: 'constinit' variable 'pool' does not have a constant initializer
error: 'ZerOS::memory::BitmapPool<64, 8, true>()' is not a constant expression because it refers to an incompletely initialized variable
```

We already wrote `pool{}`. Look at the end of the second diagnostic: something is still incompletely initialized. In this revision, `BitmapPool` has a `constexpr BitmapPool() = default;` constructor, but the byte array that holds the eight blocks still lacks [the braces we added at the end of the last article](./04-make-destroy-and-guards.md).

Toolchains can differ here. Even if yours compiled the code, open `include/ZerOS/kernel/mem/bitmap_allocate.hpp` and change the array declaration on line 169 as follows. Keep this change for the rest of the experiment:

```cpp
    ALL_ALIGNED std::byte buffer_[BUFFER_SIZE]{};
```

Now we’ve explicitly initialized every byte in the array to zero. `constinit` requires static initialization of this global pool. If that’s impossible, the compiler reports an error. Repeat the build command and you should get `zeros-bluepill.elf`. We never had to write startup code to run the host tests. Who’s doing that work here?

## Why Returning a Block Requires `memset`

Follow `Destroy` down to `raw_deallocate`. Once the latter updates the bitmap, it calls `poison_block`. We set the pool’s third template argument to `true`, so it executes line 151 of `bitmap_allocate.hpp`:

```cpp
            memset(p, std::to_integer<int>(POISON_VALUE), BLOCK_SIZE);
```

We’re returning just one `unsigned`, but `memset` fills all 64 bytes of the block with `0x67`. When we request this block again, the pool checks those bytes. If a write after deallocation has changed the pattern, the second `Make` fails.

Find `memset` inside the `extern "C"` block in `src/board/stm32f103_bluepill/startup.cpp`. Put `#if 0` above the line starting with `void* memset(` and `#endif` just below the function’s closing brace. Leave the closing brace of `extern "C"` outside the conditional. Rebuild:

```shell
cmake --build build --target zeros-bluepill -j 4
```

This time we get object files. The error comes when the linker looks up the target of the call. Here are the function name and missing symbol from the diagnostic:

```text
in function `ZerOS::memory::BitmapPool<64u, 8u, true>::poison_block(unsigned int)':
undefined reference to `memset'
```

Why can’t the linker find `memset` when `bitmap_allocate.hpp` already includes `<cstring>`? The declaration lets the compiler check the arguments. The linker needs a definition. Open `CMakeLists.txt` under `src/board/stm32f103_bluepill` and look for `-nostdlib` in the link options. It tells GCC not to bring in the standard startup files or libraries automatically.<RefLink id="1" preview="GCC link options: -nostdlib and memset" />

That’s why the project defines `memset` in `startup.cpp` and gives it C linkage with `extern "C"`. Remove the `#if 0` and `#endif` to include the definition again. Now we’ll change only `main.cpp` and see how a variable that never calls `Make` can still break the link.

## Who Reads the Initial Value of a Global Variable

Add two lines between the definition of `pool` and `bool check_pool()` in `example/main.cpp`:

```cpp
volatile unsigned seed = 7;
unsigned ticket = seed;
```

With `unsigned ticket = 7;`, the compiler knows which value to store. Here we deliberately read a `volatile` variable, so the initial value of `ticket` depends on a runtime read. Rebuild:

```shell
cmake --build build --target zeros-bluepill -j 4
```

This time, look for the following text in the linker diagnostic:

```text
runtime global constructors banned (use constinit)
```

We didn’t even write a class. Where did a constructor come from? Search for the message in the board’s `link.ld`. The project supplies the wording. The check itself asks whether the `.init_array` section contains anything:

```text
    .init_array :
    {
        KEEP(*(.init_array*))
    } > FLASH

    ASSERT(SIZEOF(.init_array) == 0, "runtime global constructors banned (use constinit)")
```

To set `ticket` before entering `main`, the compiler generates an initialization function and puts its address in `.init_array`. Now look at `reset_handler` in `startup.cpp`. It copies `.data` from flash to RAM, clears `.bss`, sets `SystemCoreClock`, and calls `main`. There’s no loop over `.init_array` to invoke those functions.

If even the startup code doesn’t reference `.init_array`, could the linker discard it with `--gc-sections` enabled? That’s why we use `KEEP`. It tells GNU ld to retain input sections matching `.init_array*` during garbage collection.<RefLink id="2" preview="GNU ld: retaining input sections with KEEP" /> That way `ASSERT` can detect the extra entry and reject firmware that would skip the initialization.

Remove the two lines declaring `seed` and `ticket`. We could use `constinit` for the pool because its initial state can be determined statically. Adding `constinit` to `ticket` can’t perform a runtime read for us. Could we defer the read until someone calls `check_pool()`?

## What Happens to a Local `static` on the Second Call

Move `ticket` into `check_pool()` by inserting these two lines just above `using namespace ZerOS::memory;`:

```cpp
    static unsigned ticket = SystemCoreClock;
    ZerOS::board::printdec(ticket);
```

The first time execution reaches the declaration, we read the current value of `SystemCoreClock`. Subsequent calls reuse that value. Look back at `ticks` in `SysTick_Handler`. Why didn’t that local `static` cause trouble? Its initializer is the constant `0`. Here we’re reading a value that can change, so the compiler needs to track whether initialization has already taken place.

The project uses a compiler option specifically for the initialization of local statics. To see what happens without it, open `cmake/arch/arm-none-eabi.cmake` and temporarily put `#` at the beginning of this line:

```cmake
    $<$<COMPILE_LANGUAGE:CXX>:-fno-threadsafe-statics>
```

We changed a compiler option, so have CMake regenerate the build commands:

```shell
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arch/arm-none-eabi.cmake
cmake --build build --target zeros-bluepill -j 4
```

We added a single read to `check_pool()`, and now the linker can’t find two functions. Here are excerpts from both diagnostics:

```text
undefined reference to `__cxa_guard_acquire'
undefined reference to `__cxa_guard_release'
```

We never wrote calls to `__cxa_guard_acquire` or `__cxa_guard_release`. GCC generated them. By default, GCC uses runtime support to ensure that `ticket` is initialized only once even if several threads reach the declaration together. We didn’t link that runtime into the firmware. With `-fno-threadsafe-statics`, GCC omits the calls that provide thread-safe initialization for local statics.<RefLink id="3" preview="GCC C++ options: -fno-threadsafe-statics" />

Remove the `#` in the toolchain file, but leave the two extra lines in `check_pool()` for now. Reconfigure, build, and use `nm` to look for symbols related to `ticket`. The `-C` option turns C++ symbol names back into readable names.

```shell
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arch/arm-none-eabi.cmake
cmake --build build --target zeros-bluepill -j 4
elf=build/src/board/stm32f103_bluepill/zeros-bluepill.elf
arm-none-eabi-nm -C "$elf"
```

Here are two lines from the symbol table:

```text
2000000c b guard variable for check_pool()::ticket
20000010 b check_pool()::ticket
```

There’s still a `guard variable` next to `ticket`. It records whether initialization has taken place, so on the second call the function can tell that the read already happened.

::: warning If an interrupt can call the same function
The remaining flag doesn’t guarantee thread safety. If an interrupt enters the same function before the main program finishes initialization, don’t rely on this code to make one wait for the other. If both need the value, we can read it explicitly before enabling the relevant interrupts or starting the scheduler, then give both callers read-only access to the result.
:::

## How Much RAM Eight Blocks Take

Remove the `static unsigned ticket` and `printdec` lines at the beginning of `check_pool()`. Keep the braces on the array, the pool test, and the serial output in `main`. Rebuild and add `-S` to `nm` to show symbol sizes.

```shell
cmake --build build --target zeros-bluepill -j 4
elf=build/src/board/stm32f103_bluepill/zeros-bluepill.elf
arm-none-eabi-nm -S -C "$elf"
arm-none-eabi-size "$elf"
```

Here are a few lines from `nm`. The first column is the address and the second is the size, both in hexadecimal:

```text
08000344 00000010 T memset
20000010 00000210 B pool
20000000 00000004 D SystemCoreClock
20000008 00000004 b SysTick_Handler::ticks
```

Look at `pool`. Its size is `0x210`, or **528 bytes**. Eight 64-byte blocks take 512 bytes. Look below the array declaration: `bitmap_l2_` tracks occupied blocks, `bitmap_l1_` tracks full groups, and `ever_poisoned_` tracks blocks that have been returned. Each takes one 4-byte word here. Add 4 bytes for `used_` and we get `512 + 3 × 4 + 4 = 528`.

But the `bss` column in the `size` output is already 8 bytes larger than the pool:

```text
   text	   data	    bss	    dec	    hex	filename
    980	      4	    536	   1520	    5f0	build/src/board/stm32f103_bluepill/zeros-bluepill.elf
```

Let’s count by address. Both `B` and `b` mark symbols in `.bss`. `ticks` takes 4 bytes starting at `0x20000008`. A 4-byte gap follows before `pool` starts at `0x20000010`. That gives us `4 + 4 + 528 = 536` bytes in `.bss`.

Remember the linker report we saved at the beginning? Here are the same two lines from each build. With just the heartbeat, we got:

```text
           FLASH:         556 B        64 KB      0.85%
             RAM:           8 B        20 KB      0.04%
```

After we added the pool and the test code, the linker reported:

```text
           FLASH:         984 B        64 KB      1.50%
             RAM:         544 B        20 KB      2.66%
```

To account for all 544 bytes, start at the base of RAM, `0x20000000`. `SystemCoreClock` takes 4 bytes in `.data`. There’s another 4-byte gap before the 536 bytes of `.bss` we just counted. This is the firmware’s static RAM footprint. Runtime stack usage takes a separate measurement.

Now that we’ve added `{}` to `buffer_`, do we have to store 512 bytes of zeros in flash? Look in `link.ld`. The `.bss` section is marked `NOLOAD`, and `reset_handler` clears that RAM at startup. We don’t need a copy of the zeros in flash. Clearing RAM does take time, and we added test code and strings to the firmware. The entire experiment increased flash use by `984 − 556 = 428` bytes.

## Where `pool: reuse OK` Comes From {#pool-uart}

The symbol table tells us where the pool lives, but it can’t tell us which block we got on the second allocation. Start Renode and run the firmware on its Blue Pill model. Stay online for the first run so Renode can download the SVD file describing the chip’s registers.

```shell
cmake --build build --target renode-bluepill -j 4
```

When I loaded the platform in Renode 1.17.1, the log included this error:

```text
Error E04: Could not resolve type: 'I2C.STM32F4_I2C'.
```

If your `E04` mentions `I2C.STM32F4_I2C`, Renode stopped while loading the peripheral models, before reaching `main`. We don’t use I2C here. In the experimental checkout only, open `src/board/stm32f103_bluepill/sim/renode/bluepill.repl`. Prefix lines 44 through 50 with `//` to comment out `i2c1`, `i2c2`, and the two interrupt connections for each. Then rerun the command above. If the model loads as is, leave the file alone.

Here are selected lines from Renode’s `usart1` log. I’ve kept the virtual time, `virt`, so you can check the order of the messages:

```text
[13:20:57.3033] [INFO] usart1: [host: 91.36ms (+91.36ms)|virt: 0s (+0s)] pool: reuse OK
[13:20:57.3040] [INFO] usart1: [host:  92.13ms (+0.29ms)|virt: 0s (+0s)] ZerOS baseline: C++23 @ STM32F103C8T6 (Blue Pill, Renode)
[13:20:58.2773] [INFO] usart1: [host:     1.07s (+0.97s)|virt: 1s (+1s)] tick 1
[13:20:59.2734] [INFO] usart1: [host:        2.06s (+1s)|virt: 2s (+1s)] tick 2
```

When you see `pool: reuse OK`, both calls to `Make` produced the expected values, both calls to `Destroy` succeeded, and the second allocation returned the same address as the first. You could also see `pool: FAIL` followed by perfectly regular `tick` messages. The test in `main` decides which message to print, not whether to enable SysTick.

We’ve checked allocation and deallocation in Renode. We haven’t tested the clock or serial port on a physical board here. Trace `tick 1` back to `SysTick_Handler` and you’ll see that it only prints a count every thousand ticks. To let tasks wait a few ticks and wake up on time, we need somewhere to keep their deadlines. [Next we’ll build the expiry queue](../02-time-kernel/01-ticks-and-timer-queue.md).

<ReferenceCard title="References">
  <ReferenceItem id="1" author="GCC" title="Options for Linking" chapter="-nostdlib" url="https://gcc.gnu.org/onlinedocs/gcc/Link-Options.html" />
  <ReferenceItem id="2" author="GNU ld" title="Input Section and Garbage Collection" chapter="KEEP" url="https://sourceware.org/binutils/docs/ld/Input-Section-Keep.html" />
  <ReferenceItem id="3" author="GCC" title="Options Controlling C++ Dialect" chapter="-fno-threadsafe-statics" url="https://gcc.gnu.org/onlinedocs/gcc/C_002b_002b-Dialect-Options.html" />
</ReferenceCard>
