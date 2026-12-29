---
title: "Which Instructions Does rv64imac_zicsr_zifencei Select"
description: "We match each letter of -march in the Station 1 build command to a family of instructions, check the OpenSBI banner to see what we left out and why we can afford to, watch ret shrink from 4 bytes to 2 in the same addition function, and try linking at 0x80200000 to see why medlow fails."
chapter: 0
order: 1
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch00-prerequisites/01-isa-and-march.md
  source_hash: 762f22c53f43c9a63b5d318368d810487b38a594b270dfab8bdee06f67272bde
  translated_at: '2026-12-29T06:04:40+00:00'
  engine: anthropic
  token_count: 2387
---

# Which Instructions Does rv64imac_zicsr_zifencei Select

When we compile an addition function for RISC-V at Station 1, there's quite a string of options in the command: `--target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64`. There we mention that `c` lets us use 16-bit compressed instructions and leave the rest for Station 4. Well, we're about to embark on the exciting life of a RISC-V programmer. And as far as we're concerned, there's one big prerequisite for that life: get to know RISC-V. Otherwise, you'll be staring at a screenful of utterly inscrutable instructions. Man, what can I say!

## Getting to Know the Instruction Set

A processor's instruction set specifies which instructions it can execute and how to represent them in ones and zeros. So the next time you come across a new architecture (whoever the genius behind it happens to be), you can ask, “Where can I find the instruction set manual for your architecture?” That's what tells us how to operate your CPU.

The familiar names x86-64 and ARM both refer to instruction sets. RISC-V is another one, with a twist: the instructions come on a menu. There's a base dish, and everything else is an optional extension you order by a single letter or an abbreviation starting with `Z`. Our `-march` compiler flag places the order for the compiler, telling it what this particular customer can stomach.

The base dish is `I`, the base integer instruction set for 64-bit RISC-V. It covers addition and subtraction, memory reads and writes, jumps, and comparisons. Then we order what we need: `M` for multiplication and division, `A` for atomic operations, `F` and `D` for single- and double-precision floating point, `C` for 16-bit compressed instructions, and `H` for virtualization. The specification also has `G`, shorthand for `IMAFD` plus `Zicsr` and `Zifencei`. Order `G` and you get the whole spread. <RefLink :id="5" preview="The RISC-V extension naming conventions and the extensions covered by G." />

So what are `Zicsr` and `Zifencei`? They're two small extensions whose names start with `Z`. `Zicsr` gives us the handful of instructions that read and write control and status registers. We'll need them right at the start of Station 4. `Zifencei` has just one instruction, `fence.i`, which gets the processor to fetch instructions we've just written to memory afresh. We'll meet it when we load user programs at Station 4. <RefLink :id="3" preview="The CSR read and write instructions defined by the Zicsr extension." /> <RefLink :id="4" preview="The fence.i instruction defined by the Zifencei extension." /> Both used to be part of `I`. The specification later gave them separate names, and newer toolchains require us to spell them out in `-march`. That's why our flag has such a long tail.

Clang can list the menu itself. Type the following in a terminal. The output is long, so we've included just the first few lines we'll need.

```bash
clang --target=riscv64-unknown-elf --print-supported-extensions
```

```text
All available -march extensions for RISC-V

    Name                 Version   Description
    i                    2.1       'I' (Base Integer Instruction Set)
    e                    2.0       'E' (Embedded Instruction Set with 16 GPRs)
    m                    2.0       'M' (Integer Multiplication and Division)
    a                    2.1       'A' (Atomic Instructions)
    f                    2.2       'F' (Single-Precision Floating-Point)
    d                    2.2       'D' (Double-Precision Floating-Point)
    c                    2.0       'C' (Compressed Instructions)
    h                    1.0       'H' (Hypervisor)
    zicsr                2.0       'Zicsr' (CSRs)
    zifencei             2.0       'Zifencei' (fence.i)
```

As you can see, we've ordered five things in `rv64imac_zicsr_zifencei`: the base `I`, `M` for multiplication and division, `A` for atomics, `C` for compression, and the two little `Z` extensions.

## This Machine Can Do More Than We Ordered

Go back to the OpenSBI banner in the [project guide](../index.md) and look for the lines starting with `Boot HART`.

```text
Boot HART Base ISA          : rv64imafdch
Boot HART ISA Extensions    : sstc,zicntr,zihpm,zicboz,zicbom,sdtrig,svadu
```

