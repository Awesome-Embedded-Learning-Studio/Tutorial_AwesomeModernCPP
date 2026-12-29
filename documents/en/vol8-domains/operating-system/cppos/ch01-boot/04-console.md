---
title: "Writing a Kernel Console, Starting with a Lowercase c"
description: "We write a console that outputs one byte at a time for our RV64 kernel, change the first c to C in GDB, and see how OpenSBI receives a request from the kernel."
chapter: 1
order: 4
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch01-boot/04-console.md
  source_hash: 88fdc61e69fa17faf4a1bae793ac14cb9452c6e14370f4b03c99551e13ff9aa2
  translated_at: '2026-12-29T06:22:58+00:00'
  engine: anthropic
  token_count: 3947
---

# Writing a Kernel Console, Starting with a Lowercase c

[Last time we cleared `.bss`](./03-boot-asm.md). To see whether `witness` was 0, we opened two terminal windows and even brought in GDB to read its value. If you were writing an ordinary C++ program, you'd probably have printed it with `std::cout` by now.

But take another look at the window running QEMU. We haven't written a single line of output yet. How come it's covered in text?

```text
Platform Console Device     : uart8250
```

We've pulled this line from OpenSBI's boot messages. OpenSBI is the firmware that runs before our kernel. It's already found a device that can send characters out and has even printed its name. Once it's our turn to run, can we ask it to print a few more characters for us?

Today we'll borrow that device to write an output-only console for the kernel. If you can walk a C++ string with a pointer, you can follow along. Once we see `cppos: supervisor online`, we'd like you to change a single number in GDB to turn the initial `c` into a capital letter. We won't even have to edit the source.

## Where the Serial Port Is and Where the Terminal Is

When we compile an ordinary C++ program on Linux, the standard library provides the implementation of `std::cout`. Once the program runs, it can ask Linux for help writing data to standard output. For example, if you start the program from a terminal and leave the output destination at its default, you'll usually see what it prints in that terminal.

We're still using Clang to compile C++23, but now the program is going to run on a 64-bit RISC-V machine emulated by QEMU. Look at `-nostdlib` in the project. We didn't even link the default standard library. Even if you tracked down an `iostream` header for it, there's no Linux running underneath cppos in the virtual machine, waiting to write our text out for us.

So where did we see `uart8250` just now? Right in the terminal where we type commands. Open `cmake/qemu.cmake` and you'll find we pass the following arguments when we start QEMU. Just take a look.

```text
-display none -serial stdio -monitor none
```

From inside the virtual machine, `uart8250` is the serial device the firmware uses to send and receive bytes. If you've ever hooked up a serial cable to a microcontroller, this time we don't even have to buy the cable. QEMU emulates the device, and we use `-serial stdio` to connect it to the QEMU process's standard input and standard output. We run QEMU in a terminal. The terminal receives the output bytes and displays them as text. <RefLink :id="1" preview="QEMU's serial port can connect to standard input and output or to other destinations." />

Notice that even with `-display none` turning off the virtual machine's graphical display, we can still see the bytes coming out of the serial port. `-monitor none` turns off QEMU's own management console too. When you see cppos print a line in a moment, don't type `ls` underneath it and wait for a directory listing. We haven't written enough code to receive even one character yet.

If the firmware can already operate the serial port, could we write a serial driver ourselves?

Of course! As long as Supervisor mode has permission to access the device, we can follow the device manual, check when it's ready to accept the next byte, and write the data to the specified location. Borrowing the firmware today saves us exactly that bit of device-specific code.

## We Give Print a String, but What Do We Give the Firmware

Let's return to the project we wrote by hand last time. If GDB is still connected to the previous QEMU session, type `kill` in GDB. When it asks for confirmation, answer `y` and then exit with `quit`. The window running QEMU may report that the job was interrupted. Once both windows are back at the command line, we can edit the code.

```bash
cd ~/cppos-lab/mine
ls boot cmake
mkdir -p kernel/drivers kernel/device/rv64
```

