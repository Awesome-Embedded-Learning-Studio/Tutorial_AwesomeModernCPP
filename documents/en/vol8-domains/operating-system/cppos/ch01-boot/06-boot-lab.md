---
title: "Why the Tests Still Passed After We Removed the Zeroing Code"
description: "We write a nonzero initial value in the startup assembly so the serial test can tell whether the kernel cleared witness, then deliberately disable the zeroing instruction to check that both images report an error."
chapter: 1
order: 6
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch01-boot/06-boot-lab.md
  source_hash: 75bd87a7ac085ddc283fb757edf66aaed881cc46139c5c5e1fac07b8b05190dc
  translated_at: '2026-12-29T06:21:03+00:00'
  engine: anthropic
  token_count: 3658
---

# Why the Tests Still Passed After We Removed the Zeroing Code

We replaced the instruction that writes zeros to memory in our startup assembly with `nop`, telling the processor to do nothing here. Guess what? Both the regular kernel and the one with extra checks passed the tests. Even the code we added specifically to check the result of zeroing came back with this answer:

```text
BSS: clear
cppos: supervisor online
```

That would be easy enough to understand if we were still using [the shutdown test we just wrote](./05-shutdown.md). All we asked for was a normal exit from the emulator and a message on the serial port saying the kernel had started. Nobody asked the kernel whether it had cleared the contents of the global variables. But now we've asked. How come we still can't tell the difference?

Remember the `witness` we used when we [examined the zeroing loop in the debugger](./03-boot-asm.md)? Let's bring it back. This time we'd like to be a little lazy and spare ourselves opening the debugger every time we edit the code. If someone removes the zeroing instruction later, we want one run of `check` on Linux to tell us. The Clang, QEMU, and CMake we installed earlier are all we'll need. We're still writing the kernel in C++23.

## Keeping the Kernel That Can Already Shut Down Safe

In the terminal, go back to the project you wrote yourself and look at the image we gave the emulator last time. If you still have a debugging session open, type `kill` at the GDB prompt, confirm with `y`, then type `quit`. Enter all the commands below at the shell prompt:

```bash
cd ~/cppos-lab/mine
cmake -S . -B build -G Ninja
cmake --build build --target check
llvm-nm -nC build/kernel.elf
```

If you don't see both `rv64.kernel` and `rv64.kernel_ubsan` pass, go back to [where we added the boot tests](./05-shutdown.md) and check your setup. In particular, if you can't even find the `check` target, make sure the top-level `CMakeLists.txt` includes CTest. You can also add `-DBUILD_TESTING=ON` after `-G Ninja` when configuring.

We use `llvm-nm` to list the kernel symbols in address order. Here's the end of our list:

```text
0000000080400000 B bss_begin
0000000080400000 B bss_end
0000000080400000 A kKernelData
0000000080410000 B stack_top
```

We start clearing at `bss_begin` and stop at the address `bss_end` points to. Put the start and end addresses side by side. They're identical! Remember [adding `Print` to `KernelMain` when we wrote the console in the fourth article](./04-console.md)? We replaced all of `boot/kernel.cpp`, taking out the global variable `witness` defined outside `KernelMain` along with it. Now, the very first time `bgeu` in the loop compares the addresses, the start is already equal to the end. We never get a single chance to write a zero.

But isn't `stack_top` still at a higher address? Look at `scripts/kernel.ld`. We reserved space for the kernel stack only after defining `bss_end` in the `.bss` output section. We're using `.bss` to reserve more space than the zeroing loop covers. Don't mistake the top of the stack for the end of the loop's range.

