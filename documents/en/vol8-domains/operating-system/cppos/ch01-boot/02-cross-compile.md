---
title: "Cross-Compiling and Linking the Kernel at 0x80200000"
description: "Starting in an empty directory, we write a CMake project for our kernel, use a linker script to put a single jump instruction at 0x80200000, and confirm with GDB that OpenSBI sent the processor there."
chapter: 1
order: 2
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch01-boot/02-cross-compile.md
  source_hash: 9071e2ff31649642faf6659c361418d7e63fc268fa9701946fe4edb1aba51ed0
  translated_at: '2026-12-29T06:14:41+00:00'
  engine: anthropic
  token_count: 5420
---

# Cross-Compiling and Linking the Kernel at 0x80200000

Oh, right. If you've been paying close attention, you might be asking, “Hang on, isn't your computer an x86-64 machine? How can you compile a program that runs on RISC-V?” That's the power of cross-compilation.

If cross-compilation doesn't interest you, feel free to skip ahead. Just remember that our computer can build programs that run on other architectures.

## The Same Addition Function for a Different Processor

We won't put the addition function in the kernel. Let's use `mkdir` to make an empty directory called `mine` for the project we'll write by hand, and another called `lab/add` for experiments. With `-p`, `mkdir` creates any missing intermediate directories too. Use `cd` to enter the experiment directory and create `add.cpp`.

```bash
mkdir -p ~/cppos-lab/mine ~/cppos-lab/lab/add
cd ~/cppos-lab/lab/add
```

We'll put just this one function in `add.cpp`:

```cpp
extern "C" unsigned long add(unsigned long left, unsigned long right)
{
    return left + right;
}
```

Let's try compiling it. That command doesn't look like a human wrote it, does it? No worries, we didn't write it either. AI did it. Just copy it and adjust the file paths.

```bash
# Here we tell clang++ to produce a relocatable object file for our target architecture.
clang++ --target=riscv64-unknown-elf \
    -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -c add.cpp -o rv64.o
llvm-objdump -d rv64.o
```

Here's what you'll see in objdump:

```text
0000000000000000 <add>:
       0: 952e         	add	a0, a0, a1
       2: 8082         	ret
```

`--target=riscv64-unknown-elf` sets the target platform. We've picked 64-bit RISC-V. The `unknown` in the middle means we haven't specified a vendor. The `elf` at the end means there's no operating system and the generated file stores the code in ELF format. <RefLink :id="1" preview="How Clang selects a target platform for cross-compilation." /> Ask Clang who it compiles for by default with `clang++ -dumpmachine` and it'll report the platform of the computer you're on. That's why we can't leave this option out.

`-march` specifies which instructions the compiler can choose from. The `c` in `rv64imac` allows 16-bit compressed instructions. We'll get to the `zicsr_zifencei` at the end when we read and write control registers at Station 4. `-mabi=lp64` specifies that `long` and pointers are 64 bits wide. Where the two arguments go on entry to the function and where to pick up the sum afterward are part of that convention too. We'll walk through the registers when we [handle traps at Station 4](../ch04-user-trap/index.md).

`-ffreestanding` asks Clang to compile for a freestanding environment, where code can run without an operating system. C++23 requires even a freestanding implementation to provide headers like `<type_traits>` for questions the compiler can answer on its own. There's no such guarantee for something like `std::printf`, which needs both an implementation and somewhere to write the text. We'll come back to this when we [cover headers at Station 2](../ch02-frames/01-headers.md). <RefLink :id="2" preview="What C++ requires of main and the standard library in a freestanding implementation." />

## Building the Project Skeleton in an Empty Directory

Leave the files in the experiment directory where they are. Let's go back to the `mine` directory we created at the start. We'll write the code that runs at boot in `boot` and keep the project's compiler settings in `cmake`. Check your current location with `pwd`. The path it prints should end in `cppos-lab/mine`. Don't edit the `reference` project we got working last time.

```bash
cd ~/cppos-lab/mine
pwd
mkdir -p boot cmake
```

Put just the following two lines in `boot/kernel.cpp`. Last time you replaced shutdown with a return yourself. This time we won't even print anything. Let's see what's left of an empty function after compilation.

```cpp
extern "C" void KernelMain() {
}
```

Think back to the command we just used to compile the addition function for RV64. `--target` and `-march` alone took quite a bit of typing. Once we've written the startup code too, do we really want to have to remember all those options every time we add a file?

