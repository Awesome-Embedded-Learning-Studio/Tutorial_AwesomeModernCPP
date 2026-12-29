---
title: "Writing satp to Put the Page Tables in Charge of Address Translation"
description: "We save the kernel’s call state, set up the trap entry point, and watch in GDB where the processor fetches its next instruction after writing satp."
chapter: 4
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
  source: documents/vol8-domains/operating-system/cppos/ch04-user-trap/04-satp.md
  source_hash: 31a0aebbfbaf114820a91a3ce04a9ada2b96a9ba43f87e87fdfc92867304a43d
  translated_at: '2026-12-29T06:19:14+00:00'
  engine: anthropic
  token_count: 2386
---

# Writing satp to Put the Page Tables in Charge of Address Translation

Before we start, take a guess. Once we start using the page tables, which address will the processor look up in this tree?

If you’re thinking of [the user entry point we just filled in](./03-context.md), `0x10000`, let’s try putting a few more instructions before `sret`. Once we write `satp`, the instruction immediately after the write is still in the kernel. If the processor can’t even fetch that next instruction, it won’t matter how well we’ve prepared everything that follows.

## Having the kernel call RunUser

Type `cd ~/cppos-lab/mine` in the terminal and open `kernel/device/rv64/cpu.hpp` from earlier. Add this line below the existing `namespace rv64 {` and above `enum class Service`:

```cpp
inline constexpr uintptr_t kUserEcall = 8;
```

Here we’re giving a name to the exception number for an environment call from user mode. A few lines farther down you’ll also see `kShutdown = 8`. That 8 is the service number we use to ask the firmware to shut down. Even if we leave `a7` at zero throughout our user program, the processor will still report 8 for a user-mode `ecall`.

Now open `boot/kernel.cpp`, include `cpu.hpp` before the existing `trap.hpp`, and replace the lines that printed addresses last time with a call to `RunUser`. We’ll write the code that checks the result on return at the same time. Here’s the entire updated file.

```cpp
#include <stddef.h>
#include <stdint.h>

#include "kernel/device/rv64/cpu.hpp"
#include "kernel/device/rv64/trap.hpp"
#include "kernel/drivers/console.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "kernel/memory/space.hpp"

extern "C" const unsigned char kProbe[];
extern "C" const size_t kProbeSize;

extern "C" void KernelMain() {
    {
        constexpr uintptr_t kExpected = 42;
        Context context{};
        context.pc = memory::kImageBegin;
        context.sp = memory::kUserTop;
        Space space;
        Require(space.create() && space.map(context.pc, Access::kExecute, kProbe, kProbeSize),
                "code");
        Require(space.map(context.sp - memory::kPageSize, Access::kWrite), "stack");
        const auto kTrap = RunUser(&context, space.satp());
        Require(kTrap.cause == rv64::kUserEcall && context.args.first == kExpected, "user ecall");
        Print("U-mode ecall: ");
        Decimal(context.args.first);
        Print("\n");
    }
    Require(Pages::self().available() == memory::kPageCount, "leaked tree");
    Print("back in supervisor mode\n");
    Shutdown();
}
```

We won’t reach the `Require(kTrap.cause ...` line just yet. We want to debug switching page tables and entering user mode in separate runs. To do that, we’ll also leave ourselves a place in the assembly where we can shut down whenever we need to.

## Where the kernel saves its return address

Create `kernel/device/rv64/trap.S` and write the following snippets into it in order. Pay particular attention to the backslashes in the assembly. The names after them are the ones the assembler will substitute.

```asm
.text
.equ WORD_BYTES, 8
.equ SSTATUS_SPIE, 1 << 5
.equ SSTATUS_SPP, 1 << 8
.equ CTX_PC, 32 * WORD_BYTES
.equ CTX_T6, 31 * WORD_BYTES
.equ KERNEL_FRAME, 16 * WORD_BYTES
.equ SBI_PUTCHAR, 1
.equ SBI_SHUTDOWN, 8

.macro kernel_registers op
    .set offset, 0
    .irp reg,ra,gp,tp,s0,s1,s2,s3,s4,s5,s6,s7,s8,s9,s10,s11
        \op \reg, offset(sp)
        .set offset, offset + WORD_BYTES
    .endr
.endm
```

Think of `kernel_registers sd` as a line of text waiting to be expanded. `.macro` gives the macro its name, and `op` is the `sd` we pass in. Each time `.irp` takes a new register name to substitute for `reg`, the assembler expands the text inside once. The first time we get `sd ra, 0(sp)`, and the next expansion gives us `sd gp, 8(sp)`. The assembler also works out the increment of 8 in the offset each time. There’s no loop here when the processor executes the code. When we want to read the registers back, we just pass `ld` instead of `sd`. We don’t have to change a single register-to-offset pairing.

