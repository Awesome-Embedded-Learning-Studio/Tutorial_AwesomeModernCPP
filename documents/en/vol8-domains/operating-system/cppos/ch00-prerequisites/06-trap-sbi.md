---
title: "What the Processor Does for Us When We Execute ecall"
description: "Traps come in two kinds, exceptions and interrupts, distinguished by the top bit of scause. We see which registers the hardware fills in on a trap, what sret restores, how the SBI uses a7, a6, and a0, and which numbers identify legacy extensions. Then we stop the Station 13 kernel in GDB to see a7 set to 1 for putchar and 8 for shutdown, a user ecall report 8, and a timer interrupt report 0x8000000000000005."
chapter: 0
order: 6
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch00-prerequisites/06-trap-sbi.md
  source_hash: 8250f7d81aaf1de1b1a60ed7da2b4a1b17f1f6a21b3655c02aef10135bd1f92a
  translated_at: '2026-12-29T06:09:18+00:00'
  engine: anthropic
  token_count: 2521
---

# What the Processor Does for Us When We Execute ecall

In the table in the previous article, the “Who writes it” column says “Hardware” for `sepc`, `scause`, and `stval`. We never assign to them in our code, yet from Station 4 on, they have values every time. The processor fills them in at the instant of a trap. Let's see what a trap is, which steps the hardware takes for us, and how we ask the firmware for help ourselves through the SBI.

## A Trap Is the Processor's Emergency Brake

Suppose the processor is running a program and something happens that needs a higher privilege level to step in. It stops the current program, records its state, and jumps to a handler. We call this a trap. That's what we mean by “trap” when we use the term at Station 4.

There are two kinds of traps. One comes from the current instruction, say, executing an instruction we don't have permission to use, accessing an address we shouldn't, or deliberately executing `ecall` to request a service. That's an exception. It's synchronous: run the same program a hundred times and it'll happen a hundred times in the same spot. The other comes from outside, say, a timer expiring or input arriving from the keyboard. That's an interrupt. When it arrives has nothing to do with which instruction we're executing. <RefLink :id="1" preview="The top bit of scause distinguishes interrupts from exceptions. The remaining bits give the number." />

`scause` records both the kind of trap and its specific cause. A 1 in the top bit means an interrupt, with the number in the remaining bits. A 0 means an exception, again with the number in the remaining bits. Our kernel encounters just a handful of numbers. Here they are.

| `scause` value | Kind | When it occurs |
| --- | --- | --- |
| 8 | Exception | A user program executes `ecall`, as in the system calls at Station 6 |
| 9 | Exception | Supervisor mode executes `ecall` to ask the firmware for help |
| 2 | Exception | Illegal instruction, as in the `mstatus` experiment in the previous article |
| 5 | Exception | Load access fault, as when reading a null address at Station 13 |
| 13 | Exception | Load page fault, when the page is missing from the page table |
| 15 | Exception | Store page fault |
| `0x8000000000000005` | Interrupt | Supervisor timer interrupt, which we use to switch processes at Station 9 |

As we discuss at Station 9, checking for a 5 in the low bits isn't enough. There's an exception 5 too, so we have to check the top bit as well. <RefLink :id="1" preview="The exception and interrupt code tables for scause." />

## What the Hardware Does for Us

Suppose a user program is running and executes `ecall`. The processor takes the trap in Supervisor mode. Before we get control, the processor has already done the following without us writing a single line of code. <RefLink :id="1" preview="How sepc, scause, stval, and the SPP, SPIE, and SIE bits of sstatus change on a trap, and what sret restores." />

The current `pc` goes into `sepc`. The cause goes into `scause`, which is 8 for an `ecall` from a user program. Extra information goes into `stval`. An `ecall` has none, so it gets 0. Three bits change in `sstatus`. `SPP` records the privilege level before the trap, 0 for User mode and 1 for Supervisor mode. `SPIE` saves the previous `SIE`, then `SIE` is cleared to 0 so we don't take Supervisor interrupts for now while handling the trap. Finally, `pc` jumps to the address in `stvec`. At Station 4 we put `from_user` there.

The lowest two bits of `stvec` hold the mode. The address we write is already 4-byte aligned, so the low two bits are 0. That's direct mode: all traps jump to the base address. Set the low two bits to 1 and interrupts go to the base address plus four times the interrupt number. That's vectored mode, which we won't need. <RefLink :id="1" preview="Direct and vectored modes of stvec." />

When we're done handling the trap, we use `sret` to get back. It does a few things for us too. It takes `pc` from `sepc`, restores the privilege level from `SPP`, and gets `SIE` back from `SPIE`. The first time we enter User mode at Station 4, we put an entry address into `sepc` ourselves, clear `SPP` to 0, and execute `sret`. Off the processor goes into User mode, just as we asked.

::: warning
When a user program traps on `ecall`, `sepc` holds the address of `ecall` itself, not the next instruction. If the kernel simply executes `sret` after handling the system call, the user program will execute the very same `ecall` again. At Station 6 we'll add 4 to `sepc` before returning. But when a timer interrupt comes in, `sepc` points to the interrupted instruction. We need to resume right there, so we can't add even one byte. We'll revisit the distinction at Station 9.
:::