You should find `boot.S` and `kernel.cpp` in `boot`, and `rv64.cmake` in `cmake`. If you can't find them, go back to the previous article and check the project directory. `mkdir -p` creates any missing directories along the path and leaves us free to use the ones that already exist.

We like to start at the call site and work our way down. Open `boot/kernel.cpp` and replace everything, including the `witness` we wrote to observe zeroing in the previous article. Here's all that's left in the file.

```cpp
#include "kernel/drivers/console.hpp"

extern "C" void KernelMain() {
    Print("cppos: supervisor online\n");
    return;
}
```

Save your changes. If you compile now, of course the compiler won't find `console.hpp`. We haven't written it yet! Create `kernel/drivers/console.hpp`.

```cpp
#pragma once

void              Put(char byte);
void              Print(const char* text);
[[noreturn]] void Shutdown();
```

You may have noticed we've also declared `Shutdown`, which we'll need in the next article. We use `[[noreturn]]` to tell the compiler that this function won't return normally. We don't need it today, so we'll leave the definition for the next article too. We've deliberately kept the `return` at the end of `KernelMain`. There's a spot we'd like you to come back and look at later.

The first few bytes of the English text we want to print are `c`, `p`, and `p`, in that order. If the firmware will output one byte for us, writing `Print` is easy. Create `kernel/drivers/console.cpp`.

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

Let's take `*text++` slowly. Write it as `*(text++)` and it's easier to see what's going on. This time we fetch the character at the old address in `text`. By the next iteration, `text` points to the following character. The first time we get `c`. Only on the second pass do we get `p`. Write `(*text)++` and you'd be trying to change the character the pointer points to, which the `const char*` here won't let us do.

How many times will we call `Put`? By the time we get to the `e` in `online`, we've counted 24 characters, including the spaces and the colon. We need to send the newline `\n` after it too. Only then do we reach the zero byte `\0` the compiler appends to the string literal. That's where the loop ends. So we send 25 bytes in all, but it takes 26 bytes to store the string.

When we wrote this little function, we agreed that the pointer we pass in has to point to memory we can read all the way through a `\0`. If you hand it an array filled to the brim with 25 bytes and forget to leave room for the terminating zero, `Print` has no way of knowing how long the array is. It may read past the end.

Why cast to `unsigned char` in `Put`? What we pass to the firmware is the numeric value of the byte. In the ASCII encoding we're using, `c` has the value `0x63` in hex, or `99` in decimal. Now consider a byte with its top bit set on a platform where `char` is signed. Convert that negative value directly to a wide unsigned integer and you'll get a very large number. By going through `unsigned char` first, we pass along a number between 0 and 255.

## How the Firmware Knows We Want to Print a Character

If we handed you just a `99`, how would you know whether to print `c` or do something else? We need a convention with the firmware. Along with the data, we have to specify which service we want. RISC-V calls this interface for Supervisor software the SBI (Supervisor Binary Interface). The OpenSBI we're using is one implementation of it.

Look through the OpenSBI boot messages again. We're using OpenSBI 1.8.1 this time. In the next two lines there's an easy-to-miss `legacy`.

```text
Runtime SBI Version         : 3.0
Standard SBI Extensions     : time,rfnc,ipi,base,hsm,srst,pmu,dbcn,fwft,legacy,dbtr,sse
```

That's the group of legacy interfaces we're using. Find Console Putchar in the specification and you'll see its extension ID is `0x01`. We'll call that ID the service number below. By the SBI convention, we put `1` in the processor's `a7` register, put the numeric value of the character in `a0`, and execute an instruction called `ecall` to ask the firmware to handle our request. <RefLink :id="2" preview="The SBI specifies which registers hold the request ID and its arguments." />
<RefLink :id="3" preview="Legacy Console Putchar uses ID 1 and ignores a6." />