### Time to Write Some CMake

There's no getting around it. If you're really not interested in how CMake puts a program together, it's fine to copy the code as is. But we still recommend paying a little attention to the options inside. You don't want to build an operating system and then draw a complete blank when somebody asks which ABI it uses. You'll have to get to grips with that sooner or later.

```cmake
# Choose the tools before project() probes the compilers. The kernel doesn't depend on Linux startup files.
set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR riscv64)
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_ASM_COMPILER clang)
set(CMAKE_CXX_COMPILER_TARGET riscv64-unknown-elf)
set(CMAKE_ASM_COMPILER_TARGET riscv64-unknown-elf)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# We're writing C++23.
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# If you code the old-fashioned way, turn this on.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
```

`Generic` at the top means we aren't specifying a particular operating system. We've picked `riscv64` as the target processor. Look at `CXX` and `ASM` below that. The former is C++, which we'll compile with `clang++`, and the latter is assembly, which we'll give to `clang`. Both target the same platform, so the name we put after `--target` earlier appears twice.

Keep reading and, ah, `STATIC_LIBRARY` is worth a pause. We discovered this little feature while setting up the project. When CMake enables C++, it tries out our chosen compiler on a small piece of code. By default, the test build also has to link the resulting object file into an executable. Sure, we can compile `add.cpp`, but who's to say we've got the startup files and libraries to link an RV64 program handy? So we tell these test builds to produce a static library instead. All they have to do is bundle up the object files. <RefLink :id="3" preview="How to keep CMake source-file test builds from having to link an executable." />

Next we require C++23 support so CMake can't quietly fall back to an older standard. Then come two `OFF` settings. `CMAKE_CXX_EXTENSIONS` disables vendor-specific dialect extensions so Clang sticks to standard C++23. `CMAKE_CXX_SCAN_FOR_MODULES` disables CMake's module scan for C++ source files. We don't use `import`, so we can spare it an extra scan during configuration. The `ON` at the end tells CMake to write the compile command for each source file to `build/compile_commands.json`. We'll be able to check which options it actually used.

Now create `cmake/rv64.cmake` and put the following in it. The last line has quite a few options. Even if the beginning has scrolled out of sight in your editor, keep everything inside the double quotes on one line, and don't forget the closing parenthesis at the end.

```cmake
add_library(rv64 INTERFACE)
target_include_directories(rv64 INTERFACE "${PROJECT_SOURCE_DIR}")

# All set! Time to pick up the pace!
set(isa -march=rv64imac_zicsr_zifencei -mabi=lp64 -mno-relax)
target_compile_options(rv64 INTERFACE ${isa} -mcmodel=medany -g -Wall -Wextra -Werror
    "$<$<COMPILE_LANGUAGE:CXX>:-O2;-ffreestanding;-fno-exceptions;-fno-rtti;-fno-stack-protector;-fno-threadsafe-statics;-msmall-data-limit=0;-ffunction-sections;-fdata-sections>")
```

We're writing compiler flags, so why start with `add_library`? Here we use `INTERFACE` to create an interface library called `rv64`. We haven't given it any source files, and you won't find a library file called `rv64` anywhere. What's it good for? Take the second line, which adds the project root to the header search path. From now on, for any build target that uses `rv64`, we can write header paths relative to the project root in its source files. This little feature lets us bundle compiler flags and the like into something we can use just like a library. Hey, give it to whichever target needs it, and the compiler automatically gets those flags when it compiles the C++ sources!

Look at `set(isa ...)`. We've gathered the instruction set and ABI options in the variable `isa` and added `-mno-relax` to prevent the tools from rewriting certain sequences of instructions into shorter forms at link time. That's one less difference to account for when we compare our handwritten assembly with the disassembly later. `${isa}` on the next line puts those options back into the compile command. Right next to it, `-mcmodel=medany` controls how we find addresses, for example by starting at the address of the current instruction and adding the distance to a global variable. We'll put our kernel's code and data quite close together, so 2 GiB in either direction is plenty. <RefLink :id="4" preview="The addressing range of the RISC-V medany code model." />

We also use `-g` to keep debugging information so the debugger can match instructions to source lines. Otherwise when something goes wrong, man, we'd be debugging thin air!

`-Wall` and `-Wextra` enable two groups of warnings. Once we add `-Werror`, even code that would have earned just a warning won't compile. A warning can turn into a huge stumbling block later, after all. We pass these flags and the architecture options above to both C++ and assembly.

