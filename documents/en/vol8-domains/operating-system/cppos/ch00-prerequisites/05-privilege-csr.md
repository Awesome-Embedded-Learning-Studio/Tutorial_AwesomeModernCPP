---
title: "Three Privilege Levels: Who Can Access Which Registers"
description: "RISC-V has three privilege levels: OpenSBI lives in Machine mode, our kernel in Supervisor mode, and user programs in User mode. We see what CSRs are and how their addresses fit into instructions, tabulate the Supervisor registers our kernel uses along with their addresses, decode medeleg and mideleg from the banner, and deliberately read mstatus in Supervisor mode to see how the processor reacts."
chapter: 0
order: 5
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch00-prerequisites/05-privilege-csr.md
  source_hash: 37191c60c2bd58d0c2dfc0ef5e0dfdfaedc5e72ed641dfa4b34f36aafce2b925
  translated_at: '2026-12-29T06:09:18+00:00'
  engine: anthropic
  token_count: 2201
---

# Three Privilege Levels: Who Can Access Which Registers

When we boot at Station 1, OpenSBI prints `Domain0 Next Mode : S-mode`. We explain there that the firmware is getting ready to run the kernel in Supervisor mode. But what can Machine mode do that Supervisor mode can't? And what can Supervisor mode do that user programs can't? One very concrete difference is the set of registers each level can access. Let's go through the three levels and put their registers in a table.

## Who Lives on Each of the Three Floors

RISC-V has three privilege levels. From highest to lowest, they're Machine mode, Supervisor mode, and User mode, written M, S, and U in the specification. <RefLink :id="1" preview="The three privilege levels in the RISC-V privileged architecture: M, S, and U." /> Think of the level as determining what the code running right now is allowed to do. Some instructions can run only at a higher level. If lower-privilege code tries to execute one, the processor refuses, raises an exception, and hands control to higher-privilege code to handle it.

Here's who lives on each of the three floors on our virtual machine.

| Level | Who lives here | Registers they can access |
| --- | --- | --- |
| Machine mode (M) | OpenSBI firmware | All of them, including M-mode registers such as `mstatus`, `mepc`, and `medeleg` |
| Supervisor mode (S) | Our cppos kernel | Supervisor registers such as `sstatus`, `satp`, and `sepc`, but no M-mode registers |
| User mode (U) | User programs such as `hello` and `shell` | Almost none. Even trying to read or write a CSR counts as an illegal instruction. |

At Station 1, `csrw sie, zero` disables interrupts in Supervisor mode. At Station 4, `sret` takes us from Supervisor mode back to User mode. At Station 9, `csrs sie, a0` enables timer interrupts in Supervisor mode. Our kernel spends its entire life in Supervisor mode and can't touch a single M-mode register. That's not OpenSBI being stingy. The processor hardware won't allow it. We'll try it ourselves at the end of this article.

## CSRs Aren't in Memory

Registers like `status` and `satp` are called control and status registers, or CSRs. They don't live at some address in memory. The processor gives them a separate set of 12-bit numbers, distinct from memory addresses. We use dedicated instructions to access them: `csrr` reads, `csrw` writes, `csrs` sets selected bits to 1, and `csrc` clears selected bits to 0. The letter after `csr` names the operation: `r` for read, `w` for write, `s` for set, `c` for clear. <RefLink :id="2" preview="The six CSR instructions defined by the Zicsr extension." />

Two more instructions do two things at once. `csrrw` reads the old value while writing a new one, and `csrrs` reads the old value while setting selected bits to 1. The first line of our trap entry code at Station 4 is `csrrw t6, sscratch, t6`. One instruction swaps the context pointer into `t6` without losing a single byte of the user's `t6`.

Add an `i` to the end of an instruction, as in `csrci sstatus, SSTATUS_SIE` at Station 1, and the source operand comes straight from the instruction rather than a register. It's just 5 bits wide.

The CSR number is encoded right in the instruction. Let's run two lines from Station 1 through `llvm-mc` as we learned in the third article.

```bash
echo "0x73 0x10 0x40 0x10" | llvm-mc -disassemble -triple=riscv64
echo "0x73 0x00 0x20 0x10" | llvm-mc -disassemble -triple=riscv64
```

```text
	csrw	sie, zero
	sret
```

The machine code for the first instruction is `10401073`. The `104` in there is the number for `sie`. Look back at the disassembly of `RunUser` in the fourth article. The machine code for `csrw stvec, t0` is `10529073`, for `csrw sscratch, a0` it's `14051073`, for `csrw sepc, t0` it's `14129073`, and for `csrw satp, a1` it's `18059073`. The number of the target register is tucked into the upper 20 bits of each instruction. That's how the disassembler knows to print names like `stvec` and `sscratch`.