We'd rather not have you break the kernel you worked so hard to finish just to try out a mistake. Let's create a separate directory for the experiment and copy only the project's source files and build scripts into it. The `-R` in `cp` tells it to copy the contents of the directories too. The last argument specifies where the copy goes.

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/bss && cp -R mine/CMakeLists.txt mine/boot mine/cmake mine/kernel mine/scripts mine/test lab/bss/
```

If `lab/bss` already exists, `mkdir` will report an error and the `cp` that follows won't run. We can pick another name for the new directory, for example by replacing `lab/bss` here and below with `lab/bss2`. If you get a missing-file error during the copy instead, go back and check what's missing from `mine`, fill it in, and start again in another empty directory.

We didn't bring `mine/build` along. CMake recorded the source directory there, so copying that too would leave the recorded paths pointing at `mine`. Let's configure the copy from scratch instead. While we're at it, we'll make a record of the three files we're about to change:

```bash
cd ~/cppos-lab/lab/bss
pwd
sha256sum ../../mine/boot/boot.S ../../mine/boot/kernel.cpp ../../mine/test/boot.cmake > ../mine-before.sha256
```

`pwd` prints the current directory. Check that the path ends in `cppos-lab/lab/bss`. Each `..` in a path means the parent directory. Go up two levels from `bss` and we're back in `cppos-lab`. `sha256sum` calculates a checksum from the contents of each file. We use `>` to save those checksums outside the experiment directory. In a moment you'll be able to check whether the files in the original project changed too.

::: warning
If you open a fresh window halfway through the experiment, remember to type `cd ~/cppos-lab/lab/bss` and check your location with `pwd`. The files in the two projects have the same names, so the file name alone in your editor won't tell you which copy you're changing. Save the checksums just once at the start. Save them again after making changes and you'll lose the original record.
:::

## Let's Add a Line to the Test

In the experiment directory, open `boot/kernel.cpp` and change it to look like this. If you're rewriting the whole thing, delete the original lines before typing it in, then save your changes.

```cpp
#include "kernel/drivers/console.hpp"

#include <stdint.h>

volatile uint64_t witness;