Now look at `COMPILE_LANGUAGE:CXX` at the end. CMake adds the semicolon-separated options that follow it only when compiling C++. We've already tried `-O2` and `-ffreestanding`. The `-fno-` flags that follow reflect a few choices we've made for this little kernel. We're doing without exceptions and runtime type information for now. A failed stack protector check needs a handler we haven't written yet. And since our startup code doesn't have multiple threads, we won't have the compiler add synchronization for function-local `static` variables. The remaining `-ffunction-sections` and `-fdata-sections` put each function and data item in a section of its own. In a moment we'll see the name of the section that holds `KernelMain`.

Now we can create `CMakeLists.txt` in the project root. Mind the capital letters in the file name. Type the following lines, then save and exit.

```cmake
cmake_minimum_required(VERSION 3.22)
set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/compiler.cmake")
project(cppos LANGUAGES CXX ASM)

include(cmake/rv64.cmake)
add_library(kernel_objects OBJECT boot/kernel.cpp)
target_link_libraries(kernel_objects PRIVATE rv64)
```

Notice `CMAKE_TOOLCHAIN_FILE` before `project`. That's where we specify our toolchain file, `compiler.cmake`, the file where we just picked the compilers. `${CMAKE_CURRENT_SOURCE_DIR}` is the source directory CMake is currently processing, in our case `~/cppos-lab/mine`. So why does `rv64.cmake` come after `project`? As soon as CMake reads `project`, it enables the C++ and assembly languages we asked for. We have to tell it where the toolchain file is before it probes the compilers. But `rv64.cmake` uses `PROJECT_SOURCE_DIR`, the project root, so we wait until `project` has set up the project before reading that file with `include`.

This time `add_library` takes `OBJECT`, meaning we only need to compile `boot/kernel.cpp` to an object file. We've named this build target `kernel_objects`. The last line has `link` in the name, but here we're using it to give `kernel_objects` the compiler settings from `rv64`. We haven't asked CMake to link an executable.

Let's build it. When we configure, `-S .` specifies the current directory as our source directory, `-B build` tells CMake to put the build files in `build`, and `-G Ninja` selects Ninja.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build -G Ninja
cmake --build build
grep 'kernel.cpp' build/compile_commands.json
```

The line `grep` finds should contain the `--target=riscv64-unknown-elf` we typed by hand earlier. Run the build again and Ninja will see that the file to compile hasn't changed, so it won't recompile it. Let's use `find` to locate the generated object file by name under `build`, store its path in the Bash variable `obj`, and read the instructions in the function with `llvm-objdump`.

```bash
obj=$(find build -name kernel.cpp.o -o -name kernel.cpp.obj)
echo "$obj"
llvm-objdump -d "$obj"
```

We found one file on our end. Here's its disassembly:

```text
build/CMakeFiles/kernel_objects.dir/boot/kernel.cpp.obj

Disassembly of section .text.KernelMain:

0000000000000000 <KernelMain>:
       0: 8082         	ret
```

Look at the section name at the top: `.text.KernelMain`. We just asked the compiler to give each function its own section, and here it is. We didn't even write a `return`, yet the compiler left us a `ret`. If `echo` printed a blank line, go back and check for compiler errors. If it printed several lines, replace `"$obj"` in the two lines below with the one path the compiler actually wrote to.

## Where the First Instruction Goes in Memory

Give every byte of memory in the virtual machine a number. That number is its address. We're sure you already know this from learning about addresses and pointers, so here's a quick refresher. Numbers starting with `0x` are hexadecimal. Go one byte past `0x80200000` and you're at `0x80200001`. These are all addresses inside the computer QEMU emulates. They have nothing to do with which directory you saved a file in at the terminal.

Remember who was printing before the kernel when we booted the reference project? Our firmware, OpenSBI, already occupies part of memory. In a moment you'll be able to find these two lines in your terminal:

```text
Firmware Base               : 0x80000000
Firmware Size               : 321 KB
```

We'll follow the layout of the reference project and leave `0x200000` bytes for the firmware. At 1024 × 1024 bytes per MiB, that's 2 MiB in all. Count that far from `0x80000000` and you land right at `0x80200000`. We'll put the kernel code here and leave another region of the same size before we start placing writable data at `0x80400000`. If we change the virtual machine or the firmware, we'll need to check again that there's enough memory.

Go back to `~/cppos-lab/mine` and create `boot/boot.S` with a capital `S` at the end. Write these four lines:

```asm
.section .text.boot,"ax"
.global _start
_start:
    j _start
