---
title: "How the Kernel Saves the 42 in a0 After ecall"
description: "We add assembly to from_user to save the user registers and restore the kernel’s call state, then compare an instruction page fault with a normal environment call."
chapter: 4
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
  source: documents/vol8-domains/operating-system/cppos/ch04-user-trap/06-ecall.md
  source_hash: 89185c20cfa3fa663e7b7d7053f56fc874a2c2ad09d3ba7c05136dbc73e7487c
  translated_at: '2026-12-29T06:23:00+00:00'
  engine: anthropic
  token_count: 2424
---

# How the Kernel Saves the 42 in a0 After ecall

[Last time we stopped at from_user](./05-sret.md). At that moment `a0` still held the `42` the user program had written. Unfortunately we got just one instruction farther before we overwrote it ourselves with `li a0, '!'`.

If you replace the code that prints the exclamation mark with `ret`, will that take us back to `KernelMain`? The processor is back in supervisor mode, all right, but `ret` looks at the user’s `ra`. And the `ra` we prepared for the user was zero! What we want is the return address we left on the kernel stack when we called `RunUser`.

## Who remembers where the kernel stack is

Open the file we’ve been editing for the last few articles in your terminal. We’ll insert code only between `from_user:` and `supervisor_fault:`. Keep the `sret` at the end of `RunUser` above and the lines that print the exclamation mark below.

```bash
cd ~/cppos-lab/mine
```

Insert the following assembly directly under `from_user:`. Don’t leave the editor just yet when you finish. We still have another snippet to add.

```asm
    csrrw t6, sscratch, t6
    beqz t6, supervisor_fault
    user_registers sd
    csrr t0, sstatus
    andi t0, t0, SSTATUS_SPP
    bnez t0, supervisor_fault
    csrrw t0, sscratch, zero
    sd t0, CTX_T6(t6)
    csrr t0, sepc
    sd t0, CTX_PC(t6)
```

Our problem this time is exactly the reverse of the one we had when loading the registers. To save the user’s registers in `Context`, we need a register to hold its address. But if you just pick any register to use, won’t you lose its original value?

Look at the first instruction, `csrrw`. In the middle is `sscratch`, where we left the pointer before entering user mode. The `t6` on the left receives its old value, and the `t6` on the right supplies its own original value in exchange. Because we use the same `t6` for both the read and the write, a single instruction swaps the contents of the two locations. Now we have the pointer, and we still have the user’s `t6`. <RefLink :id="1" preview="CSRRW reads the original CSR value and writes the source register’s value to the CSR." />

Next we check whether the pointer we got back is zero. If it is, we jump to `supervisor_fault` to avoid writing to address zero. Normally `user_registers sd` will save `x1` through `x30` in our context. Remember `ld a0, 80(t6)` from last time? This time the macro expands to `sd a0, 80(t6)`. Once that executes, we can find the user’s `42` in `context.args.first`.

Why do we wait until now to look at `sstatus`? Because reading it takes `t0`, and now we’ve saved the user’s `t0`. On the trap into supervisor mode, the processor recorded the previous mode in `SPP`. If you read a one from `SPP`, we were already in supervisor mode when things went wrong. We can’t go on handling the kernel’s own exception as a request from the user program. This is where the exclamation mark we kept last time comes in handy.

We use `csrrw` once more. This time we write the value of `zero`, so while reading out the user’s `t6` we also clear `sscratch` to zero. If the kernel traps into supervisor mode again after that, it shouldn’t keep using the previous user’s pointer. Look at the `sd` right afterward. We’ve finally filled in the slot at offset `31 × 8`, then we write `sepc` to `context.pc` too.

::: warning
We’ve written this entry point for just one trap from user mode. We’ve already written to `Context` before we check `SPP`. Between the swap and the point where we clear it, `sscratch` may still hold an arbitrary value from the user program. If another exception occurs while we’re saving state, we can’t count on `beqz` to catch every bad pointer. We haven’t written code to handle nested traps yet, so please don’t insert memory accesses or function calls that could fault in the middle of this sequence.
:::

## Choosing between ret and sret this time

Keep writing right after the `sd t0, CTX_PC(t6)` we just added. After the final `.balign 4` below, the next line should be the existing `supervisor_fault:`. Now we can save and exit the editor.

```asm
    csrw satp, zero
    sfence.vma
    ld sp, 0(t6)
    kernel_registers ld
    addi sp, sp, KERNEL_FRAME
    csrr a0, scause
    csrr a1, stval
    ret

.balign 4
```

