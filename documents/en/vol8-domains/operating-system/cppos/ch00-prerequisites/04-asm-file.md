---
title: "A .S File from Top to Bottom: Sections, Labels, Macros, and sfence.vma"
description: "In this station's only article devoted to assembly syntax, we use trap.S from Station 4 to explore .section flags, .equ constants, local numeric labels, and how .macro and .irp expand. We compile the file on its own to count the instructions one macro produces, then see why we need sfence.vma and fence.i after switching page tables."
chapter: 0
order: 4
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch00-prerequisites/04-asm-file.md
  source_hash: ec754cd14e8ea490c9872aa721e154877232b6efb9cea54a69c90e391d72eaa7
  translated_at: '2026-12-29T06:06:30+00:00'
  engine: anthropic
  token_count: 2078
---

# A .S File from Top to Bottom: Sections, Labels, Macros, and sfence.vma

The startup code at Station 1 is seven lines of assembly. At Station 4, `trap.S` runs to over seventy. In both files we see things that start with a dot, like `.section`, `.equ`, `.macro`, and `.balign`. These aren't instructions. The processor never sees them. They're for the assembler. Let's get to know that syntax, then compile `trap.S` on its own to see what the macros actually expand to. We'll leave writing assembly to the later stations. Here we're just learning to read it.

## Anything Starting with a Dot Is for the Assembler

Look at the first two lines of `boot.S` from Station 1.

```asm
.section .text.boot,"ax"
.equ SSTATUS_SIE, 1 << 1
```

`.section` tells the assembler which section the following material goes into. An ELF file divides code and data into sections, and the linker script lays them out in memory by section name. We made up the name `.text.boot` ourselves. There's a line in the linker script specifically to put it first, so the processor starts fetching instructions there at boot. The quoted `ax` gives the section flags: `a` for allocatable and `x` for executable. We'll also see `w` for writable later. Both `.data` and `.bss` have it.

Let's compile `boot.S` on its own and look at the section flags with `llvm-readelf`.

```bash
mkdir -p ~/cppos-lab/lab/prereq-04
cd ~/cppos-lab/reference13
clang --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 -mno-relax \
    -c boot/boot.S -o ~/cppos-lab/lab/prereq-04/boot.o
llvm-readelf -S ~/cppos-lab/lab/prereq-04/boot.o | grep -E "Name|text"
```

```text
  [Nr] Name              Type            Address          Off    Size   ES Flg Lk Inf Al
  [ 2] .text             PROGBITS        0000000000000000 000040 000000 00  AX  0   0  2
  [ 3] .text.boot        PROGBITS        0000000000000000 000040 00003a 00  AX  0   0  1
```

The `AX` in the `Flg` column is the pair of letters we put in quotes. `.text` is empty because we didn't put anything in the default code section. It all went into `.text.boot`.

`.equ` gives a number a name, much like a `constexpr` constant in C++. `SSTATUS_SIE` is simply `2`. It takes up no memory and adds just an absolute symbol to the object file. `.global` declares a symbol global so other files can refer to it. Let's compile `trap.S` on its own too and take a look with `llvm-nm`.

```bash
clang --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 -mno-relax \
    -c kernel/device/rv64/trap.S -o ~/cppos-lab/lab/prereq-04/trap.o
llvm-nm -n ~/cppos-lab/lab/prereq-04/trap.o
```

```text
0000000000000000 T RunUser
0000000000000001 a SBI_PUTCHAR
0000000000000008 a SBI_SHUTDOWN
0000000000000008 a WORD_BYTES
0000000000000020 a SSTATUS_SPIE
0000000000000078 a offset
0000000000000080 a KERNEL_FRAME
00000000000000d4 t from_user
00000000000000f8 a CTX_T6
0000000000000100 a CTX_PC
```

An uppercase `T` marks a global code symbol. `RunUser` has a `.global` directive, and it's what the C++ declaration `extern "C" Trap RunUser(...)` is looking for. A lowercase `t` marks a local code symbol. Only this file knows about `from_user`. It's the trap entry point, so nothing outside the file needs to call it. A lowercase `a` marks an absolute symbol. These are all names we defined with `.equ`, and the column on the right shows their values. Notice that `SBI_PUTCHAR` is 1 and `SBI_SHUTDOWN` is 8. We'll need both numbers in the sixth article.