::: warning Will it still print if we switch firmware?
The legacy interface we're using is deprecated. Newer versions of the specification give the debug console its own DBCN extension. If you switch firmware, the SBI version number alone won't tell you whether the legacy interface is still available. Some boot messages don't list extensions either. You can run the reference project from the first article, which we know prints correctly, on the same firmware for comparison. If you plan to switch to DBCN, we'll have to supply an extension ID and a function ID according to the new interface. Changing just the `1` below won't do it. <RefLink :id="4" preview="The newer debug console provides interfaces for writing a byte and for bulk reads and writes." />
:::

Now we know what the firmware wants, we can fill in `Firmware`. Create `kernel/device/rv64/cpu.hpp`.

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

// Printing a character and shutting down both use the legacy SBI and take at most one argument.
inline long Firmware(Service service, uintptr_t value = 0) {
    return detail::EnvironmentCall(value, 0, 0, static_cast<uintptr_t>(service));
}

}
```

Follow the call from `Put`. The first argument to `Firmware` is `kPutChar`, followed by `0x63`. But by the time we reach `EnvironmentCall`, we've switched them around to give `EnvironmentCall(0x63, 0, 0, 1)`. We've reserved the two middle positions for other arguments and filled them with zeros because we don't need them this time. If you designed this little function yourself, you could certainly have just one data argument and one service number, but you'd have to change the assembly below to match.

Why? When C++ calls an assembly function, the assembly programmer has to fetch the arguments wherever the compiler put them. That's the ordinary function calling convention. On our RV64 target, `uintptr_t` is an unsigned integer wide enough to hold a pointer value, the same width as a general-purpose register. Pass four of these integers in succession and the compiler uses `a0` through `a3` in order. <RefLink :id="5" preview="The RISC-V integer calling convention allocates argument registers starting at a0." />

See the problem? The character is already in `a0`, but the service number, our fourth argument, is in `a3`, and the firmware will look for it in `a7`. All we're missing is a copy from one register to another. Create `kernel/device/rv64/cpu.S`. Mind the uppercase `S` in the extension.

```asm
# Put the two functions in separate input sections so the linker can discard an unused function.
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

Writing `mv a7, a3` copies the value of `a3` to `a7`. The original `1` is still in `a3`. You might also wonder what `li a6, 0` does. Newer versions of the SBI use `a6` to distinguish functions within an extension. The legacy service we're using ignores that register. So we clear it to zero this time, and it's still the `1` in `a7` that selects the print service.

We've named our assembly entry point `EnvironmentCall` and declared the same name with `extern "C"` in the header. That's enough for an ordinary function call. The linker can find that entry point for us. But we haven't linked OpenSBI into the kernel. How does the `ecall` that follows find the firmware?

## Where the Processor Goes on an ecall from Supervisor Mode

You should have seen a line like this in the boot messages.

```text
Domain0 Next Mode           : S-mode
```

Our kernel starts running in Supervisor mode (S-mode). The processor has several privilege levels. Which instructions we can execute and who handles them when we do depend on the current level. The ordinary applications we'll write later can run at a lower privilege level, User mode (U-mode). Our virtual machine also has a level above Supervisor mode, Machine mode (M-mode). That's where OpenSBI handles our requests.

Executing `ecall` in Supervisor mode raises a synchronous exception. Usually when you see “exception,” you probably wonder which line of code you got wrong. Here we're doing it on purpose. Why call it “synchronous”? Because we can point to the exact instruction that caused it: the `ecall` we just executed. Even with Supervisor interrupts disabled by the startup code, we can still execute `ecall`. <RefLink :id="6" preview="The privileged architecture specifies the exception causes for environment calls and the Machine-mode handler entry point." />

In our current environment, the processor records the address of the instruction that caused the exception in `mepc`, records the cause in `mcause`, and transfers control to the Machine-mode handler entry point set up by OpenSBI. We call this a trap. So far, all the processor knows is that we've made an environment call from Supervisor mode. Whether we want to write a `c` to the serial port is something OpenSBI can tell only after looking at `a7` and `a0`.