```

Four lines on the page, but only the last one is for the processor to execute.

Don't let that `j` scare you. Read `j` as “jump.” Where to? To `_start`. Look up a line. The colon in `_start:` gives a name to the location of the instruction immediately following it. In assembly we call such a name a label. **The very next instruction happens to be `j _start`, so the jump takes us right back to itself.**

Who are the first two lines for, then? The tool that translates assembly into machine instructions is called an assembler. On the first line we tell it to put the instructions in a section called `.text.boot` in the object file. There are two letters after the name. `a` means the section needs its own memory at runtime, and `x` means it contains executable instructions. The `.global` on the second line lets the linker find `_start` from outside this object file too.

Look again. Where in those four lines did we write the address of `_start`? There's not a single number. Yet in a moment you'll be able to find it at `0x80200000`. For that we'll need the linker's help.

### Writing Each Address Just Once

Suppose we write `0x80200000` once in C++ and again in the script the linker uses. What happens if we change the address in only one place? We'd rather write it just once. Create `kernel/memory/page_config.h` and put the numbers both sides will need together there.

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

// C++ uses typed constants, and the linker script uses symbols with the same names.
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

If you've never seen a macro with parameters before, let's try the line with `kKernelText` in the middle. There are three names in parentheses after `#define`. Substitute `uintptr_t` for `type`, `kKernelText` for `name`, and `0x80200000` for `value`. Which `#define` do we substitute into? That depends on which language we tell Clang to read the file as. When we ask for C++23, Clang defines `__cplusplus` in C++ mode, so it takes the branch under `#ifdef`. We'll be able to use the typed constant `memory::kKernelText` in C++. Here we use the unsigned integer type `uintptr_t` to hold addresses and `size_t` to represent the size of a block of memory.

### Having the Linker Put the Startup Code First

The linker doesn't understand C++ `namespace` declarations, so we'll expand the same header a different way. Create `scripts/kernel.ld` and write out the full linker script, the file that tells LLD how to lay out the sections.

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

We suggest starting with the lone dot under `SECTIONS`. It stands for the address the linker has reached in the layout so far. We assign it the value of `kKernelText`. Next up is the `.text` section of the output file. Inside the braces, `*(.text.boot)` means to look in every input file for sections named `.text.boot`.

There's the name we gave the section on the first of our four lines of assembly. The `*(.text .text.*)` that follows would match `.text.boot` too. Why single it out first? Because we want the section with our startup instructions picked out first, before the rest of the code gets a turn. Mix them all together and we might end up with some ordinary function at the start. That would be awkward. Our kernel would jump straight off somewhere else.

What about the `KEEP` around it? In a moment we'll tell the linker to discard unused sections. `KEEP` explicitly tells it to retain the section containing the startup code. Keep everything and we bloat the image with a pile of things we never use. Give the linker free rein to strip things out and we might end up with the rather splendid spectacle of the linker throwing something away and then complaining at link time that it can't find it. Ha! <RefLink :id="5" preview="What KEEP does when the linker garbage-collects unused sections." />

We put read-only data in `.rodata` after the code. If we write so much code and read-only data that the current address goes past `kKernelData`, we fail the first `ASSERT`. At `kKernelData` we use `.data` for writable data that needs to be loaded into memory with its initial values. Next, `.init_array` holds the addresses of initialization functions to call at startup. Right now nobody's responsible for calling them, so the `ASSERT` there requires it to be empty. We'll come back to it in the [next article](./03-boot-asm.md).

Look farther down at `.bss`. We've reserved space both for variables that need zeroing and for the stack we'll use for function calls. `ALIGN(kPageSize)` requires the whole section to start at an address divisible by 4096. `bss_begin` records the start of the region to zero. After laying out the variables, we round the address up to a multiple of 16 and use `bss_end` to record the first address we don't have to zero. Then we move the dot forward another `0x10000` bytes to reserve 64 KiB for the stack. We call the address at the end `stack_top`.