Count `ra`, `gp`, `tp`, and `s0` through `s11`. That’s only 15 slots. Why did we give `KERNEL_FRAME` 16? We have to preserve the 16-byte stack alignment for the kernel calling `RunUser`. If we subtracted just the 120 bytes the registers take up, an originally aligned `sp` would end up 8 bytes out of alignment. So we’ve set aside an extra 8 bytes for a 128-byte stack frame. <RefLink :id="1" preview="The standard RV64 calling convention requires the stack pointer to be aligned to 128 bits." />

Add the function entry point after the macro definition. Here `a0` holds `&context` and `a1` holds the value returned by `space.satp()`.

```asm
.balign 4
.global RunUser
RunUser:
    addi sp, sp, -KERNEL_FRAME
    kernel_registers sd
    sd sp, 0(a0)
    la t0, from_user
    csrw stvec, t0
    csrw sscratch, a0
    ld t0, CTX_PC(a0)
    csrw sepc, t0
    li t0, SSTATUS_SPIE
    csrw sstatus, t0
    csrw satp, a1
    sfence.vma
    fence.i
    j supervisor_fault
```

We subtract from `sp` before we execute `sd sp, 0(a0)`. So the first eight bytes we reserved for `kernel_sp` last time hold the stack pointer after we’ve made room for 128 bytes. Save the value before the subtraction and `ld ra, 0(sp)` won’t retrieve the return address we saved when we come back.

## Why we need the way back before we even enter user mode

We call registers like `stvec` and `sscratch` control and status registers, usually abbreviated CSR. `csrw` writes the value of the integer register on the right into the CSR on the left. Find the lines above that write addresses into CSRs. Each address is different.

`la t0, from_user` puts the address of the label into `t0`, then we write it to `stvec`. That’s where the processor will go on a trap into supervisor mode. Below we align the label to four bytes, which naturally leaves the low two bits of the address zero. That selects direct mode, so every trap delivered to supervisor mode starts here. Even if fetching the very first user instruction fails, the processor needs somewhere to report it.

Remember our search for a place to keep `&context` last time? We’re using `sscratch`. Even if the user program changes every writable general-purpose register, we can still recover the pointer from here when we’re back in supervisor mode. The processor doesn’t know we put a pointer there, let alone follow it and save the registers for us.

Now look at the `ld` before `csrw sepc, t0`. It gets the `pc` at the end of `Context`, which is `0x10000`, where `sret` will take us to execute code. <RefLink :id="2" preview="Direct mode in stvec, the supervisor scratch register, and the exception program counter." />

In the value we write to `sstatus`, only bit 5, `SPIE`, is 1. So bit 8, `SPP`, is zero, and executing `sret` will return us to user mode. `SPIE` is there to restore the supervisor interrupt enable bit `SIE` on return. Don’t read this line as changing only bit 5. `csrw` writes the whole register, affecting the other writable bits too. This is a freshly booted single-core experiment, and we don’t have any other task state to preserve yet. The value you read back may also include bits fixed by the hardware.

Add the following at the end of the file. The temporary `j supervisor_fault` we added above jumps here, prints an exclamation mark, and asks OpenSBI in machine mode to shut down. We haven’t written the instructions to handle traps yet, so `from_user` and `supervisor_fault` point to the same instruction for now.

```asm
.balign 4
from_user:
supervisor_fault:
    li a0, '!'
    li a7, SBI_PUTCHAR
    ecall
    li a7, SBI_SHUTDOWN
    ecall
    j supervisor_fault
```

We deliberately didn’t call the C++ `Print` here. Notice that these lines don’t even touch the stack. Even if the stack pointer is unreliable on entry, we can at least try asking the firmware to print a character. If the processor can’t fetch the instructions here either, of course we won’t see the exclamation mark.

## Where the next instruction is after we write satp

Open `cmake/rv64.cmake`. In `cppos_image`, find the line that compiles `cpu.S` and add the `trap.S` we just wrote above it. You should now see these two lines:

```cmake
        kernel/device/rv64/trap.S
        kernel/device/rv64/cpu.S
```

You can compare your build configuration with the reference project’s in the terminal. If `diff` prints nothing, the files have identical contents. If they differ, don’t rush to overwrite yours. What we want to check is that `cppos_image` includes the assembly file we just wrote in the build.

```bash
cd ~/cppos-lab/mine
ref=~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch04-user-trap
diff -u "$ref/cmake/rv64.cmake" cmake/rv64.cmake
cmake -S . -B build-04 -G Ninja
cmake --build build-04 --target debug
```

In the second terminal window, look up the line number of the write to `satp`, then start GDB:

```bash
cd ~/cppos-lab/mine
grep -n 'csrw satp, a1' kernel/device/rv64/trap.S
gdb -q build-04/kernel.elf
```

We left one blank line between the two earlier snippets. Below we set a breakpoint using the line number we got from `grep`. If you added a few lines of comments, replace the number after the colon with the line number you found.

```text
target remote 127.0.0.1:1234
tbreak *RunUser
continue
set $ctx = $a0
info registers sp a0 a1 satp
x/gx $ctx+16
x/gx $ctx+256
tbreak kernel/device/rv64/trap.S:32
continue
x/i $pc
```

If `x/i $pc` shows we haven’t reached `csrw satp,a1` yet, step one instruction at a time with `si`, checking `x/i $pc` after each step to see where you are. While `a0` still holds the pointer, we’ll use `set` to save it in GDB’s own variable `$ctx`. With `x/gx` we read eight bytes at a time in hexadecimal. The two locations we just read should give `0x800000` and `0x10000` respectively.

```text
info registers satp stvec sscratch sepc sstatus sp
x/gx $ctx
si
info registers pc satp priv
x/i $pc
```

Let’s work through the numbers from our run. On entry to `RunUser`, `sp` was `0x80510ee0`. By the time we reached the write to `satp`, both `sp` and the first eight bytes at `$ctx` held `0x80510e60`, exactly `0x80` less. Here are a few lines from after we executed the write. For easier reading on the page, we’ve replaced tabs with spaces in the debugger output from here on too.

```text
pc             0x80200684   0x80200684 <RunUser+72>
satp           0x8000000000080400   -9223372036854250496
priv           0x1  prv:1 [Supervisor]
```

For `satp`, just look at the hexadecimal value on the left. The leading 8 takes up the top four bits and selects Sv39. The bits in the middle for the address space identifier are all zero, and the root page number in the low 44 bits is `0x80400`. Shift it left by 12 bits and we get the physical address `0x80400000`. The `Space::satp()` we wrote earlier goes the other way, shifting the root page’s address right by 12 bits and adding that 8 at the top. All we got from the function was the result of the calculation. Only when we executed `csrw satp, a1` did we put it to use.

Now look at `pc`. We’re still in supervisor mode, and the next instruction, `sfence.vma`, is at `0x80200684`. Go back to `Space::create()` and you’ll find the mapping starting at `0x80200000`. We enabled execution in supervisor mode for a full 2 MiB, and the translated physical address is the same as the virtual address. That’s why the processor can keep executing our kernel code.

Can we still use the pointer we put in `sscratch`? There’s another identity mapping starting at `0x80400000`, this one readable and writable. The kernel stack you just saw and the `context` on that stack both fall inside it. Even after switching page tables, we can find them at their original addresses.

Why follow the write immediately with two instructions with `fence` in their names? The processor can cache translations it’s already used so it doesn’t have to start at the root again the next time we access the same page. But writing `satp` alone neither guarantees that stale cached entries are cleared nor ensures that the next page walk will see the entries we’ve just written. So we use `sfence.vma` without operands to synchronize address translation on this core. <RefLink :id="2" preview="How the effects of writing satp and executing SFENCE.VMA differ." />

Remember, we also wrote eight bytes to a physical page earlier. Even if the page walk finds the right page, will the processor see the contents we wrote as data when it goes to fetch instructions? We add `fence.i` so subsequent instruction fetches on this core can see those writes too. <RefLink :id="3" preview="FENCE.I synchronizes writes to instruction memory with instruction fetches on the same hardware thread." />

::: warning
In this intermediate version, typing `continue` should give you a `!`. We jumped there ourselves in supervisor mode to print it. We haven’t written the `sret` to enter user mode yet. If you suspect an exception brought us to the exclamation mark instead, add a temporary breakpoint with `tbreak *from_user` before continuing. When it stops, use `info registers scause sepc` and compare with the earlier `sepc`. If the next instruction can’t be fetched after writing `satp`, even the exception handler’s entry point may be unreachable. Stop debugging and check the kernel code mapping in `Space::create` and the root page number in `a1`. After fixing it, rebuild before restarting the debugger so you don’t end up debugging the old image.
:::

Have GDB execute `continue`, then exit the debugger with `quit` after shutdown. Next time we’ll remove the temporary jump and [load the user’s sp into the processor](./05-sret.md).

<ReferenceCard title="References">
<ReferenceItem :id="1" author="RISC-V International" title="Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA: Supervisor CSRs and SFENCE.VMA" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
<ReferenceItem :id="3" author="RISC-V International" title="Zifencei Extension for Instruction-Fetch Fence" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/zifencei.html" />
</ReferenceCard>
