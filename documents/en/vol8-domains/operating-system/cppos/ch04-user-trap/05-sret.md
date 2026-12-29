---
title: "Loading the User Stack Before sret Takes the Processor into User Mode"
description: "We load the user registers from Context and stop at sret, the user entry point, and the trap entry point to identify the instruction that changed sp."
chapter: 4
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
  source: documents/vol8-domains/operating-system/cppos/ch04-user-trap/05-sret.md
  source_hash: 98548d16572aed360360a3ea9f9af3b08f2d96bcb7ba2470fb810aedc3e88fc9
  translated_at: '2026-12-29T06:23:00+00:00'
  engine: anthropic
  token_count: 1589
---

# Loading the User Stack Before sret Takes the Processor into User Mode

[Last time we enabled address translation](./04-satp.md), so we can now find the user stack page in the page tables. Look through `trap.S` for the line that writes `0x800000` to `sp`.

You’re right if you can’t find it. So far all we’ve written is `context.sp = memory::kUserTop` in C++. We stopped here on purpose because in a moment, while debugging, you’ll see a rather odd stretch of execution. The kernel code hasn’t finished running, but the stack pointer has already switched to the user’s stack.

## Which register can still hold the pointer

The first argument we passed to `RunUser` is in `a0`. With the layout we worked out earlier, we can use `ld ra, 8(a0)` to retrieve the user’s return address. What about the user stack pointer? Just write `ld sp, 16(a0)`. Try going on like that until you reach `x10` and see what happens.

```asm
    ld a0, 80(a0)
    ld a1, 88(a0)
```

Don’t put these two lines in the project. The first reads precisely `context.args.first`. We initialized `context` with empty braces and never gave `first` a separate value, so we read a zero. By the time we execute the second line, where’s the context address that used to be in `a0`? The address we’re trying to read is now `0 + 88`, and we haven’t even mapped the very first page.

Couldn’t we just save `a0` for last when loading the registers? We could. We’ve taken the same approach, except we picked `x31`, which is already last by number. Its alias is `t6`. That lets us go straight through registers 1 to 30 in order. <RefLink :id="1" preview="The names a0, a1, and t6 correspond to x10, x11, and x31 respectively." />

Open the file from last time in your terminal.

```bash
cd ~/cppos-lab/mine
```

Insert the following macro definition after the `.endm` of `kernel_registers` and above the `.balign 4` before `RunUser`. When we want to save the user registers back to memory, we’ll pass `sd` as the operation instead.

```asm
.macro user_registers op
    .irp index,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30
        \op x\index, (\index * WORD_BYTES)(t6)
    .endr
.endm
```

Next, find the temporary `j supervisor_fault` below `fence.i` and replace just that instruction with the following four lines. There’s another jump to the same label at the very end of the file. Leave that one alone. We don’t need to add any instructions between `from_user:` and `supervisor_fault:` either.

```asm
    mv t6, a0
    user_registers ld
    ld t6, CTX_T6(t6)
    sret
```

Read through the macro with 2 substituted for `index`. It expands to `ld x2, 16(t6)`, and `x2` is none other than `sp`. As soon as that instruction finishes, we’ve already switched stack pointers. Why would we have to wait for `sret`?

Now look at `t6` in the next-to-last instruction. It’s both the base register for calculating the address and the register receiving the data. We use the original `t6` for the address calculation. Only after reading from offset `248` do we overwrite it with the user’s `t6` that we just read. By then we don’t need the pointer anymore. Next time we need to find it, remember what we wrote into `sscratch` last time.

::: warning
Once we’ve executed `ld sp, 16(t6)`, we can’t just call a kernel function whenever we feel like it. Suppose you added a `call Print` before `sret`. When the function saved registers on the stack, it would use an address on the user stack. We didn’t enable `SUM` when we wrote `sstatus`, so supervisor mode doesn’t have permission to read or write user pages. Our remaining loads use only `t6` as their base. If you want to see the registers, use the external debugger.
:::

## Stopping just before sret

In the first window, compile the assembly we just changed. We’ll use `debug` again to wait for GDB to connect.

```bash
cd ~/cppos-lab/mine
cmake --build build-04 --target debug
```

This time we don’t have to guess how many instructions the macro expands into. In the second window, find `sret` directly in the disassembly and take the address at the far left of its line.

```bash
cd ~/cppos-lab/mine
llvm-objdump -d build-04/kernel.elf | grep -w sret
gdb -q build-04/kernel.elf
```

