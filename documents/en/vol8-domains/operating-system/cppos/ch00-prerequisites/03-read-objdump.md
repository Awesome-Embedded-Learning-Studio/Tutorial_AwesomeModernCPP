---
title: "Reading Addresses, Machine Code, and Pseudoinstructions Side by Side"
description: "The four columns in llvm-objdump's output show addresses, machine code, instructions, and operands. We read _start from the Station 13 kernel alongside boot.S, use the low two bits of the machine code to tell 2-byte instructions from 4-byte ones, see what la, call, and ret turn into, and use llvm-mc to turn machine code back into instructions."
chapter: 0
order: 3
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch00-prerequisites/03-read-objdump.md
  source_hash: b648f5294852c08178b269e6aeb98f17ddb412f56ee16ee213bb16d1934f736a
  translated_at: '2026-12-29T06:06:30+00:00'
  engine: anthropic
  token_count: 1792
---

# Reading Addresses, Machine Code, and Pseudoinstructions Side by Side

We saw `li`, `mv`, and `ret` in the disassembly in the previous article. Search the whole RISC-V specification and you won't find a single one of them in the instruction tables. The specification didn't leave them out. They're shorthand that assembly programmers use for common combinations, called pseudoinstructions. The disassembler recognizes them and prints the short names too. Let's go over how to read disassembly. We'll sort out the four columns, see what pseudoinstructions expand to, and finish with a cheat sheet for the next thirteen stations.

## What's in the Four Columns

In a terminal, open up the kernel from Station 13 and look at just the `_start` section. Pull up its source file, `boot/boot.S`, too.

```bash
cd ~/cppos-lab/reference13
llvm-objdump -d build/kernel.elf --disassemble-symbols=_start
```

```text
0000000080200000 <_start>:
80200000: 10401073     	csrw	sie, zero
80200004: 10017073     	csrci	sstatus, 0x2
80200008: 00311117     	auipc	sp, 0x311
8020000c: ff810113     	addi	sp, sp, -0x8
80200010: 00200297     	auipc	t0, 0x200
80200014: ff028293     	addi	t0, t0, -0x10
80200018: 00301317     	auipc	t1, 0x301
8020001c: fe830313     	addi	t1, t1, -0x18
80200020: 0062f663     	bgeu	t0, t1, 0x8020002c <_start+0x2c>
80200024: 0002b023     	sd	zero, 0x0(t0)
80200028: 02a1         	addi	t0, t0, 0x8
8020002a: bfdd         	j	0x80200020 <_start+0x20>
8020002c: 00002097     	auipc	ra, 0x2
80200030: ab2080e7     	jalr	-0x54e(ra) <KernelMain>
80200034: 10500073     	wfi
80200038: bff5         	j	0x80200034 <_start+0x34>
```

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

The first column is the address, the byte in memory where this instruction starts. The second is the machine code, the actual ones and zeros the processor reads, printed in hex. The third is the instruction name and the fourth lists the operands. We write what's on the right, the processor executes the numbers in the middle, and the first column tells us where the linker put them.

The names in angle brackets are symbols. `<_start>` tells us this block starts at `_start`, and `<_start+0x2c>` tells us the address is `0x2c` bytes past `_start`. Read an operand like `0x0(t0)` as the address in `t0` plus `0x0` bytes, much like `*(t0 + 0)` in C++.

## Two Bytes or Four: Check the Low Two Bits

Count down the address column. The first nine instructions are 4 bytes apart. After `80200024` the gap suddenly drops to 2 bytes, then another 2, and then we're back to 4. The machine code column agrees: 8 hex digits for a 4-byte instruction, just 4 for a 2-byte one.

This isn't a formatting trick. RISC-V encodes the instruction length in the lowest two bits of the machine code. If they're `11`, the instruction is 4 bytes long. The other three possibilities all mean 2 bytes. <RefLink :id="1" preview="RISC-V instruction encodings use the low two bits to distinguish 16-bit instructions from 32-bit ones." /> That way, once the processor has fetched the first two bytes, it knows how many more to fetch.

`02a1` in binary is `0000 0010 1010 0001`. The low two bits are `01`, so that's 2 bytes. The last digit of `0062f663`, `3`, is `0011`. The low two bits are `11`, so that's 4 bytes. That's how the disassembler finds instruction boundaries. Count the same way and you can spot compressed instructions in the disassembly at a glance. At Station 1 we say that the `c` in our compiler flags allows compressed instructions. Now you can see the bytes it saves.

Machine code sits in memory in order of increasing address, but the hex column prints it as an integer. The machine code for `ret` prints as `8082`. In memory it's `82` first, then `80`. Once we know that, we can translate machine code back into assembly. That's exactly what LLVM's `llvm-mc` does.

```bash
mkdir -p ~/cppos-lab/lab/prereq-03
cd ~/cppos-lab/lab/prereq-03
echo "0x82 0x80" | llvm-mc -disassemble -triple=riscv64 -mattr=+c
echo "0x73 0x00 0x00 0x00" | llvm-mc -disassemble -triple=riscv64 -mattr=+c
echo "0x13 0x05 0xa0 0x02" | llvm-mc -disassemble -triple=riscv64 -mattr=+c
```

```text
	ret
	ecall
	li	a0, 42
```

`-mattr=+c` tells it this customer can stomach compressed instructions. Leave it out and it won't recognize 16-bit encodings. `0x82 0x80` translates back to `ret`, `0x73 0x00 0x00 0x00` to `ecall`, and `0x13 0x05 0xa0 0x02` to `li a0, 42`, the line at the start of our user program at Station 4. In the fifth article we'll get the processor to report the machine code of an illegal instruction. That's when this tool will come in handy.

