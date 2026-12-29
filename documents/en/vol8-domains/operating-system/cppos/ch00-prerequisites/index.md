---
title: "Station 0: Getting to Know RISC-V and Our Virtual Machine"
description: "Before we write a kernel, let's cover the RISC-V basics we'll need for the next thirteen stations: the instruction set and compiler flags, the 32 integer registers, how to read disassembly and .S files, the three privilege levels and their registers, traps, and the SBI."
chapter: 0
order: 0
sidebar_order: 0
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch00-prerequisites/index.md
  source_hash: 5b1b6e49fd7cf747d4d4e7af3e8f94c617f441abc58f9b6bee260f462273ee37
  translated_at: '2026-12-29T06:09:24+00:00'
  engine: anthropic
  token_count: 1203
---

# Station 0: Getting to Know RISC-V and Our Virtual Machine

In the [project guide](../index.md) you saw `cppos>` and the long OpenSBI banner that scrolled by at boot. We'll use every line of that banner over the next thirteen stations. But if we introduce things only as we need them, we'll keep having to stop midway through an explanation to say what Supervisor mode is or what a CSR is. So before we start writing the kernel, let's set aside a whole station to get acquainted.

We won't cover C++ or write any kernel code at this station. If you've already written RISC-V assembly or read the privileged specification, feel free to skip ahead to [Station 1](../ch01-boot/index.md). If the only assembly you've seen is x86 in a textbook, or you've never read a line of assembly in your life, start here. All six articles are short. Each answers one question and ends with a little experiment you can finish in a few minutes.

<ChapterNav variant="sub">
  <ChapterLink href="01-isa-and-march">Which Instructions Does rv64imac_zicsr_zifencei Select</ChapterLink>
  <ChapterLink href="02-registers">Are a0 and x10 the Same Register? What the 32 Integer Registers Do</ChapterLink>
  <ChapterLink href="03-read-objdump">Reading Addresses, Machine Code, and Pseudoinstructions Side by Side</ChapterLink>
  <ChapterLink href="04-asm-file">A .S File from Top to Bottom: Sections, Labels, Macros, and sfence.vma</ChapterLink>
  <ChapterLink href="05-privilege-csr">Three Privilege Levels: Who Can Access Which Registers</ChapterLink>
  <ChapterLink href="06-trap-sbi">What the Processor Does for Us When We Execute ecall</ChapterLink>
</ChapterNav>

## A Place for Our Experiments Before We Start

The experiments at this station are little exercises that don't require changes to the kernel. We'll keep them all under `~/cppos-lab/lab`. The project we'll write by hand starting at Station 1 goes in `~/cppos-lab/mine`. Keep the two separate. Type this in a Linux terminal:

```bash
mkdir -p ~/cppos-lab/lab
```

We'll use the tools in [the table on the home page](../index.md#动手之前要备好的工具). There's nothing else to install.

For articles two, five, and six, we'll need a working kernel to observe. We'll use [the reference project from Station 13](../ch13-isolation/index.md), which shows what we'll have after all thirteen stations. Make a copy of it. The repository root is the directory that contains `code` and `documents`.

```bash
cp -r code/volumn_codes/vol8-labs/cppos/ch13-isolation ~/cppos-lab/reference13
cd ~/cppos-lab/reference13
cmake -S . -B build -G Ninja -DBUILD_TESTING=OFF
cmake --build build --target kernel
ls build/kernel.elf
```

Once `ls` lists `build/kernel.elf`, we can use that kernel for as many debugging sessions as we like. At Station 1 we'll copy a different project to `~/cppos-lab/reference`, so the two won't interfere with each other.

## What Each of the Six Articles Covers

[Which instructions does rv64imac_zicsr_zifencei select](./01-isa-and-march.md)? Every time we compile, we pass `-march=rv64imac_zicsr_zifencei -mabi=lp64`. The first article matches each letter to a family of instructions, then checks `Base ISA` in the OpenSBI banner to see what we've left out and why we can afford to. Compile the same addition function with `rv64i` and `rv64imac` and you'll see `ret` shrink from 4 bytes to 2.

[Are a0 and x10 the same register](./02-registers.md)? The 32 integer registers have two sets of names. The compiler and disassembler use aliases like `a0` and `sp`. The second article gives the full mapping, explains which registers a function call can clobber and which it can't, and shows how the ninth argument of a nine-argument function ends up on the stack. When we lay out the registers in `Context` at Station 4, we'll follow the numbering in this table.

[How do we read addresses, machine code, and pseudoinstructions in disassembly](./03-read-objdump.md)? We'll look at `llvm-objdump` output at every station from here on. The third article shows what each of the four columns means, how the low two bits of the machine code tell us whether an instruction takes 2 bytes or 4, and what happens to handy pseudoinstructions like `la`, `call`, and `ret` that we can't seem to find after compiling.

[What's in a .S file from top to bottom](./04-asm-file.md)? This is the only article at this station devoted to assembly. The quoted `ax` in `.section`, `1b` and `1f`, `.macro` and `.irp`, and `sfence.vma` and `fence.i` all appear in the `.S` files at Stations 1 and 4. We'll get to know the syntax, then compile `trap.S` from Station 4 and count how many instructions one macro expands into.

[Who can access which registers at the three privilege levels](./05-privilege-csr.md)? CSRs aren't in memory. They have a numbering system of their own. The fifth article gives us a table of the S-mode registers the kernel will use, introduces a few M-mode registers, and works out which exceptions the firmware delegates to us from `MEDELEG` and `MIDELEG` in the banner. We'll even try reading `mstatus` in Supervisor mode on purpose to see what happens.

[What does the processor do for us when we execute ecall](./06-trap-sbi.md)? We use the same `ecall` to request shutdown that a user program uses to ask the kernel for help. The sixth article explains the SBI convention, which registers the hardware fills in automatically on a trap, and what `sret` restores. Then we'll stop the kernel from the fifth article a few times in GDB and see a user program's `ecall` report 8 and the timer report `0x8000000000000005`.

## Finding Your Way Around the Manuals

The `<RefLink>` references in the articles ahead point to the official RISC-V specifications. There are several volumes. Knowing which one to reach for saves a lot of time, so here's how we look things up.

| What you want to know | Which manual | Where to look |
| --- | --- | --- |
| What an instruction does and how it's encoded | Unprivileged specification | RV64I base integer instruction set, C compressed instructions, Zicsr, and Zifencei |
| What each bit of a CSR means, or the table of scause codes | Privileged specification | Machine and Supervisor chapters |
| Register aliases, argument passing, and stack alignment | psABI | Register convention and procedure calling convention |
| SBI extension IDs, function IDs, and error codes | SBI specification | Binary encoding, legacy extensions, and the TIME extension |
| Pseudoinstruction expansions and `.section` flags | Assembly Programmer's Manual | Tables of pseudoinstructions and assembler directives |

The specifications are all in English. There's no need to read them from the beginning. Go in with a specific question, say, “What does a 1 in bit 8 of scause mean?” Turn to the `scause` section in the Supervisor chapter and a single row in the table gives you the answer.

Now open a terminal. We'll start with [that string of letters](./01-isa-and-march.md).