Take another look at the inner pair of braces in `boot/kernel.cpp`. Once `RunUser` returns, we print the result, then as we leave the braces `space` will return the entire tree to the pool. If the processor is still using that tree for address translation when the pool zeros the old page table pages for reuse, we could lose even the kernel’s own mappings. So before leaving the assembly we write zero back to `satp` to restore the original Bare mode, then use `sfence.vma` to clear stale translations cached on this core.

With paging off, how can we still use the address in `t6`? Because `context` is a local object in `KernelMain`, sitting on our kernel stack, and we were using an identity mapping for it. Try substituting the user virtual address `0x10000` and that won’t work.

Notice `ld sp, 0(t6)`. Only here do we switch back to the kernel stack, retrieving the start of the stack frame that holds the kernel registers. Then we read `ra` back from `0(sp)` and restore the remaining registers from the slots that follow. Once we’ve added back 128 bytes, the stack pointer is back where it was on entry to `RunUser`.

We’re already in supervisor mode at this point, and we want to go back to just after the original call to `RunUser`, so an ordinary `ret` is enough. If you wrote `sret` again, the processor would look at `sepc` and `SPP`. Right now `sepc` still points to the user’s `ecall`, and we’ve even turned off address translation!

Look again at the two lines above `ret`. `scause` holds the trap cause and `stval` can supply additional information about the exception. We load them into `a0` and `a1` according to the calling convention we discussed earlier. On the C++ side, they arrive as `cause` and `value` in `Trap`. This time the number `a0` carries back should be 8. <RefLink :id="2" preview="What scause, stval, sepc, and SPP mean on a trap into supervisor mode." />

## Finding 42 twice with the debugger

Recompile and start QEMU in the first window. In the second, look up the line number of `ret`. Adding `-w` to `grep` keeps it from matching `sret` too.

```bash
cd ~/cppos-lab/mine
cmake --build build-04 --target debug
```

```bash
cd ~/cppos-lab/mine
grep -n -w ret kernel/device/rv64/trap.S
gdb -q build-04/kernel.elf
```

In GDB, save the values of `a0` and `ra` at the call. We’ll stop right on the first instruction of `from_user` so we can see the registers before `csrrw` executes.

```text
target remote 127.0.0.1:1234
tbreak *RunUser
continue
set $ctx = $a0
set $back = $ra
info registers sp
thbreak *from_user
continue
info registers sp a0 scause stval sepc sscratch t6 satp
si
info registers t6 sscratch
```

Here are the register values we saw just as we entered `from_user`:

```text
sp             0x800000    0x800000
a0             0x2a        42
scause         0x8         8
stval          0x0         0
sepc           0x10004     65540
sscratch       0x80510ef0  2152795888
t6             0x0         0
satp           0x8000000000080400  -9223372036854250496
```

We stepped through just one swap instruction, and `t6` became `0x80510ef0` while `sscratch` became zero. That’s because the user’s `t6` happened to be zero. We’re still several instructions away from deliberately clearing the scratch register ourselves. Look again at `sp` and `satp`. When the trap happened, the processor didn’t automatically switch back to the kernel stack or the original address translation mode.

Below, replace `65` with the line number you found for `ret` earlier. Let’s find `42` again before returning.

```text
tbreak kernel/device/rv64/trap.S:65
continue
x/i $pc
info registers sp ra a0 a1 satp sscratch
x/gx $ctx+80
x/gx $ctx+256
si
p $pc == $back
continue
quit
```

```text
sp             0x80510ee0  0x80510ee0
ra             0x8020059c  0x8020059c <KernelMain()+152>
a0             0x8         8
a1             0x0         0
satp           0x0         0
sscratch       0x0         0
0x80510f40:    0x000000000000002a
0x80510ff0:    0x0000000000010004
```

This time we found `0x2a` at offset 80. Now look at offset 256. We started out by putting `0x10000` there. Now it’s `0x10004`, the address where we executed `ecall`. If we loaded the saved values back unchanged, we’d execute the very same `ecall` again the next time we entered user mode. <RefLink :id="3" preview="ECALL writes the address of the instruction that raised the exception to the corresponding exception program counter." />

Remember the `73 00 00 00` we read out of `probe.S`? To let the user program resume after `ecall` in the future, we’ll have to advance the saved `pc` by four bytes. This program has only two instructions, so we stop here instead of letting it execute the zeros that follow. Don’t add four for every exception. After handling a page fault, we often have to retry the instruction that faulted.