Think about what would happen if the firmware finished handling the request and returned to the exact address saved in `mepc`. We'd execute `ecall` all over again! So on a normal completion, the firmware has to adjust the return position to the `ret` after `ecall`. Only once we're back in Supervisor mode does `ret` take us back to the caller of `EnvironmentCall`. Then we can handle the next byte.

<CpposBootWalk scene="console" />

## Building the Two New Implementation Files into the Kernel

We've already included the header in `kernel.cpp`, but reading the declaration of `Print` only tells the compiler how to call it. Forget to tell CMake about `console.cpp` and the linker won't find the definition of `Print`. Add just that file and leave out `cpu.S`, and this time it'll be `EnvironmentCall` that goes missing.

Replace the whole of `cmake/rv64.cmake` with the following. Compared with the setup in the last article, all we've done is add two file names to `add_executable` and move the closing parenthesis that used to follow `boot/kernel.cpp` to the end of `console.cpp`.

```cmake
add_library(rv64 INTERFACE)
target_include_directories(rv64 INTERFACE "${PROJECT_SOURCE_DIR}")
set(isa -march=rv64imac_zicsr_zifencei -mabi=lp64 -mno-relax)
target_compile_options(rv64 INTERFACE ${isa} -mcmodel=medany -g -Wall -Wextra -Werror
    "$<$<COMPILE_LANGUAGE:CXX>:-O2;-ffreestanding;-fno-exceptions;-fno-rtti;-fno-stack-protector;-fno-threadsafe-statics;-msmall-data-limit=0;-ffunction-sections;-fdata-sections>")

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

Let's build it. If you mistyped a file name along the way, fix it and start over from the configuration line. Once the build succeeds, run the last line and we'll see the serial output.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build -G Ninja
cmake --build build
cmake --build build --target run
```

Below the OpenSBI boot messages, we got a line starting with a lowercase letter.

```text
cppos: supervisor online
```

Wait a moment. The command prompt hasn't come back, has it? Our `return` only took us from `KernelMain` back to the startup code. There's still a loop waiting for interrupts after that. Press `Ctrl+C` in this window to end the run. If you see a message saying the job was interrupted, that's because we stopped it by hand.

## Changing the First c Before It Goes Out

Restart QEMU with the `debug` target. You'll notice that even OpenSBI's boot messages haven't appeared in the first window. That's because `-S` has paused the virtual processor to wait for the debugger.

```bash
cd ~/cppos-lab/mine
cmake --build build --target debug
```

Open another terminal window and start GDB with the kernel file we just built.

```bash
cd ~/cppos-lab/mine
gdb -q build/kernel.elf
```

Enter the following commands one line at a time in GDB in the second window. We'll use `tbreak` to set a temporary breakpoint that removes itself after the first stop. Put a regular breakpoint on `EnvironmentCall` and this one line of text will have us pressing continue 25 times.

```text
target remote 127.0.0.1:1234
tbreak KernelMain
continue
```

Now look at the window running QEMU. All of OpenSBI's text is there. The only line missing is ours.

Let's set another breakpoint on the line with `3:  wfi` in `boot/boot.S`. That's line 17 for us. If you added some extra comments, adjust the line number to match your file. Then we'll wait at the very first instruction of `EnvironmentCall`. The asterisk before the function name means to use that address directly.

```text
tbreak boot/boot.S:17
tbreak *EnvironmentCall
continue
info registers a0 a3
```

When we stopped, GDB showed us the line of assembly that hadn't executed yet.

```text
5	    mv a7, a3
a0             0x63	99
a3             0x1	1
```

What we're looking at now are the arguments an ordinary function received. Use `si 2` to advance two machine instructions, just past `mv` and `li`. Let's use `x/i $pc` to see which instruction the program counter points to.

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

See how the character value hasn't changed, but the service number is now in `a7`? We've stopped here deliberately. `Print` has already read `c` from the string, but the firmware hasn't had a chance to pick it up yet. We'll change the argument to just this one call, setting `a0` to `0x43`, the code for uppercase `C`.

```text
set $a0 = 0x43
```