## What Pseudoinstructions Expand To

Now look back at the source and the disassembly of `_start`. Wherever they don't match, we're looking at a pseudoinstruction. Let's match them up one at a time.

The single line `la sp, stack_top` in the source becomes `auipc sp, 0x311` plus `addi sp, sp, -0x8` in the disassembly. `la` stands for load address. It loads the address of a symbol into a register. As we saw earlier, `medany` works out a distance from the current instruction. `auipc` shifts its immediate left by 12 bits, adds it to `pc`, and puts the result in `sp`. Then `addi` fills in the low 12 bits. Try it on a calculator: add `0x311000` to `0x80200008`, then subtract 8, and you get `0x80511000`. Check with `llvm-nm` and sure enough, that's where `stack_top` is.

`call KernelMain` becomes another pair, `auipc ra, 0x2` plus `jalr -0x54e(ra)`. `call` has two jobs: jump to `KernelMain` and leave the return address in `ra`. `auipc` first works out how far to go from here. Then `jalr` jumps by that distance and writes the return address to `ra` while it's at it. The disassembler prints `<KernelMain>` as the target of `jalr`. It found the name for that address in the symbol table.

Farther down, `ret` and `j 1b` are already pseudoinstructions in the source. Underneath, `ret` is `jalr x0, 0(ra)`. It jumps to the address in `ra` and writes the return address to `x0`, which amounts to throwing it away. `j` is really `jal x0, ...`, another jump that leaves no return address. The disassembler recognizes both combinations, so it still prints `ret` and `j`. Then there's `nop`, really `addi x0, x0, 0`. In the next article we'll see it used as alignment padding at the end of `trap.S`.

Let's put these in a table. We can add to it as we meet new pseudoinstructions at later stations.

| Pseudoinstruction | Actual instructions | What it does |
| --- | --- | --- |
| `li rd, imm` | `addi rd, x0, imm`, preceded by `lui` for large numbers | Loads a constant into a register |
| `mv rd, rs` | `addi rd, rs, 0` | Copies one register's value to another |
| `la rd, symbol` | `auipc rd, hi` plus `addi rd, rd, lo` | Loads the address of a symbol into a register |
| `call symbol` | `auipc ra, hi` plus `jalr ra, lo(ra)` | Calls a function and leaves the return address in `ra` |
| `ret` | `jalr x0, 0(ra)` | Returns via `ra` |
| `j label` | `jal x0, label` | Jumps unconditionally |
| `beqz rs, label` | `beq rs, x0, label` | Branches if the register is zero |
| `bnez rs, label` | `bne rs, x0, label` | Branches if the register is nonzero |
| `nop` | `addi x0, x0, 0` | Does nothing |

The Assembly Programmer's Manual has a complete table of these shorthands. <RefLink :id="3" preview="The assembly manual's pseudoinstruction table and the real instructions behind each entry." /> When you run into an unfamiliar instruction, check the table first to see whether it's a pseudoinstruction. Then look up the encoding of the underlying instruction in the specification.

## A Cheat Sheet to Get Us Through

We'll use the same few families of instructions over and over in the next thirteen stations. We've put them together here so you can come back and look up anything unfamiliar. We'll stick to what each one does in our kernel. For the detailed encodings and edge cases, see the manual.

| Category | Instructions | What we use them for |
| --- | --- | --- |
| Arithmetic | `addi`, `add`, `sub`, `slli`, `srli`, `andi`, `ori` | Addition, subtraction, shifts, and bitwise AND and OR. Names ending in `i` take an immediate. |
| Comparison | `sltu`, `sltiu` | The first compares two registers, the second a register and an immediate. They write 1 if the first operand is smaller, 0 otherwise. |
| Memory reads | `ld`, `lw`, `lwu`, `lb`, `lbu` | Read 8, 4, 4, 1, and 1 bytes respectively from `offset(base)`. The `u` means no sign extension. |
| Memory writes | `sd`, `sw`, `sb` | Write 8, 4, and 1 bytes respectively to `offset(base)`. |
| Branches | `beq`, `bne`, `blt`, `bge`, `bltu`, `bgeu` | Compare operands, treating them as unsigned for names with `u`. We use `bgeu` in the zeroing loop at Station 1. |
| Jumps | `jal`, `jalr` | Jump and write the return address to `rd`. `call`, `ret`, and `j` are all these instructions in disguise. |
| Register access | `csrr`, `csrw`, `csrs`, `csrc`, `csrrw`, `csrrs` | Read and write control and status registers. Forms with an `i` suffix take an immediate as the source operand. More in article five. |
| Synchronization | `fence.i`, `sfence.vma` | Make newly written instructions and page tables take effect. More in article four. |
| System | `ecall`, `sret`, `wfi` | Request service at a higher privilege level, return from a trap, and wait for an interrupt. More in article six. |

That covers how to read the disassembly. There are a few things we haven't covered on the source side: the quoted `ax` in `.section`, numeric labels like `1b` and `2f`, and `.macro` and `.irp`. [Next, we'll devote an article to reading a .S file from top to bottom](./04-asm-file.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="RISC-V International" title="RV64I Base Integer Instruction Set: Instruction Encoding" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/rv64.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="C Extension for Compressed Instructions: Compressed Instruction Formats" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/c-st-ext.html" />
  <ReferenceItem :id="3" author="RISC-V Assembly Programmer’s Manual contributors" title="RISC-V Assembly Programmer’s Manual: Pseudo-Instructions" url="https://github.com/riscv-non-isa/riscv-asm-manual/blob/c9cf23dbf1e543cefc8e155239dc6bebb8876e08/src/asm-manual.adoc" />
</ReferenceCard>