## Asking the Firmware for Help: The SBI

We're in Supervisor mode and the firmware is in Machine mode. We can't shut the machine down or print a character to the serial port ourselves. We have to ask the firmware to do it. We make the request by executing `ecall`, the very exception 9 we saw in the previous section. It isn't delegated to Supervisor mode, so the firmware takes it in Machine mode, checks the registers according to an agreed convention, does the work, and returns with `mret`.

That convention is the SBI, the Supervisor Binary Interface. <RefLink :id="2" preview="SBI binary encoding: a7 holds the extension ID, a6 the function ID, and a0 through a5 the arguments. On return a0 carries the error code and a1 the result." /> We put the number for the service we want in `a7`. The specification calls this the extension ID. If an extension offers several functions, the function ID goes in `a6`. Arguments go in `a0` through `a5`. When the firmware returns, `a0` holds the error code, 0 for success or a negative number for one of the various failures, and `a1` holds the result.

The services we use at Station 1 all belong to the oldest group, called legacy extensions. Their IDs are all below 16, and we don't need to fill in `a6`. <RefLink :id="3" preview="The SBI legacy extension ID table: 0x01 for console putchar, 0x02 for getchar, and 0x08 for shutdown." />

| Extension ID in `a7` | What it does | What to pass in `a0` |
| --- | --- | --- |
| 1 | Writes a character to the debug console | The character code |
| 2 | Reads a character from the debug console | Nothing. The character comes back in `a0`, or -1 if none is available. |
| 8 | Shuts down the machine | Nothing. This call never returns. |

Earlier in the list than shutdown, there used to be number 0 for setting the timer. That's moved to the TIME extension, ID `0x54494d45`. Decode those bytes as ASCII and you get the four letters TIME. It has just one function. Put 0 in `a6` and the time of the next timer interrupt in `a0`. At Station 9 we call it every time we switch processes. <RefLink :id="4" preview="The TIME extension has ID 0x54494D45. Function 0 is Set Timer." /> Our machine's banner lists `sstc`, which means the processor has its own `stimecmp` register and can set a timer without going through the firmware. The reference project still goes through the SBI for compatibility. More on that at Station 9.

Our own function for calling the firmware is just four lines long, in `kernel/device/rv64/cpu.S`. Here's its disassembly.

```text
0000000080201da2 <EnvironmentCall>:
80201da2: 88b6         	mv	a7, a3
80201da4: 4801         	li	a6, 0x0
80201da6: 00000073     	ecall
80201daa: 8082         	ret
```

The C++ caller follows our own convention. The first three arguments go in `a0` through `a2`, and the fourth goes in `a3`. On entry we move `a3` into `a7`. That's the extension ID. Then we clear `a6` to 0 and finally execute `ecall`. So if you stop at the first instruction of `EnvironmentCall` in GDB, `a7` still holds an old value. Step past `mv` before you check it.

## Watching Three SBI Calls in GDB

We'll use `reference13` again. Run `cmake --build build --target debug` in the first window and connect with GDB in the second. This time we set a breakpoint on `EnvironmentCall` with a condition: stop only when `a3` equals 1, in other words, only when we're printing a character.

```text
target remote 127.0.0.1:1234
break EnvironmentCall if $a3 == 1
continue
stepi 2
info registers a7 a6 a0
p/c $a0
```

```text
a7             0x1	1
a6             0x0	0
a0             0x63	99
$1 = 99 'c'
```

`stepi 2` takes us past `mv` and `li` and stops on `ecall`. `a7` is 1, write a character. `a6` is 0, which the legacy extension ignores. `a0` is `0x63`. Print it as a character and you get a lowercase `c`, the first character the kernel prints after boot. Change the breakpoint condition to `$a3 == 8` and `continue` all the way to shutdown. When we stop on `ecall`, `a7` is 8 and `a0` is 0, just as in the table.

Remove the condition and stop on the first `EnvironmentCall` after boot, and you'll see a different extension ID.

```text
a7             0x54494d45	1414090053
a6             0x0	0
a0             0x5fbb6	392118
```

`a7` holds the ASCII codes for the four letters TIME. The `0x5fbb6` in `a0` is the deadline the kernel calculated: the value read by `rdtime` plus the number of ticks in ten milliseconds. The kernel makes this call before the first process switch, using the TIME extension rather than legacy number 0.

Take one more step with `stepi`. The processor makes a round trip through the firmware and stops at `ret`. While we're here, let's read two Machine registers. GDB can see them over the debug interface.

```text
stepi
info registers pc a0 mepc mcause
```

```text
pc             0x80201daa	0x80201daa <EnvironmentCall+8>
a0             0x0	0
mepc           0x80201daa	2149588394
mcause         0x9	9
```

`a0` is 0, so writing the character succeeded. `mcause` is 9, an `ecall` from Supervisor mode. This trap went to Machine mode, so it was recorded in `mepc` and `mcause`. The Supervisor registers `sepc` and `scause` haven't budged. `mepc` already holds the address of the `ret` after `ecall`. The firmware added 4 before returning so we wouldn't make the same request again.

