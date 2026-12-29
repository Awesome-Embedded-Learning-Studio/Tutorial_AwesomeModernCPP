---
title: "How the Processor Gets from Supervisor Mode to User Mode"
description: "We check satp in the kernel from the last station and look at the firmware’s exception delegation to see what an ordinary function call can’t do."
chapter: 4
order: 1
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch04-user-trap/01-privilege.md
  source_hash: 3ece7097202644ecbf0927afb6f3d09e5433acec6cdc52c505e07b27cf39a62d
  translated_at: '2026-12-29T06:17:25+00:00'
  engine: anthropic
  token_count: 1855
---

# How the Processor Gets from Supervisor Mode to User Mode

[At the last station](../ch03-sv39/index.md), we wrote a string of characters to `0x10000`. Now we’d like to replace those characters with instructions. Since we already know the address, can we just convert that number to a function pointer in C++ and call it?

Take a look at `Space::read` in `kernel/memory/space.cpp`. Last time we clearly passed in `0x10000`, yet what we eventually handed to `CopyBytes` was a stretch of `page->words`. In between, we called `walk` to follow the page tables in `Space` and find the physical page holding the characters.

Switch from `first.read` to `second.read` and we might read a different character even if you pass exactly the same address. That’s what we mean when we say each user program can have its own address space. But if we put the address in a function pointer, where would the processor look for `first` or `second`?

## A look just before shutdown