## Labels and Comments

Something like `_start:` is a label. It stands for the address of the next instruction. Put `.global` before the name and the whole project can find it. Leave it off and only this file knows about it.

Some labels are just numbers: `1:`, `2:`, `3:`. We can reuse numeric labels. In a reference, `1b` looks backward for the nearest `1:` and `1f` looks forward. That's how `j 1b` in the zeroing loop at Station 1 jumps back to the top of the loop, and `bgeu t0, t1, 2f` jumps to the `2:` after it. <RefLink :id="1" preview="We can define numeric local labels repeatedly. The b searches backward and the f searches forward." /> It saves us coming up with a name for every jump target.

Everything from `#` to the end of the line is a comment, just like `//` in C++. The first line of `trap.S` is a comment telling readers that the register layout has to match `trap.hpp`.

## Macros Let the Assembler Do the Looping

The two macros are the first things that catch the eye in `trap.S`. Let's take the first one.

```asm
.macro kernel_registers op
    .set offset, 0
    .irp reg,ra,gp,tp,s0,s1,s2,s3,s4,s5,s6,s7,s8,s9,s10,s11
        \op \reg, offset(sp)
        .set offset, offset + WORD_BYTES
    .endr
.endm
```

Between `.macro` and `.endm` we have a template. `kernel_registers` is its name and `op` is its parameter. Inside the template, `\op` and `\reg` are placeholders that the assembler fills in with actual arguments. The block from `.irp` to `.endr` is a loop. `reg` takes each register name in the list in turn, and the assembler expands the line in between once for each name. `.set` defines an assembly-time variable. `offset` starts at 0 and goes up by 8 with each expansion.

So the single line `kernel_registers sd` substitutes `sd` for `\op` and each of the 15 register names in turn for `\reg`, expanding into 15 `sd` instructions. When we want to read them back, we just replace `sd` with `ld`, leaving every register name and offset untouched. <RefLink :id="2" preview=".macro defines a macro, .irp repeats an expansion over a list, and .set sets a symbol at assembly time." />

The second macro has a twist: the list contains numbers.

```asm
# Register x31 (t6) holds the context pointer until the last access.
.macro user_registers op
    .irp index,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30
        \op x\index, (\index * WORD_BYTES)(t6)
    .endr
.endm
```

`x\index` builds numbered names like `x1` and `x2`. These are the same registers we called `ra` and `sp` in the previous article. The source uses numbers, and the disassembly prints aliases. We use numbers here because the register number times 8 gives us exactly its offset in `Context`. That's how we work out the structure layout at Station 4.

The assembler handles the macro. There's no loop for the processor to execute. Disassemble the `trap.o` we just built and you can see the expansion. Let's take just the stretch from `RunUser` to `from_user` and count the `sd` and `ld` instructions with `grep`.

```bash
llvm-objdump -d ~/cppos-lab/lab/prereq-04/trap.o | sed -n '/<RunUser>:/,/<from_user>:/p' > runuser.dis
grep -c "sd" runuser.dis
grep -c "ld" runuser.dis
head -20 runuser.dis
```

```text
16
32
0000000000000000 <RunUser>:
       0: 7119         	addi	sp, sp, -0x80
       2: e006         	sd	ra, 0x0(sp)
       4: e40e         	sd	gp, 0x8(sp)
       6: e812         	sd	tp, 0x10(sp)
       8: ec22         	sd	s0, 0x18(sp)
       a: f026         	sd	s1, 0x20(sp)
       c: f44a         	sd	s2, 0x28(sp)
       e: f84e         	sd	s3, 0x30(sp)
      10: fc52         	sd	s4, 0x38(sp)
      12: e0d6         	sd	s5, 0x40(sp)
      14: e4da         	sd	s6, 0x48(sp)
      16: e8de         	sd	s7, 0x50(sp)
      18: ece2         	sd	s8, 0x58(sp)
      1a: f0e6         	sd	s9, 0x60(sp)
      1c: f4ea         	sd	s10, 0x68(sp)
      1e: f8ee         	sd	s11, 0x70(sp)
      20: 00253023     	sd	sp, 0x0(a0)
```