Our kernel has just one instruction. Does the file really need 64 KiB of zeros tacked onto it? Notice the `NOLOAD` next to `.bss`. LLD makes it a section that takes up space in memory without storing the corresponding data in the file. So the file won't grow by 64 KB. We have to reserve those buffers when the code moves from the storage chip into memory! <RefLink :id="6" preview="How LLD handles NOLOAD in a linker script." />

## Having the Linker Put the Kernel Together

Time for the linker options. Open `cmake/rv64.cmake` and append the following to the end of the file.

```cmake
find_program(CPPOS_LLD ld.lld REQUIRED)
target_link_options(rv64 INTERFACE ${isa} -nostdlib "-fuse-ld=${CPPOS_LLD}" -Wl,--gc-sections)

# C++ and the linker script share address constants. A header change must regenerate the script and trigger a relink too.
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

We'll still have `clang++` drive the final link. `-nostdlib` tells it not to bring in the default startup files or standard libraries, and `-fuse-ld` specifies the LLD we just located with `find_program`. Whenever you see an option starting with `-Wl,`, what follows goes to the linker. Above we pass `--gc-sections` to clean out unused sections, and below we pass `-T` and the path to the linker script.

But which `kernel.ld` are we actually handing to the linker? Follow `script` back up. `PROJECT_BINARY_DIR` is `build`, the build directory we chose. The `add_custom_command` block in the middle uses Clang to read `scripts/kernel.ld` in the source directory and write the preprocessed result to `build/kernel.ld`. We didn't define `__cplusplus` ourselves when we read the C++ header earlier, and Clang doesn't define it when processing assembly either, so now it's the turn of `PROVIDE` under `#else`. `DEPENDS` lists the two files we read to generate the script. Change either one and we have to generate it again. `add_dependencies` makes the kernel build wait until `linker_script` is ready, and `LINK_DEPENDS` makes it relink whenever the generated script changes.

At the end we've written a CMake function called `cppos_image`. We'll pass in the name `kernel`, so `add_executable` will create a target called `kernel` using the assembly we just wrote and the C++ from our last step. If we pass any extra arguments when we call the function, the `ARGN` line forwards them to the C++ compiler. Today we'll pass only the target name. With the `.elf` suffix, the finished product is `kernel.elf`.

Next create `cmake/qemu.cmake`. We have quite a few arguments to pass to QEMU for debugging, so we might as well put the command in the project too.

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

We use `-machine virt` to pick one of QEMU's virtual development boards and give it 128 MiB of memory and one processor core. `-bios default` selects the default firmware that ships with QEMU, and `-serial stdio` lets you see serial output in the current terminal. Compare the `run` and `debug` commands. `debug` adds an uppercase `-S`, which pauses the processor as soon as the virtual machine starts. After `-gdb` we've put the local address `127.0.0.1` and port `1234`. We'll connect there from another terminal shortly. <RefLink :id="7" preview="How QEMU pauses a virtual machine and waits for GDB to connect." />

Let's cover the remaining options while we're here. `-display none` and `-monitor none` disable the virtual machine's graphical window and QEMU's own management console. We'll cover them in more detail when we talk about the serial port in the next article. `-nic none` gives the virtual machine no network card. `-no-reboot` makes it exit after shutdown instead of rebooting automatically. The `find_program` at the top works just like the one we used for LLD, only this time we're looking for QEMU. CMake fills in `$<TARGET_FILE:kernel>` in the `run` target with the actual path to `kernel.elf`. `DEPENDS kernel` gets the kernel built before `run` executes, and `USES_TERMINAL` gives QEMU direct control of the current terminal so serial output can get out and keystrokes can get in.

Now open the top-level `CMakeLists.txt` and replace its entire contents with the following lines. The old `kernel_objects` target can go. `cppos_image(kernel)` has taken over the job of compiling the object files. We don't have to change `cmake/compiler.cmake` or `boot/kernel.cpp`.

```cmake
cmake_minimum_required(VERSION 3.22)
set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/compiler.cmake")
project(cppos LANGUAGES CXX ASM)

include(cmake/rv64.cmake)
cppos_image(kernel)
include(cmake/qemu.cmake)
```

This version is shorter. We've folded `kernel_objects`, which compiled the object files, into `cppos_image`, so all we need in this file for that job is the call to it. There's a reason `qemu.cmake` comes after it. Both the `run` and `debug` targets say `DEPENDS kernel`. CMake has to see the definition of the `kernel` target before it knows that name.