After we single-stepped over `ret`, `p $pc == $back` gave us `true`. Only now are we back at the instruction after the original C++ call. When we continue, these two lines appear in the first window:

```text
U-mode ecall: 42
back in supervisor mode
```

You might think that second line came a little late. We were already back in supervisor mode when we entered `from_user`. But we wait until we’ve left the inner braces and checked that the pool is back to 256 free pages before we reach the `Print` for the second line. Printing each character takes an `ecall` in supervisor mode, so this time OpenSBI handles it in machine mode. We don’t go back through our `from_user` again.

## Trying an address with no instructions at all

If you’d like another experiment, we’ll leave the source files alone and change just `sepc` in the debugger. Restart `debug` and GDB, then [follow last time’s steps](./05-sret.md) to find the address of `sret` in the new image and stop on it. The original entry point was `0x10000`. This time we’ll ask the processor to start executing at the beginning of the very next page.

```text
set $sepc = 0x11000
thbreak *from_user
continue
info registers a0 scause stval sepc
continue
quit
```

Here are the values we read in QEMU:

```text
a0             0x0      0
scause         0xc      12
stval          0x11000  69632
sepc           0x11000  69632
```

We still entered the same `from_user`, but this time even the `li` that sets `a0` never got a chance to execute. `scause` reports an instruction page fault. Here `stval` also gives us the virtual address that faulted. A different implementation might not provide as much information. When you continue, the serial console reports `panic: user ecall`. So all that message tells us is that the cause and the value didn’t both meet our requirements. Did we never get to `ecall` at all, or did the program supply a different number? Go back to the breakpoint we just used to find out.

::: warning
We changed `sepc` for just this run. Restarting QEMU puts it back. If you still see only `!` after restarting, check whether the temporary jump is still there after `fence.i` and whether both snippets we just added are in place between `from_user:` and `supervisor_fault:`. If you see `panic: leaked tree`, make sure the free page count check is outside the inner braces. Don’t expect the pool to have reclaimed those pages while `space` is still alive.
:::

Below are the stops from our two debugging runs. Select “Normal entry 0x10000” and use the buttons below to visit the breakpoints one at a time. When you reach `from_user`, look at what’s in `a0`. Now switch to “Unmapped 0x11000” and go to the same point again. We can tell from `scause` why we skipped two user-mode breakpoints this time. Each step here takes you to the next breakpoint. Several instructions may execute in between.

<CpposTrapWalk />

## Giving the tests the new serial output

Now we can change the boot test. Type `cd ~/cppos-lab/mine` in the terminal and open `test/boot.cmake`. Replace just `set(expected ... )` at the beginning of the file. Leave the code below that runs QEMU and looks for the strings in order untouched.

```cmake
set(expected
    "U-mode ecall: 42"
    "back in supervisor mode")
```

If you’d like to check against the reference project you downloaded at Station 2, you can compare the files we changed this time one by one. A few differences in comments and blank lines you wrote by hand are fine. Pay particular attention to the order in which the assembly saves and restores registers.

```bash
cd ~/cppos-lab/mine
ref=~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch04-user-trap
diff -u "$ref/test/boot.cmake" test/boot.cmake
diff -u "$ref/kernel/device/rv64/trap.S" kernel/device/rv64/trap.S
cmake -S . -B build-04 -G Ninja -DBUILD_TESTING=ON
cmake --build build-04 --target check
tail -n 2 build-04/kernel.elf.serial.log
tail -n 2 build-04/kernel_ubsan.elf.serial.log
```

On our machine `host.pages` and `host.space` still ran on Linux, while `rv64.kernel` and `rv64.kernel_ubsan` each started the emulator once. At the end we saw `100% tests passed out of 4`. Both logs ended with the two lines we just saw. If all you see are the two Linux tests, check that `test/CMakeLists.txt` has both calls to `cppos_add_boot_test`. Add any missing calls and configure the build directory again.

Our user program is still just eight bytes long, and we’ve had to tuck it away in the kernel’s read-only data. Suppose we want to add another function and a few variables with initial values. What should go between `kProbe` and `probe_end` this time? At the next station we’ll [link the user program into an ELF file of its own](../ch05-elf/index.md) and let the kernel find the entry point and the contents to load in the file itself.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="RISC-V International" title="Zicsr Extension for Control and Status Register Instructions" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/zicsr.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA: Supervisor Trap Registers" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
<ReferenceItem :id="3" author="RISC-V International" title="Machine-Level ISA: Environment Call and Breakpoint" url="https://docs.riscv.org/reference/isa/v20260120/priv/machine.html" />
</ReferenceCard>