There are 16 `sd` instructions. The macro accounts for 15, at offsets from `0x0` to `0x70` in steps of 8 bytes. The extra one is `sd sp, 0x0(a0)`, which we wrote ourselves to save the kernel stack pointer at the start of the context. Of the 32 `ld` instructions, 30 come from `user_registers ld`, loading the user's `x1` through `x30` back from the context. The other two fetch `pc` and, at the very end, `t6`.

While we're here, look at `addi sp, sp, -0x80` at the start. `0x80` is `KERNEL_FRAME`, which `trap.S` defines with `.equ` as 16 machine words. The macro saves 15 registers, leaving one slot free for 16-byte alignment. That's the stack alignment we saw in the second article.

## .balign 4 and the Extra nop

`RunUser` ends with `sret`. In the disassembly it's at `0xce` and takes 2 bytes, so we'd expect the next instruction at `0xd0`. But the `from_user` label is at `0xd4`, with a `nop` filling the gap at `0xd2`. That's the work of `.balign 4`. It requires what comes next to start at an address divisible by 4 and fills in however many bytes are missing with `nop` instructions.

```asm
    sret

.balign 4
from_user:
    csrrw t6, sscratch, t6
```

Why insist on 4-byte alignment? We have to write the address of `from_user` to the `stvec` register. But `stvec` stores only the upper bits of the address. The low two bits have another job, so the specification requires the base address to be 4-byte aligned. <RefLink :id="3" preview="The BASE field of stvec must be 4-byte aligned. The low two bits hold the mode." /> Without that padding, the address we write with `csrw stvec, t0` would lose two bits of precision.

## Why We Need Two Synchronization Instructions After Switching Page Tables

There's a run of three instructions in the middle of `RunUser`. We'll devote some time to the first one at Station 4. Here we'll cover the other two.

```text
      44: 18059073     	csrw	satp, a1
      48: 12000073     	sfence.vma
      4c: 0000100f     	fence.i
```

`csrw satp, a1` hands the user program's page table to the processor. From that point on, the processor has to look up addresses in the page table first. To speed that up, it caches the results of previous lookups. The specification is quite explicit: writing to `satp` doesn't invalidate that cache. If we change the page table but the cache still holds old results, the processor might fetch instructions from the wrong place. `sfence.vma` tells it to invalidate everything in the cache related to page tables and do a fresh lookup next time. <RefLink :id="4" preview="Writing satp doesn't automatically invalidate cached address translations. We need SFENCE.VMA." />

`fence.i` handles something else. At Station 4 we'll write the instructions of a user program into memory byte by byte, then jump there to execute them. We write memory with `sd`, but instruction fetches take a different path. There's no guarantee the two paths see the same thing. `fence.i` gets the processor to discard instructions it fetched earlier and read them from memory again. That way, when we jump, we execute the instructions we just wrote. <RefLink :id="5" preview="fence.i makes subsequent instruction fetches see instructions previously written to memory." />

::: warning
You probably wouldn't notice a problem if you left these two instructions out in QEMU, because the emulator doesn't have a real instruction cache or TLB. On real hardware, leaving them out means we might randomly execute stale instructions or use an old page table. That's a miserable thing to debug. Please keep both instructions, just as in the reference project.
:::

That's about all there is to a `.S` file. Things starting with a dot are for the assembler, labels mark addresses, macros let us loop at assembly time, and the rest are the instructions the processor executes one by one. That's it for assembly. Let's get back to the hardware. [Next, we'll explore the three privilege levels and their registers](./05-privilege-csr.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="GNU Binutils" title="Using as: Symbol Names, Numeric Local Labels" url="https://sourceware.org/binutils/docs/as/Symbol-Names.html#Numeric-Local-Labels" />
  <ReferenceItem :id="2" author="RISC-V Assembly Programmer’s Manual contributors" title="RISC-V Assembly Programmer’s Manual: Directives, Macros" url="https://github.com/riscv-non-isa/riscv-asm-manual/blob/c9cf23dbf1e543cefc8e155239dc6bebb8876e08/src/asm-manual.adoc" />
  <ReferenceItem :id="3" author="RISC-V International" title="Supervisor-Level ISA: Supervisor Trap Vector Base Address Register stvec" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="4" author="RISC-V International" title="Supervisor-Level ISA: satp Register and SFENCE.VMA" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="5" author="RISC-V International" title="Zifencei Extension for Instruction-Fetch Fence, Version 2.0" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/zifencei.html" />
</ReferenceCard>