## The Registers Our Kernel Uses in One Table

There are plenty of Supervisor registers, but our kernel uses just the ones below. We've included their numbers so you can look them up when you see the machine code in a disassembly.

| Register | Number | Who writes it | What we use it for |
| --- | --- | --- | --- |
| `sstatus` | `0x100` | Both us and the hardware | Overall Supervisor status. `SIE` controls whether Supervisor mode accepts interrupts, `SPP` records the privilege level before the trap, and `SPIE` saves the previous `SIE`. |
| `sie` | `0x104` | We do | Individual interrupt enables. Bit 5, `STIE`, controls timer interrupts. |
| `sip` | `0x144` | Hardware writes, we only read | Pending interrupts. A 1 in bit 5, `STIP`, means a timer interrupt is waiting. |
| `stvec` | `0x105` | We do | Address of the trap entry point. On a trap, `pc` jumps here. |
| `sepc` | `0x141` | Hardware | The `pc` at the instant of the trap. `sret` uses it to get back. |
| `scause` | `0x142` | Hardware | The cause of the trap. The top bit distinguishes interrupts from exceptions. |
| `stval` | `0x143` | Hardware | Extra information: the faulting address for an access fault or the machine code for an illegal instruction. |
| `satp` | `0x180` | We do | Selects a page table. We spend all of Station 3 on it. |
| `sscratch` | `0x140` | We do | A scratchpad where we keep the context pointer. |

The Supervisor chapter of the privileged specification defines the bits of each register. <RefLink :id="3" preview="The Supervisor registers sstatus, sie, sip, stvec, sepc, scause, stval, satp, and sscratch." /> We'll cover individual bits as we need them. When we get to traps in the sixth article, we'll see how the three bits in `sstatus` work together with `sepc`, `scause`, and `stval`.

Machine mode has a matching set: `mstatus`, `mie`, `mip`, `mtvec`, `mepc`, `mcause`, and `mtval`. Change the first letter to `m` and the meanings correspond one for one to the Supervisor registers. We can't read or write any of them in Supervisor mode, so it's enough to recognize the names. GDB can take a peek for us, though.

## Looking at the Registers in GDB

In the second article we stopped at `_start`. Let's look at a few more things this time. As before, run `cmake --build build --target debug` in the first window. In the second, connect with GDB and stop at `_start` before reading the registers.

```text
target remote 127.0.0.1:1234
tbreak *_start
continue
info registers sstatus sie sip stvec sepc scause stval satp sscratch
info registers medeleg mideleg
```

```text
sstatus        0x8000000200006000	-9223372028264816640
sie            0x0	0
sip            0x20	32
stvec          0x80200000	2149580800
sepc           0x0	0
scause         0x0	0
stval          0x0	0
satp           0x0	0
sscratch       0x0	0
medeleg        0xf4b509	16037129
mideleg        0x1666	5734
```

Let's go line by line. `satp` is 0, so the processor isn't using a page table yet. We'll read that 0 again at the start of Station 3. `sip` is `0x20`, with bit 5 set. A timer interrupt is already pending, but `sie` is 0. Its individual enable is off, so it can't get through. `stvec` already holds `0x80200000`, the very address of our kernel entry point. The firmware left it there. The last two lines are the M-mode delegation registers. GDB uses the debug interface, which isn't subject to privilege restrictions. Our own code couldn't read those registers.

## What the Firmware Delegates to Us

Two registers control delegation: `medeleg` and `mideleg`. Machine mode can let Supervisor mode handle certain exceptions and interrupts directly, without going through the firmware first. `medeleg` handles exceptions, `mideleg` interrupts. Set a bit to 1 and the event with that number goes to Supervisor mode. <RefLink :id="4" preview="In the Machine exception delegation register medeleg and interrupt delegation register mideleg, bit i corresponds to exception or interrupt number i." />

Let's work through the bits of the two numbers we just read. `0x0f4b509` is for exceptions. We'll start with bits 8 and 9.

```bash
mask=0x0f4b509
echo $(( (mask >> 8) & 1 ))
echo $(( (mask >> 9) & 1 ))
echo $(( (mask >> 2) & 1 ))
echo $(( (mask >> 13) & 1 ))
echo $(( (mask >> 15) & 1 ))
```

```text
1
0
0
1
1
```

Bit 8 is 1. An `ecall` in User mode raises exception 8, which the firmware delegates to us. That's how the kernel at Station 4 can handle user requests in Supervisor mode. Bit 9 is 0. When Supervisor mode itself executes `ecall`, it raises exception 9. The firmware hasn't delegated this one, so OpenSBI handles our requests for help. Bit 2 is 0, so illegal instructions don't come to us either. We'll see that in a moment. Bits 13 and 15 are both 1. We get load and store page faults, which is how the kernel can catch a user program reading a null address at Station 13.