We got `8020070a: 10200073`. The part before the colon is the address. In GDB, substitute your own address for `0x8020070a` below. The asterisk means we want to stop on the instruction at that address.

```text
target remote 127.0.0.1:1234
tbreak *0x8020070a
continue
x/i $pc
info registers pc sp a0 sepc sscratch
p/x ($sstatus & 0x100)
info registers priv
```

We used GDB 18.1 and QEMU 11.2.0 for this experiment. We’ve grouped the register values we care about below. If your debugger doesn’t recognize `priv`, leave `priv` out of the commands that follow. We’ll still be able to check which mode executed `ecall` by looking at the trap cause in a moment.

```text
pc             0x8020070a   0x8020070a <RunUser+206>
sp             0x800000     0x800000
priv           0x1          prv:1 [Supervisor]
a0             0x0          0
sscratch       0x80510ef0   2152795888
```

Look at `sp` and `priv` together. The stack pointer is already `0x800000`, but the processor still has supervisor privileges. We just used `0x100` to isolate bit 8 of `sstatus`. You should get zero here. When `sret` executes, the processor looks at `SPP` and `sepc`. It doesn’t decide which mode to enter based on how big the stack pointer is. <RefLink :id="2" preview="SRET uses SPP to select the privilege level to return to and restores the program counter from sepc." />

## Why there’s no function name at the user entry point

The first time we typed `si` here, we were hoping to take a look at the registers in user mode. Instead, the debugger went straight to these two lines:

```text
[Inferior 1 (process 1) exited normally]
The program has no registers now.
```

To make sure you can stop at the very first instruction of the user program, we’ll set a temporary hardware breakpoint with `thbreak` right at the target address. QEMU will stop when execution reaches it, so we don’t need to write a breakpoint instruction into the user code page. If you’ve already made it to shutdown like we did, exit this GDB session with `quit`. Restart the commands in both windows and stop at `sret` again before typing the following.

```text
thbreak *0x10000
continue
info registers pc sp priv
x/2i $pc
```

```text
Temporary breakpoint 4, 0x0000000000010000 in ?? ()
pc             0x10000    0x10000
sp             0x800000   0x800000
priv           0x0        prv:0 [User/Application]
=> 0x10000:    li  a0,42
   0x10004:    ecall
```

We’ve finally made it to user mode. Notice that `pc` and `priv` have changed but `sp` is still `0x800000`. The temporary breakpoint number will vary with the breakpoints you’ve set before.

So what’s that `??` about? We gave GDB the kernel image, and the bytes at `kProbe` were originally in the kernel’s read-only data. We moved them to a user page at runtime. How would the linker know what function name to put at `0x10000`?

Use `si` to execute `li` and see what’s in `a0`. For the `ecall` coming up, we’ll again put a breakpoint where it’s going to take us.

```text
si
info registers pc a0
thbreak *from_user
continue
info registers pc sp a0 scause sepc
```

Before executing `ecall` we saw `pc` at `0x10004` and `a0` already holding `0x2a`. Once we entered `from_user`, `scause` changed to `8` and `sepc` recorded exactly `0x10004`. Take another look at `sp`. The processor is already back in supervisor mode, but the stack pointer still points to the user stack.

The function name we actually saw here was `supervisor_fault`, because we still have it sharing an address with `from_user`. We can tell from exception number 8 that it was the user program that just executed `ecall`. Don’t let that function name convince you the kernel has gone wrong.

If `scause` is 12 in decimal, we’ve hit an instruction page fault. Look at where `sepc` points. If it’s `0x10000`, check whether we used `Access::kExecute` for `map` and whether the user page table entry has `U` set. If the machine shut down before you even stopped at the user entry point, start another debugging session. This time set a breakpoint on `from_user` before `sret` so we have somewhere to stop even if an exception happens early.

Type `continue` again and wait for `!` to appear in the first window before typing `quit` in GDB. Last time we jumped there ourselves to print it. This time the user program really has come back, but the kernel is about to overwrite `42` with `li a0, '!'`. Next time we’ll [bring 42 back to the waiting C++ function](./06-ecall.md).

<ReferenceCard title="References">
<ReferenceItem :id="1" author="RISC-V International" title="RISC-V ABIs: Register Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-register-convention.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA: sstatus, sepc and scause" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
</ReferenceCard>