The processor QEMU emulates reports `rv64imafdch` as its base instruction set. That gives it floating-point `F` and `D` and virtualization `H` on top of what we ordered, plus a whole bunch of extensions on the next line. Don't worry. Think about it: if the virtual machine supports more instructions than our cross-compiler uses, can we still run our code? Absolutely.

So why don't we order more? Floating point isn't much use in our little kernel. We're doing integer arithmetic on things like page numbers and process IDs. And when we save the registers on a trap at Station 4, we save only the 32 integer registers. If the compiler used floating-point registers, we'd have to save and restore those few dozen registers too, or the kernel would clobber the user program's floating-point values. Let's just keep the compiler from using them.

> Getting this right in Cinux nearly reduced us to tears. Get it wrong and programs go haywire in all sorts of ways!

::: warning
Don't casually change `-march` to `rv64gc`. That would let the compiler use floating-point registers to pass arguments and hold local variables, but our `Context` layout at Station 4 has no room for them. Ordering less now cuts our register-saving work in half later.
:::

## Same Addition, but ret Shrinks from 4 Bytes to 2

`-mabi=lp64` handles something else. It specifies that `long` and pointers are both 64 bits wide, integers and pointers go through integer registers, and we don't use floating-point registers to pass arguments. With `lp64d`, arguments of type `double` could go through floating-point registers. We don't need that.

Enough talk. Create a directory under `~/cppos-lab/lab` and put the addition function from Station 1 in it exactly as it is.

```bash
mkdir -p ~/cppos-lab/lab/prereq-01
cd ~/cppos-lab/lab/prereq-01
```

```cpp
extern "C" unsigned long add(unsigned long left, unsigned long right) {
    return left + right;
}
```

Let's compile it with plain old `rv64i` first, giving it just the base instruction set, and look at the disassembly.

```bash
clang++ --target=riscv64-unknown-elf -march=rv64i -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -c add.cpp -o add-rv64i.o
llvm-objdump -d add-rv64i.o
```

```text
0000000000000000 <add>:
       0: 00a58533     	add	a0, a1, a0
       4: 00008067     	ret
```

Look at the address column. The first instruction is at `0` and the second at `4`, a gap of 4 bytes. The machine code column has a full 8 hexadecimal digits per instruction. Each digit represents 4 bits, so 8 give us exactly 32 bits.

Now add `C` and the two small extensions. This is the form we'll use at every station from here on.

```bash
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -c add.cpp -o add-rv64imac.o
llvm-objdump -d add-rv64imac.o
```

```text
0000000000000000 <add>:
       0: 952e         	add	a0, a0, a1
       2: 8082         	ret
```

This time the two instructions take 2 bytes apiece, and the machine code is down to 4 hex digits. The assembly still has the very same two mnemonics. What's changed is the length. The `C` extension gives frequently used instructions an alternative 16-bit encoding. For the same `ret`, the short encoding is `8082` and the long one is `00008067`. <RefLink :id="2" preview="The C extension uses 16-bit encodings for common integer instructions." /> By the way, the two operands of the addition have traded places. The long version adds `a1` and `a0`, the short one `a0` and `a1`. The compressed add requires the first source register to be the destination register, so the compiler swapped the operands. Addition is commutative, after all.

If you're skeptical, change `-march` to `rv64gc` and compile again. The disassembly of this function looks exactly the same as before because it doesn't use a single floating-point instruction. You need a program that uses floating point to see the difference.

## Where Addresses Come From: medlow and medany

There's another compiler flag, `-mcmodel=medany`. At Station 1 we say it controls how we find addresses. Let's spell that out now. A RISC-V instruction can't hold a full 64-bit address. To refer to a variable, we have to piece an address together before we can access it. The different ways to do that are called code models. <RefLink :id="6" preview="medlow can address only the lowest and highest 2 GiB, while medany can reach 2 GiB in either direction." />

`medlow` uses `lui` to load the upper 20 bits of the address into a register, then fills in the lower 12 bits. The instructions have to encode the entire address, so we can reach only the low 2 GiB starting at zero and the high 2 GiB at the very top of the address space. `medany` uses `auipc` to add an offset to the address of the current instruction. The absolute address doesn't matter as long as the target is within 2 GiB of the current instruction in either direction.

Let's write a function that reads a global variable and compile it once with each model. `-dr` lists the relocations alongside the disassembly.

```cpp
unsigned long witness = 42;

extern "C" unsigned long read_witness() {
    return witness;
}
```

```bash
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -mcmodel=medlow -c global.cpp -o g-medlow.o
llvm-objdump -dr g-medlow.o
```