extern "C" void KernelMain() {
    Print(witness == 0 ? "BSS: clear\n" : "BSS: dirty\n");
    Print("cppos: supervisor online\n");
    Shutdown();
}
```

We've put `witness` outside the function and given it the unsigned integer type `uint64_t`, which takes up exactly 8 bytes. Under C++23 a global integer defined like this has static storage duration. Even though we didn't write `= 0` after it, it should be initialized to zero before we read it. Move the definition inside the braces of `KernelMain` and make it an ordinary local integer with no initializer, and we can't just read it like this. <RefLink :id="1" preview="Zero-initialization rules for objects with static storage duration." />

We want to read `witness` from memory once, so we've kept `volatile` too. Look on either side of the question mark. If the value we read equals zero, we use the string after the question mark. Otherwise we use the one after the colon. Whichever we choose, we go on to print `cppos: supervisor online` and shut down. We've deliberately kept the shutdown call on the error path. We want to know whether the test can recognize a wrong value. A program just sitting there until it times out wouldn't tell us that.

Open `test/boot.cmake`. Add a line containing `"BSS: clear"` below `set(expected`, keeping the original boot message after it. Here's the entire edited file:

```cmake
cmake_minimum_required(VERSION 3.22)

set(expected
    "BSS: clear"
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

Remember how we cut off the part we'd already searched inside `foreach` last time? Once the script finds `BSS: clear`, it looks for `cppos: supervisor online` after it. Even if you find both messages in the log, the script will report an error if they're the wrong way around.

Let's reproduce what we saw at the start. Open `boot/boot.S` and temporarily replace `sd zero, 0(t0)` in the loop with `nop`. Keep the comparison and addition on the lines above and below it. At this point we haven't added any assembly to write a nonzero value deliberately. Save the change, then configure and build the copy for the first time:

```bash
cd ~/cppos-lab/lab/bss
cmake -S . -B build -G Ninja
cmake --build build
cmake --build build --target check
tail -n 2 build/kernel.elf.serial.log build/kernel_ubsan.elf.serial.log
```

Here's what the tests reported on our end:

```text
    Start 1: rv64.kernel
1/2 Test #1: rv64.kernel ......................   Passed    0.12 sec
    Start 2: rv64.kernel_ubsan
2/2 Test #2: rv64.kernel_ubsan ................   Passed    0.10 sec

100% tests passed out of 2
```

We asked `tail` to print the last two lines of each serial log. Even the text is identical:

```text
==> build/kernel.elf.serial.log <==
BSS: clear
cppos: supervisor online

==> build/kernel_ubsan.elf.serial.log <==
BSS: clear
cppos: supervisor online
```

If you're already seeing `dirty`, don't add an assignment to the variable just to match our result. Note which log contains `BSS: dirty`. All we know is that `witness` isn't zero. We didn't print its value. In a moment we'll arrange the contents of memory ourselves before we enter the loop.

## When That Zero Was Written

We just asked `witness` a single question: “Is your value zero right now?” It said yes, and we took that to mean our zeroing loop had done its job. What if it was zero to begin with?

The `kernel.elf` we built contains information for the loader as well as instructions for the processor to execute. The loader is responsible for putting the contents of the file into memory. The reason the processor can fetch instructions from `0x80200000` when we ask QEMU to boot the kernel is that someone has already put them there. Type these two lines in the experiment directory. The `-l` on the second line is a lowercase L:

```bash
llvm-nm -nC build/kernel.elf
llvm-readelf -l build/kernel.elf
```

We're looking for the address where `witness` lives. Here are the last few lines from `llvm-nm`:

```text
0000000080400000 B bss_begin
0000000080400000 A kKernelData
0000000080400000 B witness
0000000080400010 B bss_end
0000000080410010 B stack_top
```

This time we have something to clear. The difference between the start and the end is `10` in hex, or 16 bytes in good old decimal. But all we wrote was one 8-byte integer. Open the linker script and you'll find that `. = ALIGN(kStackAlignment)` rounds the location up to a 16-byte boundary. That's where the extra 8 bytes came from.

Now look in the output of `llvm-readelf` for `LOAD`, the segments the loader has to put in memory. Here's the line for the segment starting at `0x80400000` on our end:

```text
  LOAD           0x002000 0x0000000080400000 0x0000000080400000 0x000000 0x010010 RW  0x1000
```

Match up the columns with their headings. `FileSiz` records how many bytes to fetch from the file. The number we read here is actually zero. `MemSiz` records how much memory the segment will occupy once loaded. Add the 16 bytes we just worked out to the 64 KiB reserved for the stack and you get exactly the `0x010010` we see here. Under the ELF loading convention, if a loadable segment is longer than its contents in the file, the extra bytes should be zero. <RefLink :id="2" preview="File size and memory size for PT_LOAD in an ELF program header." />

So even after you remove the write from the loop yourself, you could very well read zero already when the program enters `_start`. Whether the emulator got zeros when it allocated the memory or wrote them again during loading is something those few characters on the serial port can't tell us. Suppose you boot a different way, say by copying just the instructions and data from the file to their addresses without even giving the loader the ELF program headers. On what grounds could we expect it to know where to fill in zeros?

## Having the Assembly Write Something Before the Loop

What if we assign a nonzero value to `witness` at the start of `KernelMain`? Look back at the call to `KernelMain`. The zeroing loop has already finished. If we assign a value in C++ and then read it, all we're checking is the number we just wrote.

Let's do it in assembly. Once the stack pointer `sp` has a value but before we load the address of `bss_begin`, we'll hold the address of `witness` in `t2` and put a familiar number in `t3`: `-1`. On our 64-bit RISC-V machine all 64 bits of `-1` are `1`. A single `sd` can write all 8 bytes. <RefLink :id="3" preview="The RV64I SD instruction stores 64 bits of data in memory." />

Open `boot/boot.S` in the copy and change it to look like this. Besides adding the three lines after `la sp, stack_top`, we need to change that `nop` back to `sd zero, 0(t0)`. Here's the complete file to save this time:

```asm
# By the time OpenSBI hands control to us here, the processor is already in Supervisor mode.
.section .text.boot,"ax"
.equ SSTATUS_SIE, 1 << 1
.equ WORD_BYTES, 8
.global _start
_start:
    csrw sie, zero
    csrci sstatus, SSTATUS_SIE
    la sp, stack_top
    la t2, witness
    li t3, -1
    sd t3, 0(t2)
    la t0, bss_begin
    la t1, bss_end
1:  bgeu t0, t1, 2f
    sd zero, 0(t0)
    addi t0, t0, WORD_BYTES
    j 1b
2:  call KernelMain
3:  wfi
    j 3b
```

Read the two `sd` instructions separately. The first, `sd t3, 0(t2)`, writes only to `witness`. We use it to set up an initial value we know isn't zero. The second, `sd zero, 0(t0)`, uses the register `zero`, which always reads as zero. Each trip around the loop moves `t0` forward by 8 bytes. With the addresses we listed earlier, the first write goes to `witness`, the second to the gap left for alignment, and the third comparison should branch to `2`.

Let's run the tests again. No need to configure this time. `check` will get Ninja to recompile the assembly file we changed and relink both images:

```bash
cd ~/cppos-lab/lab/bss
cmake --build build --target check
tail -n 2 build/kernel.elf.serial.log build/kernel_ubsan.elf.serial.log
llvm-objdump -d -C build/kernel.elf
```

Both tests passed for us, and the ends of the logs looked just as they did before. Look for `<KernelMain>` in the disassembly. Here are the first few lines from our build:

```text
0000000080200048 <KernelMain>:
80200048: 00200517     	auipc	a0, 0x200
8020004c: fb853503     	ld	a0, -0x48(a0)
80200050: c511         	beqz	a0, 0x8020005c <KernelMain+0x14>
```

If you remember how to work out addresses, start at `0x80200048`, the address of the first instruction. Add `0x200000`, which we get by shifting `0x200` left by 12 bits, then subtract the `0x48` on the next line. Hey, that gives us exactly `0x80400000`! That's where we found `witness` in the symbol table. `ld` reads those 8 bytes and the `beqz` right next to it compares the value with zero. Even if the instructions in your build are laid out differently, look for where the code reads memory and chooses a string.

## Now Take Out the Zeroing Instruction Again

We're one step short. Suppose we'd got the address wrong when setting up the initial value and written the nonzero value somewhere else. Both tests could still have passed. Open `boot/boot.S` once more. This time change only `sd zero, 0(t0)` in the loop to `nop`. Leave `sd t3, 0(t2)` above it in place, and don't touch the test script or the C++ code.

```bash
cd ~/cppos-lab/lab/bss
cmake --build build --target check
```

This time failure is exactly what we want to see. Here's what CTest printed for us:

```text
0% tests passed, 2 tests failed out of 2
```

Let's not celebrate just because we see red text. If you misspelled `nop`, the build stopped at the assembly step and we didn't even get a new kernel. What we're looking for is both tests running and both reporting that they couldn't find `BSS: clear`. Type the command below on its own on the next line to see the logs for this run:

```bash
tail -n 2 build/kernel.elf.serial.log build/kernel_ubsan.elf.serial.log
```

```text
==> build/kernel.elf.serial.log <==
BSS: dirty
cppos: supervisor online

==> build/kernel_ubsan.elf.serial.log <==
BSS: dirty
cppos: supervisor online
```

Type `cmake --build build --target run` now and you'll also find that QEMU shuts down as usual. Even the image with UBSan printed `dirty`. We changed the assembly, and the checks added to C++ don't know which region of memory we expect the assembly to clear. What made both tests report an error was our explicit requirement in the script that we see `BSS: clear`.

If you're still seeing `clear` after the change, look at the disassembly of `_start` in the copy. Check whether the `sd` that stores the value in `t3` to memory is still there, then whether the instruction that stores zero at the address in `t0` is still in the loop. We'd also check `pwd` and the latest build output together. Make sure you didn't edit the source in one directory and run the image from another.

## Restoring the Experiment

In `~/cppos-lab/lab/bss`, open `boot/boot.S` and change `nop` back to `sd zero, 0(t0)`. Keep the three lines that write the nonzero value. The complete restored file is the assembly we showed above. Save, exit, and run it again:

```bash
cd ~/cppos-lab/lab/bss
cmake --build build --target check
tail -n 2 build/kernel.elf.serial.log build/kernel_ubsan.elf.serial.log
sha256sum -c ../mine-before.sha256
```

Once we restored it, both tests passed and `BSS: clear` reappeared in both logs. Look at the checksum results too. All three original files should still match the contents we recorded at the start. If a checksum doesn't match, keep your changes and compare your source with [the shutdown project](./05-shutdown.md) and [the zeroing loop](./03-boot-asm.md). Don't overwrite your files with the experimental version.

### What If We Miss Only the Last Write of Zero

Here's a little question for you. We wrote zeros twice in this experiment, but `witness` occupies just the first 8 bytes. If the loop exited after writing the first 8 bytes, could we tell from the output we just saw?

To try it, keep working in the copy under `~/cppos-lab/lab/bss`. In `boot/kernel.cpp`, add `volatile uint64_t second;` on a new line below the definition of `witness`. That line alone won't do. On our end the linker simply discarded the unused `.bss.second`. Replace the first statement in `KernelMain` with the following line so we print `BSS: clear` only when both numbers are zero.

```cpp
    Print((witness == 0 && second == 0) ? "BSS: clear\n" : "BSS: dirty\n");
```

Open `boot/boot.S` again and add two lines after `sd t3, 0(t2)`, the instruction that writes the nonzero value to `witness`. See how `t3` still holds `-1`? We can use it to write to `second` too. If we let `second` go into the loop holding zero, we'd once again have no way to spot a missing final write.

```asm
    la t2, second
    sd t3, 0(t2)
```

Let the loop run to completion as usual. Once both tests pass, check where the two integers actually ended up.

```bash
cmake --build build --target check
llvm-nm -n build/kernel.elf
llvm-nm -n build/kernel_ubsan.elf
```

In our regular image, `witness` shared the address `0x80400000` with `bss_begin`, `second` was at `0x80400008`, and `bss_end` came at `0x80400010`. Don't guess the addresses from the order of the definitions. Check both images. Continue only if you work out that the range to clear is exactly 16 bytes and the two integers occupy 8 bytes each within it. Otherwise, go straight to restoring the copy. We don't want the part we skip at the end to be just padding.

Add `addi t1, t1, -8` between `la t1, bss_end` and the label `1:`. We've just moved the end back 8 bytes, so the loop will write only the first integer. Type `cmake --build build --target check` again. This time both our tests failed and we found `BSS: dirty` in both logs. Remove just the `addi t1, t1, -8` you added and run it again. Do both tests pass again?

Once we're done, let's put the copy back the way it was too. Restore `boot/kernel.cpp` and `boot/boot.S` to the complete versions above that use only `witness`. Leave `test/boot.cmake` alone. Run `cmake --build build --target check` one more time and confirm that both tests pass before leaving the copy.

We'll leave the experiment in `lab/bss`. When you go back to [the Station 1 contents](./index.md) to continue, it's still `~/cppos-lab/mine` you'll be working in.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="cppreference" title="Zero-initialization" url="https://en.cppreference.com/w/cpp/language/zero_initialization.html" />
<ReferenceItem :id="2" author="System V ABI" title="ELF Object File Format: Program Loading" url="https://gabi.xinuos.com/elf/07-pheader.html" />
<ReferenceItem :id="3" author="RISC-V International" title="RV64I Base Integer Instruction Set: Load and Store Instructions" url="https://docs.riscv.org/reference/isa/v20250508/unpriv/rv64.html" />
</ReferenceCard>