Let's reconfigure and build our handwritten project. If you get an error along the way, compare the file in question with the code above, fix it, and run the same commands again. Once both commands succeed, we can use `head` to read the first six lines of the generated script.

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

Where did the `inline constexpr` we saw in C++ go? Now the same macro expands to `PROVIDE`. When a name is referenced but none of the object files being linked defines it, the linker uses the value supplied here. If you want to change the configuration later, change the numbers in the header. Edit `build/kernel.ld` and your changes will be overwritten the next time the script is generated. <RefLink :id="8" preview="When PROVIDE defines a symbol in a linker script." />

We've got `build/kernel.elf` now. List its symbols with `llvm-nm -n build/kernel.elf` and you'll find `_start` at `0x80200000`, but you won't find `KernelMain`. We neither referenced it nor put `KEEP` around its section, so the linker discarded the entire section containing the function. It'll be back when our assembly calls it in the next article.

## Did the Processor Really Reach 0x80200000

All we've read so far are files. Once QEMU starts the virtual machine, will the processor actually reach `0x80200000`? Open two terminals. Remember the GDB that can debug several processor architectures, the one we installed when we [first ran the reference project](./01-first-boot.md)? Today we'll use it.

### Starting QEMU in the First Window

```bash
cd ~/cppos-lab/mine
cmake --build build --target debug
```

After typing the command, you may see neither output from OpenSBI nor a Bash prompt. Just let it wait. We added `-S` to `debug`, so the processor hasn't even executed the first instruction after power-on. If you see `Address already in use` instead, check whether QEMU from your previous debugging session is still holding port `1234`.

### Connecting to the Processor in the Second Window

Type the following two lines in Bash in the second window. `-q` skips GDB's long introduction. We give GDB the same `kernel.elf` so it knows where `_start` is and which source line goes with it. QEMU has already loaded the kernel.

```bash
cd ~/cppos-lab/mine
gdb -q build/kernel.elf
```

Once you see `(gdb)`, the commands you type go to the debugger. Press Enter after each line and wait for `(gdb)` to reappear before typing the next. We use `target remote` to connect to the debugger port QEMU opened in the first window, then set a temporary breakpoint so the processor will stop when it gets to `_start`. The `*` before the name specifies the address of `_start` itself.

```text
target remote 127.0.0.1:1234
tbreak *_start
continue
```

Now look back at the first window. In the terminal that was so quiet a moment ago, OpenSBI has already printed a long block of text. Look for the address and mode it plans to use when handing the processor over to the kernel:

```text
Domain0 Next Address        : 0x0000000080200000
Domain0 Next Mode           : S-mode
```

Our kernel will run in Supervisor mode (S-mode), the `S-mode` on the last line. OpenSBI printed the address it intends to jump to. To find out whether the processor got there, go back to the second window. GDB should have stopped at line 4 of `boot/boot.S`. In GDB, prefix the register name with `$` to read the program counter `pc`, then use `x/i` to read the contents at that address as an instruction.

```text
x/i $pc
```

```text
=> 0x80200000 <_start>:	j	0x80200000 <_start>
```

Now GDB has read our jump instruction right out of the virtual machine's memory, at precisely the address we set in the linker script, `0x80200000`. Type `stepi` to have the processor execute one instruction and the jump lands it right back where it started.

::: tip The firmware uses the load address, not the entry point in the file header
We wrote `ENTRY(_start)` in the script, but QEMU doesn't pass the entry address from the ELF header to OpenSBI. It supplies the lowest address where the kernel was loaded into memory. That's why we put `.text.boot` right at the start of `.text` and retain it with `KEEP`. If you change the loader or the firmware, don't assume it'll choose an address the same way we observed today. <RefLink :id="9" preview="The rationale and implementation behind QEMU's change to the RISC-V boot code." />
:::

In the second window, use `kill` to end the virtual machine. When GDB asks whether to terminate the program being debugged, type `y` and press Enter. Once `(gdb)` returns, type `quit`. The first window may say that the debugger terminated QEMU. Once both windows are back in Bash, you can edit the source. To start over, run `cmake --build build --target debug` again in the first window, reopen GDB in the second, reconnect, and set the breakpoint again.

All we have in `mine` is still those four lines of assembly. We haven't even set the stack pointer `sp` yet. [Next, we'll set up the stack pointer, clear `.bss`, and use an assembly call instruction to enter a C++ function](./03-boot-asm.md).

<ReferenceCard title="References">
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