Go back to your project in the Linux terminal on Ubuntu 24.04. The source in `mine` should match what we had at the end of Station 3. We’ll start a separate build directory, compile our C++23 kernel with the same Clang we chose in Station 1, then run it on the RV64 machine emulated by QEMU.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-04 -G Ninja -DBUILD_TESTING=ON
cmake --build build-04 --target check
tail -n 2 build-04/kernel.elf.serial.log
```

```text
Sv39 ok: private frames, read-only page protected
page tables released
```

If you see the earlier `free pages` message, check how far you got in `boot/kernel.cpp`. Last time we defined `Space first` and `Space second` in `KernelMain` and waited until we’d left the enclosing braces before checking the remaining page count.

We won’t change the source. Let’s debug the very kernel that just passed the checks. In the original window, type:

```bash
cmake --build build-04 --target debug
```

Open a second terminal window for the debugger. We’ve finished compiling, so we don’t need to set the header paths again here.

```bash
cd ~/cppos-lab/mine
gdb -q build-04/kernel.elf
```

We’ll put a temporary breakpoint at the start of `Space::string`. When the debugger stops, we haven’t read the first character yet and both trees are still very much alive.

```text
target remote 127.0.0.1:1234
tbreak Space::string
continue
info registers satp
continue
quit
```

We read `0` from `satp` here. This register is where supervisor mode selects the address translation scheme and specifies the root page table. Zero selects a mode called Bare. The processor isn’t using our page tables at all. <RefLink :id="1" preview="The MODE field in satp selects Bare or a paging scheme." />

How did we manage to read different things last time, then? Our own C++ functions were doing the page walks. Ask the processor to fetch an instruction at `0x10000` right now and it’ll go to physical address `0x10000`, which has nothing to do with the page we just found.

::: warning
If you get `Invalid register` here, type `info all-registers` in GDB to check which registers your version of QEMU exposes to the debugger. A missing register doesn’t mean its value is zero. If the program has already exited, start `debug` again and reconnect. To stop a running program early, press `Ctrl+C` in GDB. Then type `kill`, answer `y`, and exit with `quit`.
:::

## Whether call works once the processor has our page tables

We deliberately asked the question in two stages. Suppose we’ve already told the processor to translate addresses through the first tree. If the next thing we execute is an ordinary function call, how would the processor know the function being called is an application?

A program you write in the terminal can call your own functions and library functions alike. If every call could change the program’s privileges, couldn’t we do whatever we liked with the kernel just by finding the address of some code in it? RISC-V keeps separate track of the processor’s current privileges. An ordinary call can change the address of the next instruction and save a return address, but it doesn’t change the current privilege level.

Go back to the first terminal and look through the serial log from boot. When we ran OpenSBI 1.3, a zero byte slipped into the startup messages and `grep` told us only that a binary file contained a match. But we need to see the numbers the firmware printed! Add `-a` to `grep` to make it read the log as text.

```bash
cd ~/cppos-lab/mine
grep -aE 'Next Address|Next Mode|MEDELEG' build-04/kernel.elf.serial.log
```

When we switched to OpenSBI 1.8.1, we got the following lines:

```text
Domain0 Next Address        : 0x0000000080200000
Domain0 Next Mode           : S-mode
Boot HART MEDELEG           : 0x0000000000f4b509
```

Notice that the firmware even prints the address of the next piece of code and its execution mode on separate lines. At boot, OpenSBI sets up both in machine mode (M-mode), and our kernel begins running at `0x80200000` in supervisor mode (S-mode). All the programs we’ve experimented with so far were written inside the kernel, so naturally they had the same privileges as the kernel.

We want the next program to run in user mode (U-mode). Take `satp`, for example. We can write this register in the kernel, but a user program can’t replace the page table the kernel chose for it. Look again at the two identity mappings we set up for the kernel last time. Neither page table entry has `U` set. So even if the user program knows where the kernel is, it can’t use those entries to read or write kernel memory.

What if we `call` a code page marked `U` from supervisor mode? Even with the right page table selected, supervisor mode can’t execute instructions on user pages. If we clear `U` just to make the `call` work, we can run that code in supervisor mode, all right, but now it has the same privileges as the kernel. <RefLink :id="1" preview="User page permissions in Sv39 and the restrictions on fetching instructions in supervisor mode." />

## Returning to a user program that’s never run

Let’s work backward. Suppose the user program is already running and executes an instruction that asks the kernel for help. The processor has to pause the program and switch to the handler we specified. We call that transfer of control a trap. When the kernel finishes the job, we still have to give control back to the program. If we use a `ret` like a function return, it’ll just look for the return address in `ra`. How do we restore the privileges too?

On a trap into supervisor mode, the processor records the address where execution stopped in `sepc` and the previous mode in the `SPP` bit of `sstatus`. When we return with `sret`, the processor takes the address of the next instruction to execute from `sepc`. If `SPP` holds zero, we return to user mode. If it holds one, we return to supervisor mode. <RefLink :id="1" preview="What sstatus.SPP and sepc mean on a trap and on return." />

Now this is interesting. What if we put `0x10000` in `sepc` ourselves, clear `SPP` to zero, and execute `sret`? The processor doesn’t ask us to prove this user program has ever run before. We’ll have to arrange the initial stack and register contents separately, though. `sret` won’t even change `sp` for us.

How will the user program tell the kernel it’s done? We’ll have it execute `ecall`. If you remember that [we used the same instruction to request shutdown](../ch01-boot/05-shutdown.md), we need to figure out whether it’ll take us back into the firmware this time too.

## Who handles the same ecall instruction

Look again at the `MEDELEG` value the firmware printed. Firmware in machine mode can hand certain exceptions directly to supervisor mode to handle. We call that exception delegation. For example, to delegate exception number 8, the firmware sets bit 8 of this register to 1 (counting bits from 0). Try the calculation in your terminal with the number we just read. If you’re using different firmware, substitute your own value:

```bash
mask=0x0000000000f4b509
echo $(( (mask >> 8) & 1 ))
echo $(( (mask >> 9) & 1 ))
```

We got `1` and `0`, in that order. The privilege level at which we execute `ecall` determines the exception number. We then use that number to look up the bit in `MEDELEG`. For example, executing `ecall` in user mode raises exception 8. Bit 8 was 1 in the calculation you just did, so we can handle it in supervisor mode. When our kernel executes the very same instruction in supervisor mode, it raises exception 9 instead. Look at bit 9. It’s 0, so this one has to go to OpenSBI in machine mode. <RefLink :id="2" preview="Environment calls from different modes have distinct exception numbers and can be delegated separately." />

What if the firmware cleared bit 8 too? We haven’t changed a line of the user program, so it still raises exception 8, of course. But this time the processor goes straight into machine mode. From determining the exception number to selecting the handling mode based on the delegation bit, the processor never needs to look at the service number we supplied.

If your firmware didn’t print `MEDELEG`, we’ll wait until the user program traps into supervisor mode and see whether `scause` is 8. We’re reading the exception number here. Don’t extract bit 8 of `scause`! If you calculated that bit 8 of the firmware’s `MEDELEG` is zero, we suggest checking QEMU’s `-bios` option and going back to the OpenSBI configuration we used earlier. Our kernel runs in supervisor mode and can’t directly modify a machine-mode delegation register.

Previously we used `write` to put a string of characters in a user page. This time we want to put two instructions there as soon as `map` creates the mapping. Where will C++ get the bytes for them? Keep `build-04` and let’s [ask the assembler to work them out](./02-probe.md).

<ReferenceCard title="References">
<ReferenceItem :id="1" author="RISC-V International" title="Supervisor-Level ISA: sstatus, sepc, satp and Sv39" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Machine-Level ISA: Machine Trap Delegation and Environment Call" url="https://docs.riscv.org/reference/isa/v20260120/priv/machine.html" />
</ReferenceCard>