### A Peek Inside the Firmware

If you just want to see the result of changing the character, skip to the next subsection. We'd also like to see exactly which address `mepc` recorded. We can have GDB read `mtvec`, the register that holds the entry information for handling traps in Machine mode. The low two bits specify how the entry point works. We use `& ~3` to clear those bits, giving us the address this synchronous exception will go to.

```text
info registers mtvec
tbreak *($mtvec & ~3)
continue
info registers pc mepc mcause
```

We ran this with QEMU 11.2.0 and GDB 18.1 and got the values below. If your debugger doesn't expose these registers and reports an error, you can skip to the next subsection. If you've already stopped at `wfi`, you don't even need to type the `continue` in that subsection.

```text
pc             0x800004f8	0x800004f8
mepc           0x8020004e	2149580878
mcause         0x9	9
```

Compare this with the address `x/i $pc` just printed. `0x8020004e` is the address of `ecall`. But our `pc` is now at `0x800004f8`, inside the firmware. The `9` in `mcause` means the environment call came from Supervisor mode. That's quite separate from the service number `1` we put in `a7`. Even if we request shutdown next time, the exception cause here won't change as long as we're still executing `ecall` from Supervisor mode.

### Will the Other Letters Change Too

Still in GDB, enter the following commands to let the processor run to the temporary breakpoint in the startup code, then look at two instructions starting at the current location.

```text
continue
x/2i $pc
```

Look at the first window. On our end, the start of the line has changed.

```text
Cppos: supervisor online
```

Why hasn't the `ppos` after it changed? We changed the byte in `a0` that was going out on that one call. We never touched the memory holding the string. On the next pass through the loop `Print` read `p`, so naturally the next call put the value of `p` in `a0`. Look at the second window too. We really are back where we were waiting for interrupts.

```text
=> 0x80200034 <_start+52>:	wfi
   0x80200038 <_start+56>:	j	0x80200034 <_start+52>
```

If you accidentally stepped past the first `ecall`, don't change `a0` now. Just after we trap into Machine mode, the processor has only just reached the firmware entry point. It hasn't even executed the first instruction there. If you've gone a few steps farther, you might already have returned from the firmware. Neither is the spot where we changed the value of that first `c`.

Type `kill` in GDB, answer `y` when it asks for confirmation, then type `quit`. Exit this way after a normal run of the experiment too.

If you'd like another go, start again from where we began debugging in the two windows. You don't even have to recompile. As long as you leave the registers alone, we'll see lowercase `cppos` again.

But every time we're done reading the output, we still have to stop QEMU by hand. If we want the computer to do that work for us, running the kernel automatically after a build and checking that it printed the right text, surely we need it to exit once it's done? [Next, we'll fill in the shutdown function and write a test for the kernel boot sequence](./05-shutdown.md).

<ReferenceCard title="References">
<ReferenceItem :id="1" author="QEMU Project" title="QEMU User Documentation: Invocation" url="https://www.qemu.org/docs/master/system/qemu-manpage.html" />
<ReferenceItem :id="2" author="RISC-V International" title="SBI Specification: Binary Encoding" url="https://docs.riscv.org/reference/sbi/v3.0/binary-encoding.html" />
<ReferenceItem :id="3" author="RISC-V International" title="SBI Specification: Legacy Extensions" url="https://docs.riscv.org/reference/sbi/v3.0/ext-legacy.html" />
<ReferenceItem :id="4" author="RISC-V International" title="SBI Specification: Debug Console Extension" url="https://docs.riscv.org/reference/sbi/v3.0/ext-debug-console.html" />
<ReferenceItem :id="5" author="RISC-V International" title="RISC-V ABIs Specification: Calling Convention" url="https://riscv-non-isa.github.io/riscv-elf-psabi-doc/" />
<ReferenceItem :id="6" author="RISC-V International" title="Machine-Level ISA, Version 1.13" url="https://docs.riscv.org/reference/isa/v20250508/priv/machine.html" />
</ReferenceCard>
