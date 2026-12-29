---
title: "Startup Assembly: Setting Up the Stack, Zeroing Memory, and Calling C++"
description: "We finish _start in our handwritten kernel by disabling interrupts, setting the stack pointer, clearing .bss, and calling KernelMain. In GDB we check that the stack pointer matches stack_top and a global variable really gets cleared to 0, then see why we keep global constructors out of the kernel and what extern \"C\" does."
chapter: 1
order: 3
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch01-boot/03-boot-asm.md
  source_hash: 98e2510c7a01a28dfdef16a96682d8fb52222bc70a51b13bb8fe2216a0ebc6dc
  translated_at: '2026-12-29T06:17:55+00:00'
  engine: anthropic
  token_count: 4002
---

# Startup Assembly: Setting Up the Stack, Zeroing Memory, and Calling C++

[Last time we stopped on the kernel's first instruction in GDB](./02-cross-compile.md). We made a point of checking the stack pointer `sp` too. It read `0x80045e30`. We'd reserved 64 KiB for the stack in the linker script and even worked out that the address of `stack_top` was `0x80410000`. Why was the processor still using some other address?

Because we hadn't written a single line of startup code yet. Today we'll finish `_start`: disable interrupts, point the stack pointer at `stack_top`, clear `.bss` to zero, and `call KernelMain`. Every kernel written in C++ has to do these four things for itself. In an ordinary program the runtime library takes care of them for us. Our kernel has no runtime library. The page pool coming up at the next station and the process table are both global. They have to start counting from zero. Today we'll see who writes that zero.

## Giving the Stack Pointer a Home

Open `boot/kernel.cpp` and replace the entire contents with the following lines. We'll still compile as C++23 with the Clang setup from last time.

```cpp
extern "C" void KernelMain() {
    volatile int answer = 42;
    (void)answer;
}
```

You might be wondering what's wrong with a perfectly ordinary `int answer = 42`. We tried it on a separate copy, removing only `volatile` and keeping `-O2` optimization on as usual. All that was left of the function was the `ret` at the end. Since we never used the number we'd worked out, the compiler even skipped the instruction that writes 42. So we've added `volatile` to this `int` to make the compiler keep the accesses to it. That way we'll be able to find it in memory in a moment.

Even if we recompile now, can the processor reach those two lines? Remember the `j _start` we put in `_start`? The processor jumps right back to the same spot every time, and the linker went ahead and discarded the unused `KernelMain`. Open `boot/boot.S` and replace all four lines with the following. If we leave the old `j _start` under `_start:`, it won't matter how many lines we add after it.

```asm
# OpenSBI jumps here once the firmware has finished initializing.
# Our code goes in the .text.boot section here.
.section .text.boot,"ax"
.equ SSTATUS_SIE, 1 << 1
.global _start
_start:
    csrw sie, zero
    csrci sstatus, SSTATUS_SIE
    la sp, stack_top
    call KernelMain
1:  wfi
    j 1b
```

Let's go line by line. If you've seen a little assembly before, you'll recognize that we've put the code in the `.text.boot` section. Here's what the `ax` means:

| Letter | Meaning | Flag name |
| ---- | ------------------------------------------------------------------------- | --------- |
| `a` | **Allocatable**: the section takes up memory while the program runs and will be loaded into memory | ALLOC |
| `x` | **Executable**: the section contains executable machine instructions | EXECINSTR |

So `"ax"` means **this section needs to be loaded into memory and contains executable code**.

> Our kernel can't handle interrupts yet. When a timer reaches the appointed time, for instance, the processor can set the current program aside temporarily and go run the code that handles the interrupt. But we haven't even told it where that code lives. We certainly don't want a timer interrupting us the moment we enter the kernel. By the time the OpenSBI firmware hands us control, the processor is already in Supervisor mode (S-mode). In this mode we can read and write some special registers called control and status registers. That's what the `csr` at the start of the instructions stands for. <RefLink :id="1" preview="The Supervisor status and interrupt-enable registers." />

All right, look at the first one: `csrw sie, zero`. If you've seen an OS boot on another architecture, you'll recognize the routine. We start by disabling interrupts. Here we write 0 to the Supervisor interrupt-enable register `sie`, turning off all the individual enable bits. `zero` is an alias for the general-purpose register `x0`. Reading it always gives us 0. The next instruction, `csrci sstatus, SSTATUS_SIE`, clears the master switch, the `SIE` bit in `sstatus`. The `c` stands for clear, and `i` means we're using a number supplied directly in the instruction.

> `.equ SSTATUS_SIE, 1 << 1`! We used `.equ` at the top to give `1 << 1` the name `SSTATUS_SIE`. Bit 1 is the only bit set, so we select exactly the bit we want. With the individual enables and the master enable all cleared, Supervisor interrupts can't get through. This doesn't control the higher Machine mode. When we actually want to take timer interrupts at Station 4, we'll come back and turn those two bits on.

Look at `la sp, stack_top`. `la` is short for load address. We want to put the address represented by the symbol `stack_top` into `sp`. We haven't asked the processor to go to that address and read a number. Our linker script from last time put `stack_top` right at the end of the memory reserved for the stack. It already points to the first byte outside the stack. If we point the stack pointer at the end, won't our very first write go off the stack? That depends on the convention the compiler and the assembly programmer follow. Under the RISC-V psABI the stack grows toward lower addresses, and `sp` must be 16-byte aligned on function entry. Look at the end of `0x80410000`. Its last hex digit is 0, so it's an exact multiple of 16. <RefLink :id="2" preview="The RISC-V psABI integer calling convention and stack alignment requirements." />

You can probably read the remaining `call KernelMain` at a glance. But here's a question. All you did at the end of that C++ function was type a closing brace. How does the processor know which line of assembly to come back to? `call` saves the return address in the `ra` register, and the `ret` at the end of the function jumps back to the address in `ra`. Let's build it and see.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build -G Ninja
cmake --build build
llvm-nm -n build/kernel.elf
llvm-objdump -d build/kernel.elf
```

We've pulled out the last few lines of the `llvm-nm` output. Can you find `KernelMain` this time? An uppercase `T` means the linker put it in the code section. Note the addresses from your own build. In particular, don't compare them with the reference project we ran at the start. That kernel is much bigger than the one we're writing now.

```text
0000000080200000 T _start
0000000080200000 A kKernelText
000000008020001e T KernelMain
0000000080400000 B bss_begin
0000000080400000 B bss_end
0000000080400000 A kKernelData
0000000080410000 B stack_top
```

Look for `_start` in the output of `llvm-objdump`. Here are the lines we got. The numbers in the middle column are the machine code for the instructions. For now just look at the addresses on the left and the assembly on the right.

```text
0000000080200000 <_start>:
80200000: 10401073     	csrw	sie, zero
80200004: 10017073     	csrci	sstatus, 0x2
80200008: 00210117     	auipc	sp, 0x210
8020000c: ff810113     	addi	sp, sp, -0x8
80200010: 00000097     	auipc	ra, 0x0
80200014: 00e080e7     	jalr	0xe(ra) <KernelMain>
80200018: 10500073     	wfi
8020001c: bff5         	j	0x80200018 <_start+0x18>
```

Where did the `la` and `call` we just wrote go? In assembly we can write a common operation in one line and let the assembler replace it with one or more machine instructions. That's called a pseudoinstruction. `la sp, stack_top` became `auipc` plus `addi`. The former pads the 20-bit immediate with 12 zeros on the left and adds it to `pc`. The latter subtracts 8, giving us exactly `0x80410000`. `call` became `auipc` plus `jalr`, jumping to `KernelMain` while writing `0x80200018` into `ra`. Find that address in the disassembly. When the function returns, the next instruction should be `wfi`. <RefLink :id="3" preview="Address loads, function calls, and pseudoinstructions in the RISC-V assembly manual." />

`wfi` stands for Wait for Interrupt. At this point we have nothing else to do for now, so we allow the processor to stop and wait for an interrupt. But we can't count on it staying here forever. The RISC-V specification even lets the processor treat `wfi` as an instruction that does nothing. So the final `j 1b` jumps back to `wfi`. Even if the processor wakes up, it goes right back to waiting. What if we left out that jump? Look what's right after `0x8020001c`. We'd be running the very `KernelMain` we just returned from all over again.

## Looking at the Stack in GDB

Start QEMU in the first window and have it wait for the debugger in the second.

```bash
cd ~/cppos-lab/mine
cmake --build build --target debug
```

In Bash in the second terminal window, open the same kernel file.

```bash
cd ~/cppos-lab/mine
gdb -q build/kernel.elf
```

Once you see the `(gdb)` prompt, enter the following debugger commands one line at a time. We'll set a temporary breakpoint at the entry to `KernelMain`. Keep the asterisk before the name. We want to start at the very first machine instruction of the function.

```text
target remote 127.0.0.1:1234
tbreak *KernelMain
continue
info registers pc sp ra
x/6i $pc
```

Here's the output we got from the last two commands:

```text
pc             0x8020001e	0x8020001e <KernelMain()>
sp             0x80410000	0x80410000
ra             0x80200018	0x80200018 <_start+24>
=> 0x8020001e <KernelMain()>:	addi	sp,sp,-16
   0x80200020 <KernelMain()+2>:	li	a0,42
   0x80200024 <KernelMain()+6>:	sw	a0,12(sp)
   0x80200026 <KernelMain()+8>:	lw	zero,12(sp)
   0x8020002a <KernelMain()+12>:	addi	sp,sp,16
   0x8020002c <KernelMain()+14>:	ret
```

This time `sp` matches. `pc` holds the address we wanted to go to, and `ra` holds the address we want to come back to. On entry the function subtracts 16 from `sp` to make room for local variables. You can see where the compiler put `answer` on the `sw a0,12(sp)` line. It writes 42 at an address 12 bytes above `sp`. We call the space the function uses on the stack for this call a stack frame. As the function returns, `addi sp,sp,16` adds 16 back to `sp` and the local variable is gone. We allowed RISC-V compressed instructions when we compiled, so you'll see some instructions taking just two bytes.

We've turned this bit of disassembly into a step-by-step demonstration, starting just after `call KernelMain` has executed. Click “Next” a few times to see how `sp` changes and where 42 goes. The demo uses the instructions and addresses listed above. Clicking the button doesn't advance GDB in the other window. We'll come back for a closer look at what goes in each slot in a stack frame when we save registers on a trap at Station 4.

<CpposBootWalk scene="stack" />

Type `kill` in GDB in the second window. When it asks for confirmation, type `y` and press Enter. Once the prompt returns, type `quit`. When QEMU exits in the first window, we can edit the code.

## Global Variables Have to Start at Zero

Last time `KernelMain` itself wrote that 42 to the stack. Suppose we move the variable outside the function and take off the `= 42` too. Who guarantees we'll get 0 the first time we read it in `KernelMain`? C++23 requires zero-initialization for a global integer with no initializer. Which section it goes in and who writes that zero are for our chosen toolchain and startup environment to sort out. <RefLink :id="4" preview="Zero-initialization of variables with static storage duration that aren't constant-initialized." /> This matters especially in a kernel. The page pool at the next station and the process table later on both rely on global variables counting from zero.

Open `boot/kernel.cpp` and replace the entire file with the following code.

```cpp
#include <stdint.h>

volatile uint64_t witness;

extern "C" void KernelMain() {
    (void)witness;
}
```

We've named this global variable `witness` so it can bear witness to our zeroing loop. `<stdint.h>` gives us `uint64_t`, an unsigned integer type exactly 64 bits wide. We've kept `volatile` to make the compiler retain the read of that integer in `(void)witness`. Look, there isn't even an equals sign in the function. We'll need someone else to write the 0.

Let's rebuild. We've added an uppercase `-S` to `llvm-nm`. This time there's an extra column to the right of the address showing the size of the symbol.

```bash
cd ~/cppos-lab/mine
cmake --build build
llvm-nm -nS build/kernel.elf
```

Here are the last few lines.

```text
0000000080400000 0000000000000000 B bss_begin
0000000080400000 0000000000000008 B witness
0000000080400010 0000000000000000 B bss_end
0000000080400010 0000000000000000 A kKernelData
0000000080410010 0000000000000000 B stack_top
```

`witness` sits between `bss_begin` and `bss_end` and takes up 8 bytes. But why is `bss_end` at `0x8040010` rather than `0x80400008`? Look back at [the lines where we reserved space for the stack in the linker script](./02-cross-compile.md). There's a `. = ALIGN(kStackAlignment)` before `bss_end`. The linker rounded the current location up to a multiple of 16. The 8 bytes left in the gap are called padding. So the range we need to clear runs from `bss_begin` to `bss_end`, or `[bss_begin, bss_end)` in mathematical interval notation. We stop at `bss_end` without writing to the byte it points to.

Open `boot/boot.S` and add the zeroing loop between `la sp, stack_top` and `call KernelMain`. Here's the whole file after the change.

```asm
.section .text.boot,"ax"
.equ SSTATUS_SIE, 1 << 1
.equ WORD_BYTES, 8
.global _start
_start:
    csrw sie, zero
    csrci sstatus, SSTATUS_SIE
    la sp, stack_top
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

We've borrowed two temporary registers, `t0` and `t1`. `t0` holds the address we'll write to next, and `t1` holds the end of the range to clear. In assembly, `1:`, `2:`, and `3:` are called local numeric labels. `2f` tells the assembler to look down the file for the nearest `2:`, while `1b` looks back up. Think of them as handy names for nearby locations. <RefLink :id="5" preview="Reusing local numeric labels and which definition a forward or backward reference finds." />

Let's read on from `1:`. `bgeu` compares the contents of two registers as unsigned integers. As soon as the address in `t0` is greater than or equal to the address in `t1`, we jump to `2:` to call `KernelMain`. If the address in `t0` is still smaller, we keep going down the file. We don't actually write memory until `sd zero, 0(t0)`. Read `0(t0)` as “the address in `t0` plus 0 bytes.” The value to write comes from `zero`, the register that always reads as 0. `sd` stands for store doubleword. It writes 8 bytes at a time. After the write, `addi` adds the constant 8 to `t0`, and `j 1b` jumps back to the comparison. <RefLink :id="6" preview="The RV64I SD instruction writes 64 bits." />

The start is already aligned to the page size of 4096 bytes and the end is a multiple of 16. Writing 8 bytes at a time leaves nothing over at the end. Once the function we called with `call KernelMain` returns, the processor should execute the `wfi` next to `3:` and wait for an interrupt.

## Watching the Memory Actually Get Cleared in GDB

Let's start a fresh debugging session. Run the following command in the first window.

```bash
cd ~/cppos-lab/mine
cmake --build build --target debug
```

In the second window, reopen the ELF file we just built too.

```bash
cd ~/cppos-lab/mine
gdb -q build/kernel.elf
```

This time we'll look at memory as soon as we reach `_start`, before letting the processor run through the zeroing loop. `&witness` takes the address of the global variable. In `x/2gx`, the first `x` means examine memory, `2g` tells GDB to read two consecutive 8-byte numbers, and the final `x` asks for hexadecimal output. <RefLink :id="7" preview="How GDB's x command selects the count, display format, and number of bytes per read." />

```text
target remote 127.0.0.1:1234
tbreak *_start
continue
x/2gx &witness
```

The output on our end is a bit of a letdown. We haven't executed even the first instruction of our kernel, and both numbers are already 0.

```text
0x80400000 <witness>:	0x0000000000000000	0x0000000000000000
```

If we just let it run and read two zeros again at `KernelMain`, could we say for sure that our zeroing code was right? We wouldn't dare. All we can say is that on this run, with QEMU loading this ELF file, the 16 bytes we read when we stopped at `_start` happened to be all zeros. Change the way you load the kernel or switch to a different development board and you'll need to check again what's in that memory when the kernel takes over.

Let's write some numbers there ourselves. These are GDB commands. The braces after `set` tell the debugger to write to memory at the specified address as a particular type. Here `unsigned long long` takes up 8 bytes, exactly the size of `witness`. We cast the address to `char *` so that adding 8 in a GDB expression moves us forward 8 bytes and lets us write into the padding.

```text
set {unsigned long long}&witness = 0x1122334455667788
set {unsigned long long}((char *)&witness + 8) = 0xaabbccddeeff0011
x/2gx &witness
```

```text
0x80400000 <witness>:	0x1122334455667788	0xaabbccddeeff0011
```

We'll stop the processor just before the call into C++. This time we've put a temporary breakpoint directly on line 16, where `call KernelMain` is. If your line numbers differ, use the line number of `call` in your file.

```text
tbreak boot.S:16
continue
x/2i $pc
info registers sp t0 t1
x/2gx &witness
```

See how `t0` and `t1` now match? Both numbers in memory have been cleared to 0 too.

```text
16	2:  call KernelMain
=> 0x8020002c <_start+44>:	auipc	ra,0x0
   0x80200030 <_start+48>:	jalr	14(ra)
sp             0x80410010	0x80410010
t0             0x80400010	2151677968
t1             0x80400010	2151677968
0x80400000 <witness>:	0x0000000000000000	0x0000000000000000
```

The top of the stack is still at `0x80410010`. We haven't touched a single byte of those 64 KiB. We've put the sequence from `la t1, bss_end` to the jump out of the loop below. Click “Next” to see which 8 bytes each of the two writes clears. Uncheck “Include witness” to see what happens with an empty range.

<CpposBootWalk scene="bss" />

What do you think we'd see in memory when we stop at `call` if we replaced `sd zero, 0(t0)` with a do-nothing `nop`? Both numbers would still be there. But when you read `witness` in `KernelMain`, the 0 QEMU left at load time is still there. You can't tell anything's wrong just by looking at the value you read. In [the sixth article](./06-boot-lab.md) we'll do that experiment and see whether the boot test catches it.

As usual, type `kill`, confirm with `y` when asked, then type `quit` to exit the debugger.

## No Hidden Startup Code in the Kernel

Now `witness` is 0 on entry to the function. But what if we want a member of a global object to hold 42 instead of 0? If you've written C++ constructors before, you probably have an idea already. Just pass 42 to the constructor, right? Unfortunately the linker reported an error before we even got a chance to open GDB:

```text
ld.lld: error: kernel requires constant initialization
```

The error comes from the `ASSERT` after `.init_array` in the [linker script](./02-cross-compile.md). In an ordinary C++ program, startup code in the runtime library calls the constructors of global objects for us before we enter `main`. The addresses of those functions are collected in `.init_array`. We haven't linked a runtime library into our kernel, and nothing in `boot.S` calls the functions in that table either. If we let it stay in the kernel, one day you might define a global object in another file and suddenly have extra code running at boot that we can't see in `boot.S`. If that code goes wrong, we can't even print a single character to the serial port yet. So we tell the linker to keep all those entries and report an error at link time if they take up any space at all. <RefLink :id="8" preview="How ELF describes the array of initialization function pointers in .init_array." />

That's one difference between an OS and an ordinary program. We can't have invisible code running at boot in our kernel. What about initial values, then? For anything we can determine at compile time, we write `constinit` so the compiler can prepare it in `.data` and we can bring it in from the file when we load the kernel. Anything that has to wait until runtime, we write out explicitly in `KernelMain`. <RefLink :id="9" preview="constinit ensures that a variable's initialization is constant initialization." /> That's how we'll write the page pool and the process table later.

## What extern "C" Does

There's still one thing we haven't explained. We're writing a C++ function, so what's that `extern "C"` doing in front of its name? Remember what the linker error `undefined symbol: KernelMain` looks like? Change that line in a copy to `void KernelMain() {` and link again to see it. Look at the assembly and C++ object files separately with `llvm-nm`. In the assembly object file, `U KernelMain` is waiting for the linker to find a definition. But the C++ object file has only `_Z10KernelMainv`.

In C++ you can give two functions the same name as long as their parameter lists are enough to tell them apart. But if the names we hand to the linker are identical too, how will the linker know which one we want to call?

Clang follows C++ conventions and encodes information such as the parameter types in the symbol name. We call that name mangling. Give the function C language linkage with `extern "C"` and Clang produces the `KernelMain` our assembly is looking for. You can still write C++ in the function body. We haven't handed the entire file over to a C compiler. <RefLink :id="10" preview="C++ language linkage specifications and function names." /> From now on we'll put this in front of every C++ function we need to call from assembly.

You now have a kernel in `mine` that can boot, set up the stack, zero memory, and call into C++. But it can't say a word yet. [Next, we'll teach the kernel to print characters to the serial port](./04-console.md) so it can say hello to you itself.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA: Supervisor CSRs" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="RISC-V psABI: Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
  <ReferenceItem :id="3" author="RISC-V Assembly Programmer’s Manual contributors" title="RISC-V Assembly Programmer’s Manual" url="https://github.com/riscv-non-isa/riscv-asm-manual/blob/c9cf23dbf1e543cefc8e155239dc6bebb8876e08/src/asm-manual.adoc" />
  <ReferenceItem :id="4" author="cppreference" title="Zero-initialization" url="https://en.cppreference.com/w/cpp/language/zero_initialization.html" />
  <ReferenceItem :id="5" author="GNU Binutils" title="Using as: Numeric Local Labels" url="https://sourceware.org/binutils/docs/as/Symbol-Names.html#Numeric-Local-Labels" />
  <ReferenceItem :id="6" author="RISC-V International" title="RV64I Base Integer Instruction Set: Load and Store Instructions" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/rv64.html" />
  <ReferenceItem :id="7" author="GNU GDB" title="Debugging with GDB: Examining Memory" url="https://sourceware.org/gdb/current/onlinedocs/gdb.html/Memory.html" />
  <ReferenceItem :id="8" author="Xinuos" title="ELF Object File Format: Sections" url="https://gabi.xinuos.com/elf/03-sheader.html" />
  <ReferenceItem :id="9" author="cppreference" title="constinit specifier (since C++20)" url="https://en.cppreference.com/w/cpp/language/constinit.html" />
  <ReferenceItem :id="10" author="cppreference" title="Language linkage" url="https://en.cppreference.com/w/cpp/language/language_linkage.html" />
</ReferenceCard>
