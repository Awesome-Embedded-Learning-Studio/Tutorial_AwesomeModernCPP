---
title: "Building the User Program and Kernel as Separate ELF Files"
description: "We write a C++23 program with global variables and a startup argument, have CMake link it into a standalone ELF file, and embed it in the kernel as read-only data."
chapter: 5
order: 1
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch05-elf/01-two-images.md
  source_hash: ba5a7ac8bca120f8fbef531499e21fc0d2261916e4fb6d9f41b98ff545ae4cf1
  translated_at: '2026-12-29T06:04:45+00:00'
  engine: anthropic
  token_count: 2526
---

# Building the User Program and Kernel as Separate ELF Files

Would replacing [the two instructions from the last station](../ch04-user-trap/index.md) with `return 40 + 2` tell us whether the kernel can load a C++ program? That seems a little too easy. If the compiler does the addition for us, the processor may get a ready-made 42 all over again. This time we'll put 40 in a global variable and read the other 2 from a string the kernel passes in. If we load the code correctly but forget the data, we won't get 42.

Let's pick up where we left off at Station 4 in a Linux terminal. Make sure you can still find the old assembly file, then create the directories for the program we're about to write. From here on, all source paths are relative to `mine`. Open the files in your favorite editor.

```bash
cd ~/cppos-lab/mine
ls kernel/device/rv64/probe.S cmake/rv64.cmake boot/kernel.cpp
mkdir -p kernel/abi kernel/process user/runtime user/diagnostics
```

## Where Our Program Returns

Create `user/runtime/runtime.hpp` and put the function the programmer supplies alongside the one we'll use to exit. Notice the capital M in `Main`. We picked that name ourselves.

```cpp
#pragma once

/** @brief The kernel passes only the argument tail, without the program name. */
int Main(const char* args);

[[noreturn]] void Exit(int code);
```

Create `user/diagnostics/probe.cpp`. Here's the program we'll give the kernel to run today.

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

The initial value of `g_seed` is 40, so we need somewhere to put it in the file. We've left `g_result` without an explicit initializer. We should read zero when we enter `Main`. Since we declared both variables `volatile`, we'll still be able to spot the reads and writes in the optimized instructions later.

Could we pass `"20"` in `args`? The first character is right, but the second isn't the terminating zero, so we'd return 1 before we even got to the addition. We want exactly one character, `"2"`. We're not even including the program name `probe`.

So who gets the return value from `Main`? Normally, when you write `main` and build a program in the terminal, you don't have to write the startup code that calls it. We linked for bare metal with `-nostdlib`, leaving out even the default startup files. Create `boot/user.cpp` and write the user program's entry point here:

```cpp
#include "user/runtime/runtime.hpp"

extern "C" [[noreturn]] void UserStart(const char* args) {
    Exit(Main(args));
}
```

`Main` has a perfectly ordinary caller, `UserStart`. But who called `UserStart`? When we used `sret` to enter it from Supervisor mode, we didn't leave it an address to `return` to. So we pass the integer that `Main` returns to `Exit`, which issues the `ecall` we used at the last station.

This time we'll agree with the kernel to put the integer exit status in `a0` and the system call number for exit, 1, in `a7`. Put the number both sides share in a new file, `kernel/abi/syscall.hpp`.

```cpp
#pragma once

#include <stdint.h>

enum class Call : uintptr_t {
    kReserved = 0,
    kExit     = 1,
    kInvalid  = UINTPTR_MAX,
};
```

Open `kernel/device/rv64/cpu.hpp` and add `#include "kernel/abi/syscall.hpp"` just below the existing `#include <stdint.h>`. Scroll down to `Firmware` in `namespace rv64` and insert this function before its comment:

```cpp
inline long Invoke(Call call, uintptr_t first = 0, uintptr_t second = 0, uintptr_t third = 0) {
    return detail::EnvironmentCall(first, second, third, static_cast<uintptr_t>(call));
}
```