```text
0000000000000000 <read_witness>:
       0: 00000537     	lui	a0, 0x0
			0000000000000000:  R_RISCV_HI20	witness
       4: 00053503     	ld	a0, 0x0(a0)
			0000000000000004:  R_RISCV_LO12_I	witness
       8: 8082         	ret
```

```bash
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -mcmodel=medany -c global.cpp -o g-medany.o
llvm-objdump -dr g-medany.o
```

```text
0000000000000000 <read_witness>:
       0: 00000517     	auipc	a0, 0x0
			0000000000000000:  R_RISCV_PCREL_HI20	witness
       4: 00053503     	ld	a0, 0x0(a0)
			0000000000000004:  R_RISCV_PCREL_LO12_I	.Lpcrel_hi0
       8: 8082         	ret
```

Only the first instruction and the relocation names differ. The `medlow` version wants the upper 20 bits of the address of `witness`. The `medany` version wants the upper 20 bits of the distance from the current instruction to `witness`. Both numbers are still zero in the object file. We won't know what to put there until link time.

We link our kernel at `0x80200000`, well outside the low 2 GiB. If you're not convinced, go back to `~/cppos-lab/reference13`, change `medany` to `medlow` in `cmake/rv64.cmake`, and try linking in a separate build directory.

```text
ld.lld: error: ...:(function Pages::self() ...): relocation R_RISCV_HI20 out of range: 525312 is not in [-524288, 524287]; references 'Pages::self()::g_pages'
```

The linker works out that the upper 20 bits of `g_pages` come to 525312, outside the ±524288 range `lui` can hold. Change that line back to `medany` and delete the extra build directory.

## Two More Little Switches

`-mno-relax` turns off linker relaxation. We trimmed the relocations in the disassembly above to save space. Each one actually has an `R_RISCV_RELAX` right after it. That tells the linker it's free to rewrite the code here: if it finds at link time that a shorter sequence would do the job of `auipc` plus `addi`, go ahead and substitute it. <RefLink :id="7" preview="Linker relaxation can rewrite an auipc and addi pair into a shorter form." /> That's great for ordinary programs, but we'll be comparing our handwritten assembly with the disassembly line by line. If the linker quietly rewrites it, the lines won't match up, so we turn relaxation off.

`-msmall-data-limit=0` controls where small variables go. By default, variables just a few bytes long go into small data sections such as `.sdata`, intended for addressing relative to the `gp` register. Our startup code at Station 1 doesn't initialize `gp`, so we simply keep the compiler from putting variables there. Compile `global.cpp` from above once with `-msmall-data-limit=8` and once with `=0`, then look at the section names.

```bash
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -mcmodel=medany -msmall-data-limit=8 -c global.cpp -o g-sd8.o
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -mcmodel=medany -msmall-data-limit=0 -c global.cpp -o g-sd0.o
llvm-readelf -S g-sd8.o | grep -E "sdata|\.data"
llvm-readelf -S g-sd0.o | grep -E "sdata|\.data"
```

```text
  [ 4] .sdata            PROGBITS        0000000000000000 000050 000008 00  WA  0   0  8
  [ 4] .data             PROGBITS        0000000000000000 000050 000008 00  WA  0   0  8
```

`witness` has moved from `.sdata` to the regular `.data` section. Nothing else has changed. The page pool at Station 2 is global. When we look at the output of `llvm-nm` there, we'll find it in `.bss`, not in some section whose name starts with `s`.

Now we know our way around that whole string of options. But where do names like `a0`, `sp`, and `t0` in the disassembly come from? [Next, we'll count off all 32 integer registers](./02-registers.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="RISC-V International" title="RV64I Base Integer Instruction Set, Version 2.1" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/rv64.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="C Extension for Compressed Instructions, Version 2.0" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/c-st-ext.html" />
  <ReferenceItem :id="3" author="RISC-V International" title="Zicsr Extension for Control and Status Register Instructions, Version 2.0" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/zicsr.html" />
  <ReferenceItem :id="4" author="RISC-V International" title="Zifencei Extension for Instruction-Fetch Fence, Version 2.0" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/zifencei.html" />
  <ReferenceItem :id="5" author="RISC-V International" title="ISA Extension Naming Conventions" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/naming.html" />
  <ReferenceItem :id="6" author="RISC-V psABI" title="Code Models: medlow and medany" url="https://docs.riscv.org/reference/abi/v1.0/riscv-elf-code-models.html" />
  <ReferenceItem :id="7" author="RISC-V psABI" title="Linker Relaxation" url="https://docs.riscv.org/reference/abi/v1.0/riscv-elf-linker-relaxation.html" />
</ReferenceCard>