For interrupts we have `0x1666`. We'll look only at bit 5.

```bash
echo $(( (0x1666 >> 5) & 1 ))
```

```text
1
```

Timer interrupts go to Supervisor mode. At Station 9, all we have to do to receive them is turn on bit 5 of `sie`. If your firmware didn't print `MEDELEG` and `MIDELEG`, don't worry. Those two lines in GDB give you the answer.

## What Happens If We Read mstatus in Supervisor Mode

We've spent long enough saying we can't touch it. Let's give it a try. Copy `reference13` to the lab directory and leave the original alone.

```bash
cp -r ~/cppos-lab/reference13 ~/cppos-lab/lab/prereq-05
cd ~/cppos-lab/lab/prereq-05
sed -i 's/^_start:$/_start:\n    csrr t0, mstatus/' boot/boot.S
head -9 boot/boot.S
```

```asm
# By the time OpenSBI hands control to us here, the processor is already in Supervisor mode.
.section .text.boot,"ax"
.equ SSTATUS_SIE, 1 << 1
.equ WORD_BYTES, 8
.global _start
_start:
    csrr t0, mstatus
    csrw sie, zero
```

We've inserted `csrr t0, mstatus` as the very first instruction at the entry point and changed nothing else. Let's rebuild and boot. This time we won't use the `run` target. We've added `-d int -D traps.log` to get QEMU to log every trap to a file, and `timeout 5` to stop it after five seconds.

```bash
rm -rf build
cmake -S . -B build -G Ninja -DBUILD_TESTING=OFF
cmake --build build --target kernel
timeout 5 qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -kernel build/kernel.elf -d int -D traps.log | tail -3
```

```text
Boot HART MIDELEG           : 0x0000000000001666
Boot HART MEDELEG           : 0x0000000000f4b509
qemu-system-riscv64: terminating on signal 15 from pid ... (timeout)
```

The banner finishes printing, but there's no `cppos>` prompt. Not a single character. The firmware doesn't report an error either. The machine just sits there until `timeout` kills it. Let's see what QEMU recorded.

```bash
grep -c illegal_instruction traps.log
tail -2 traps.log
```

```text
1355034
riscv_cpu_do_interrupt: hart:0, async:0, cause:0000000000000002, epc:0x80200000, tval:0x00000000300022f3, desc=illegal_instruction
riscv_cpu_do_interrupt: hart:0, async:0, cause:0000000000000002, epc:0x80200000, tval:0x00000000300022f3, desc=illegal_instruction
```

In five seconds, 1.35 million identical traps. `cause` is 2: illegal instruction. `epc` is `0x80200000`. Our extra instruction starts at the very first byte of the entry point. `tval` is `0x300022f3`. Run `0xf3 0x22 0x00 0x30` through `llvm-mc` and you get exactly `csrr t0, mstatus`. The leading `300` is the number for `mstatus`.

```bash
echo "0xf3 0x22 0x00 0x30" | llvm-mc -disassemble -triple=riscv64
```

```text
	csrr	t0, mstatus
```

Here's what happened. The processor saw this instruction in Supervisor mode. Number `0x300` falls in the range reserved for Machine mode, so the processor refused to execute it and raised exception 2. We just worked out that bit 2 of `medeleg` is 0. Exception 2 isn't delegated to Supervisor mode, so the firmware took the trap. Once it was done, it handed control back to the address in `epc`, right back to our instruction. The processor read it again and raised the exception again. We haven't even touched the serial port yet. No wonder we can't print a thing.

::: warning
Please don't do this experiment in `reference13`. Once you're done, you can delete the entire `lab/prereq-05` directory. If you want to read Machine registers in a real kernel, the only way is to ask the firmware to do it for you. That's where the SBI in the sixth article comes in.
:::

Now we've met the registers at all three levels. But we never write directly to `scause` or `sepc` in our kernel. Who fills them in, and when? [Next, we'll talk about traps](./06-trap-sbi.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="RISC-V International" title="RISC-V Privileged Architecture: Introduction, Privilege Levels" url="https://docs.riscv.org/reference/isa/v20260120/priv/priv-intro.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="Zicsr Extension for Control and Status Register Instructions, Version 2.0" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/zicsr.html" />
  <ReferenceItem :id="3" author="RISC-V International" title="Supervisor-Level ISA: Supervisor CSRs" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="4" author="RISC-V International" title="Machine-Level ISA: Machine Trap Delegation Registers medeleg and mideleg" url="https://docs.riscv.org/reference/isa/v20260120/priv/machine.html" />
</ReferenceCard>