If the number belongs in `a7`, why pass it as the fourth argument to `EnvironmentCall`? The RV64 calling convention puts it in `a3`. Look back at `kernel/device/rv64/cpu.S`. The very first instruction of `EnvironmentCall` is `mv a7, a3`. The kernel and the user program each link in a copy of the same assembly. The kernel uses it to ask the firmware in Machine mode for help, while the user program asks our kernel. The processor can tell which privilege level issued the `ecall`. <RefLink :id="1" preview="Integer argument and return value registers on RISC-V" />

Create `user/runtime/runtime.cpp`. Normally the first request should end the program. We've put a loop in `Exit` just in case the kernel lets the user program keep running. We'll ask to exit again rather than fall off the end of the function.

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

## Why We Need Another Linker Script

At Station 1 we placed the kernel at `0x80200000`. If we put the user program there too, the page table we wrote at the last station won't let User mode fetch instructions from kernel memory. Remember `kImageBegin`, the start address we reserved for user programs in `kernel/memory/page_config.h`? Create `scripts/user.ld` and tell the linker to start laying things out at our chosen address, `0x10000`.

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

We name `UserStart` in `ENTRY`. That's why we gave it `extern "C"`, so the script can use the function name directly. Now look at the `.text` line. Why does `.text` at the start have a dot while `:text` at the end doesn't?

When the linker collects instructions from the object files, we combine them into a section called `.text`. When the kernel gets the file, though, it needs to know which bytes go where and what permissions to give the user. So we also define two loadable segments in `PHDRS`. The trailing `:text` assigns the code section to the segment named `text`. Any read-only data goes there too. The other segment holds writable data, including `.bss`, which takes up space only in memory. The read, write, and execute bits have values 4, 2, and 1 respectively, so we use 5 for the first segment and 6 for the second. <RefLink :id="2" preview="ELF segment types and permission bits" />

Notice the `ALIGN` in the middle. If the code took up only half a page and writable data followed it in the other half, should we let the user write to that page? The page table can only set permissions for a whole page. We'd rather move the data to the next one.

Our `UserStart` doesn't yet call initialization functions one by one. If the linker finds functions waiting in `.init_array`, we'd rather have the link fail.

## Setting Up Both Link Steps in CMake

Open `cmake/rv64.cmake`, find `foreach(script IN ITEMS kernel.ld)`, and replace it as follows. The existing loop body will expand the address constants shared by both scripts. We won't need to change `cppos_link_script` either.

```cmake
foreach(script IN ITEMS kernel.ld user.ld)
```

Next, replace everything from `function(cppos_image kernel)` through its `endfunction()`. The next three blocks together make up the new function. We'll compile the startup and exit sources into a set of object files. With `OBJECT`, we don't need a separate link step for them.

```cmake
function(cppos_image kernel)
    set(dir "${CMAKE_CURRENT_BINARY_DIR}/${kernel}-programs")
    add_library(${kernel}_runtime OBJECT boot/user.cpp user/runtime/runtime.cpp
        base/bytes.cpp kernel/device/rv64/cpu.S)
    target_link_libraries(${kernel}_runtime PUBLIC rv64)
    target_compile_options(${kernel}_runtime PUBLIC "$<$<COMPILE_LANGUAGE:CXX>:${ARGN}>")
```

We only have `probe` so far, but the top-level build also produces `kernel_ubsan` with runtime checks. That's why you'll see two program directories and why we have to pass the compiler options in `ARGN` to the user program too. We then name each program after its source file, minus the directory and extension.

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

Try substituting `kernel` and `probe`. The CMake target is `kernel_app_probe`, the linker script is `user.ld`, and the output is `kernel-programs/probe.elf`. To save a little space we pass `-s` to strip the symbol table. Can the kernel still find the entry point? Yes, the linker has already written the address into the file header.

But we haven't even written a filesystem yet. How can the kernel open this file we see in the terminal? We'll have the assembler use `.incbin` to put the entire user ELF file, unchanged, in the kernel's read-only data. The CMake block above builds up assembly source text. `$<TARGET_FILE:...>` won't turn into the actual program path until CMake generates the build files. Finish the function like this:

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