## What an ecall from a User Program Looks Like

Let's move the breakpoint. Traps from user programs all come in through `from_user`. We'll stop there and look at the registers the hardware filled in, then at the request the user program itself left in the registers.

```text
delete
break from_user
continue
info registers sepc scause a7 a0 a1 a2
continue
info registers sepc scause a7 a0 a1 a2
```

```text
sepc           0x10092	65682
scause         0x8	8
a7             0x4	4
a0             0x1013b	65851
a1             0x10120	65824
a2             0x0	0
```

```text
sepc           0x10092	65682
scause         0x8	8
a7             0x5	5
a0             0x2	2
a1             0x0	0
a2             0x0	0
```

Both times we get number 8, a user program executing `ecall`. `sepc` is a little above `0x10000`, right where the user program's code is mapped. We didn't print `sstatus`, but at this point bit 8, `SPP`, is 0 and bit 5, `SPIE`, is 1, just as we described in the previous section.

User programs pass a number in `a7` too, but it's one of our kernel's own system call numbers rather than an SBI extension ID. The table is in `kernel/abi/syscall.hpp`. The first time, `a7` is 4, `kSpawn`, and `a0` and `a1` are the addresses of the program name and arguments. That's `init` starting another process. The second time `a7` is 5, `kWait`, and `a0` is 2. It's waiting for process 2. At Station 4 we'll save `a7` in the `call` slot in the context, and at Station 6 the kernel will use it to dispatch system calls.

## Let's Get a Timer Interrupt

A timer interrupt looks quite different. In a third terminal window, type `busy` into the virtual machine to start a program that loops forever. The kernel has to switch processes every ten milliseconds. Keep the breakpoint on `from_user` in GDB and `continue` a few more times. Once `busy` gets going, you'll see `scause` change. We shortened `printf` to a single line, recorded sixty stops in a row, and picked out the timer interrupts.

```text
sepc=0x1009e scause=0x8000000000000005 stval=0x0 sstatus=0x200000020 sip=0x20
sepc=0x1009e scause=0x8000000000000005 stval=0x0 sstatus=0x200000020 sip=0x20
```

The top bit of `scause` is 1, and the 5 in the low bits means the Supervisor timer. Together they give us `0x8000000000000005`. `sip` is `0x20`, with bit 5 set: a timer interrupt is pending. `sstatus` is `0x200000020`. Bit 5, `SPIE`, is 1 and bit 8, `SPP`, is 0. We came from User mode and can take interrupts again when we return. `sepc` is `0x1009e`, the address of an instruction in the loop in `busy`. At Station 9 we'll work out that it's the very `sw` that writes a value to the stack.

## Letting QEMU Keep a Log for Us

Finally, close GDB and let QEMU record every trap itself. `-d int` is a QEMU debugging option and `-D` takes the log file name. We'll let the kernel sit at the prompt for four seconds without typing anything.

```bash
cd ~/cppos-lab/reference13
timeout 4 qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -kernel build/kernel.elf -d int -D traps.log < /dev/null
grep -oE "cause:[0-9a-f]+" traps.log | sort | uniq -c | sort -rn
```

```text
    777 cause:0000000000000009
     18 cause:0000000000000002
      4 cause:0000000000000008
      1 cause:0000000000000003
```

Eight hundred traps in four seconds. Number 9 came up 777 times, all requests we made of the firmware. Printing one character takes one call, and asking whether the keyboard has a character for us takes another. That's how the shell at Station 12 polls over and over. Number 8 came up 4 times, the first few system calls as the `init` process started up. There were also 18 illegal instructions and 1 breakpoint, all with `epc` in the firmware region starting with `0x8000`. Our guess is that OpenSBI deliberately executes a few instructions at boot to probe for processor extensions, relying on illegal instruction traps to tell it what's supported.

Look at that. Even with a `cppos>` prompt sitting there doing nothing, there are hundreds of traps a second underneath. Traps don't just happen when something goes wrong. They're an everyday part of this system. That brings us to the end of Station 0. We've got the registers, instructions, privilege levels, and traps we'll need for the next thirteen stations. Time to write some code. [Station 1 starts in an empty directory](../ch01-boot/index.md), where we'll begin by compiling an addition function.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA: sstatus, stvec, sepc, scause, stval and Trap Return" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="RISC-V SBI Specification: Chapter 3 Binary Encoding" url="https://docs.riscv.org/reference/sbi/v3.0/binary-encoding.html" />
  <ReferenceItem :id="3" author="RISC-V International" title="RISC-V SBI Specification: Chapter 5 Legacy Extensions" url="https://docs.riscv.org/reference/sbi/v3.0/ext-legacy.html" />
  <ReferenceItem :id="4" author="RISC-V International" title="RISC-V SBI Specification: Chapter 6 Timer Extension (EID #0x54494D45 TIME)" url="https://docs.riscv.org/reference/sbi/v3.0/ext-time.html" />
</ReferenceCard>