Suppose tomorrow you change 40 to 41. The user program's filename stays the same, and so does the path in the assembly source. Who tells the assembler to read it again? We make the command that produces `images.S` depend on the executable targets in `programs`. Whenever the user program is relinked, the command that copies `images.S` runs again, so the assembler reads the modified file again before we link the kernel. <RefLink :id="3" preview="CMake file-level dependencies on executable targets" />

::: warning Leave the Station 4 instructions out of the kernel build
You can keep `kernel/device/rv64/probe.S` for comparison. Now that we've replaced the entire function, the newly generated `images.S` is the only file on the kernel source list that brings in a user program. The old `boot/kernel.cpp` still refers to the original assembly labels, so for now we'll build only the user target.
:::

We don't need to start QEMU just yet. When we do run the kernel later, `run` will use the configuration in this very `build-05` directory.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-05 -G Ninja
cmake --build build-05 --target kernel_app_probe
llvm-readelf -h build-05/kernel-programs/probe.elf
```

Here's the line we got. If you see `0x80200000`, check which script `cppos_link_script` uses for the user target.

```text
  Entry point address:               0x10000
```

## Getting the Kernel to Report the File Size

Look back at `string(APPEND table ...)`. We used one `.quad` line to store three eight-byte numbers: the address of the name, the address of the start of the file, and the file length, in that order. We also added a final `.quad 0, 0, 0`. Even when we have several programs, a null name pointer will tell us we've reached the end of the directory. Create `kernel/process/elf.hpp` and combine the file's start and length into an `Image`. We'll use it to represent a range of bytes from now on.

```cpp
#pragma once

#include <stddef.h>
#include <stdint.h>
struct Image {
    const unsigned char* data;
    size_t               size;
};
```

Now create `kernel/process/program.hpp` and add the program name. Look at the compile-time check at the end. On RV64 we can read one record in exactly 24 bytes.

```cpp
#pragma once

#include "kernel/process/elf.hpp"

struct Program {
    const char* name;
    Image       image;
};
static_assert(sizeof(Program) == 24);
```

Replace all of `boot/kernel.cpp` with the following. For now we'll read just the first record. We'll run the user program once we've written the loader.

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

Build the kernel in the same terminal. Only now do we get `images.S`. You can open it to see the path that `.incbin` uses.

```bash
cmake --build build-05 --target kernel
cat build-05/kernel-programs/images.S
stat -c %s build-05/kernel-programs/probe.elf
cmake --build build-05 --target run
```

Find `end_probe:` in `images.S`. Just below it is the directory we declared in C++. Here are the last few lines. Read them against the order of the members in `Program`:

```asm
end_probe:
.balign 8
.global kPrograms
kPrograms:
.quad name_probe, data_probe, end_probe - data_probe
.quad 0, 0, 0
```

The assembler labels the position immediately after the file `end_probe`. Subtracting the start of the file, `data_probe`, gives us its length. We got `8840` with `stat`, and once the firmware finished printing, the same number appeared at the end of the serial output:

```text
probe bytes: 8840
```

If you can't find `kPrograms`, check for `"${dir}/images.S"` in the kernel's `add_executable` and `.global kPrograms` in the generated assembly. We haven't updated the serial test from Station 4 yet, so use `run` to watch the serial output for now. We'll run `check` after the last article.

Your file may not be 8840 bytes long. What matters is that the number from `stat` matches the one on the serial port. But where among all those bytes do the instructions we want to execute begin? Let's [start with the file header](./02-file-header.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="RISC-V International" title="Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
  <ReferenceItem :id="2" author="Xinuos" title="ELF Object File Format: Program Loading" url="https://gabi.xinuos.com/v42/elf/08-pheader.html" />
  <ReferenceItem :id="3" author="Kitware" title="CMake: add_custom_command" url="https://cmake.org/cmake/help/latest/command/add_custom_command.html" />
</ReferenceCard>
