---
title: "Are a0 and x10 the Same Register? What the 32 Integer Registers Do"
description: "RISC-V has 32 integer registers numbered x0 through x31, with just 5 bits per register number in an instruction, but disassemblers and GDB use aliases like a0, sp, and t0. We map the names to the numbers, see which registers a function call can clobber, and follow the ninth argument of a nine-argument function onto the stack."
chapter: 0
order: 2
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch00-prerequisites/02-registers.md
  source_hash: 479946fc127d3b78882ca7b7122da2a54222dc587341da29e146ffbd737093b5
  translated_at: '2026-12-29T06:04:40+00:00'
  engine: anthropic
  token_count: 2339
---

# Are a0 and x10 the Same Register? What the 32 Integer Registers Do

In the disassembly in the previous article, the add put its result in `a0`, and `ret` found its way home via `ra`. Where do these two-letter names come from? How do they relate to numbers like `x0` and `x10`?

All right, enough asking ourselves questions. Let's dive in.

## One Set of Numbers, One Set of Aliases

RISC-V has 32 integer registers numbered `x0` through `x31`. Five bits are enough to represent the numbers (a friendly reminder: 2 to the fifth power is 32), so the register fields in an instruction are 5 bits wide. That's one reason we can fit an instruction into 32 bits. `x0` is special: reads always give us 0, and whatever we write to it has no effect.

Numbers are easy to encode but hard to remember. Programmers came up with a set of aliases, and compilers, disassemblers, and GDB all use them. Both names refer to the same register: `a0` is `x10`, and `sp` is `x2`. The aliases fall into groups by purpose. Here's the table from the psABI. <RefLink :id="1" preview="Integer register numbers, ABI aliases, and whether each register is preserved across calls." /> We'll get to the last column in a moment.

| Number | Alias | Purpose | Preserved across calls? |
| ---------- | --------- | -------------------- | -------------------- |
| x0 | zero | Always zero | No need to save it |
| x1 | ra | Return address | No |
| x2 | sp | Stack pointer | Yes |
| x3 | gp | Global pointer | Programs should leave it alone |
| x4 | tp | Thread pointer | Programs should leave it alone |
| x5 to x7 | t0 to t2 | Temporaries | No |
| x8 to x9 | s0 to s1 | Saved registers | Yes |
| x10 to x17 | a0 to a7 | Arguments and return values | No |
| x18 to x27 | s2 to s11 | Saved registers | Yes |
| x28 to x31 | t3 to t6 | Temporaries | No |

Let's bring in GDB and see for ourselves. In the first terminal window, start the kernel from Station 13 and have it wait for the debugger.

```bash
cd ~/cppos-lab/reference13
cmake --build build --target debug
```

Open a second terminal window and load the same kernel file in GDB.

```bash
cd ~/cppos-lab/reference13
gdb -q build/kernel.elf
```

Once the `(gdb)` prompt appears, set a temporary breakpoint at `_start`, the kernel entry point, and resume execution. The processor will stop the instant OpenSBI hands control to us.

```text
target remote 127.0.0.1:1234
tbreak *_start
continue
info registers
```

Hang on, let's take that slowly. Type those four lines in order. Here's what we're asking GDB to do: “Hey, connect to 127.0.0.1:1234. When you get to a place called `_start`, stop there and suspend the kernel. Now go ahead and run. Then print out the registers.” Granted, once you get into the habit of making wishes to an LLM, you might not use GDB very often. We still recommend getting to know your debugger `=w=`.

Here are the first few lines `info registers` gives us. OpenSBI left those values in the registers. Don't worry if yours differ, as we're only looking at the names. By the way, `0x87e00000` in `a1` is the memory address of the device tree the firmware handed us. cppos doesn't read it, so it's enough to know it's there.

```text
ra             0x80005b52	0x80005b52
sp             0x80045e30	0x80045e30
gp             0x0	0x0
tp             0x80046000	0x80046000
t0             0x10	16
t1             0x0	0
t2             0x0	0
fp             0x80045e70	0x80045e70
s1             0x80200000	2149580800
a0             0x0	0
a1             0x87e00000	2279604224
a2             0x0	0
a3             0x1	1
```

Count them up. `ra`, `sp`, `gp`, and `tp` make four, `t0` through `t2` make three, then there's `s1`, followed by `a0` through `a7`. Aren't we missing one? The table gives `s0` as the alias for `x8`, but GDB prints `fp`, short for frame pointer. The psABI allows the compiler to use `x8` as a frame pointer, and that's what GDB calls it. Look ahead to `trap.S` and you'll still see `s0`. Both names refer to the very same register.

Our kernel doesn't need `gp` or `tp`. As we saw in the previous article, our compiler flags already keep small variables from relying on `gp` for addressing. We'll still reserve slots for both registers when we lay out the registers at Station 4. We save and restore them exactly as they are, without worrying about what's in them.

## Which Registers We Have to Preserve

Here's what the last column is about. Say we write a C++ function `outer` that calls `helper`, and `outer` has a local variable it still needs after `helper` returns. The compiler can put it in a register, but `helper` uses registers too. What if it changes the very same register?

The psABI divides the registers into two groups. Anyone can change the temporary registers starting with `t` and the argument registers starting with `a`. Don't count on them still holding their old values after a function call. With registers starting with `s`, whoever uses one is responsible for restoring its original value before returning. So `outer` can put things it needs to keep across a call in `s` registers. If `helper` wants to use `s0`, it has to save it on the stack first and retrieve it before returning. Each call only has to save the few `s` registers it actually touches, not all 32 registers.

Let's compile an example. `outer` computes three times `n`, calls `helper`, and adds the two results. Save the code below as `keep.cpp`. There's a declaration of `helper` but no definition. That won't bother us until link time.

```cpp
extern "C" unsigned long helper(unsigned long n);

extern "C" unsigned long outer(unsigned long n) {
    unsigned long keep = n * 3;
    unsigned long result = helper(n);
    return keep + result;
}
```

```bash
mkdir -p ~/cppos-lab/lab/prereq-02
cd ~/cppos-lab/lab/prereq-02
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -mno-relax -c keep.cpp -o keep.o
llvm-objdump -d keep.o
```

```text
0000000000000000 <outer>:
       0: 1141         	addi	sp, sp, -0x10
       2: e406         	sd	ra, 0x8(sp)
       4: e022         	sd	s0, 0x0(sp)
       6: 00151593     	slli	a1, a0, 0x1
       a: 00a58433     	add	s0, a1, a0
       e: 00000097     	auipc	ra, 0x0
      12: 000080e7     	jalr	ra <outer+0xe>
      16: 9522         	add	a0, a0, s0
      18: 60a2         	ld	ra, 0x8(sp)
      1a: 6402         	ld	s0, 0x0(sp)
      1c: 0141         	addi	sp, sp, 0x10
      1e: 8082         	ret
```

Look at the first three instructions of the function. We subtract 16 from `sp` to make room on the stack and save `ra` and `s0` there, 8 bytes each. `ra` holds our own return address. Calling `helper` will put the return address for `helper` in `ra`, so we'd better put the original somewhere safe first. Someone else left something in `s0` for safekeeping. If we want to use it, we'd better put that away too.

The compiler then computes `keep` in `s0`: `a1` gets `n` plus `n`, then we add another `n`. The multiplication has turned into a shift and an add. The result from `helper` comes back in `a0`. Add it to `s0` and we have our return value. The last three instructions retrieve `ra` and `s0` and add 16 back to `sp`, then we `ret`. `outer` didn't save a single `a` or `t` register, including `a1`. It knows none of those values can be relied on after the call to `helper`.

## Where the Ninth Argument Goes

We have only eight argument registers, `a0` through `a7`. The first eight arguments go into them in order from left to right, and the return value goes back in `a0`. If the result fills two machine words, like the `Trap` at Station 4 with just two members, `cause` and `value`, we use `a0` and `a1` together to carry it back. <RefLink :id="2" preview="Integer arguments go into a0 through a7 in order, with the rest on the stack. The return value goes in a0." /> What about the ninth argument? Onto the stack it goes.

Let's write a function that takes nine arguments and just returns the ninth one unchanged. This time we'll put the definition and the call in separate files. Otherwise the compiler will see right through the body of `ninth` and optimize the call away altogether. Save the definition as `ninth-def.cpp` and the call as `ninth-call.cpp`.

```cpp
extern "C" unsigned long ninth(unsigned long a, unsigned long b, unsigned long c, unsigned long d,
                                unsigned long e, unsigned long f, unsigned long g, unsigned long h,
                                unsigned long i) {
    return i;
}
```

```cpp
extern "C" unsigned long ninth(unsigned long a, unsigned long b, unsigned long c, unsigned long d,
                                unsigned long e, unsigned long f, unsigned long g, unsigned long h,
                                unsigned long i);

extern "C" unsigned long caller(unsigned long seed) {
    return ninth(seed, 2, 3, 4, 5, 6, 7, 8, seed + 8);
}
```

```bash
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -mno-relax -c ninth-def.cpp -o ninth-def.o
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -mno-relax -c ninth-call.cpp -o ninth-call.o
llvm-objdump -d ninth-call.o
llvm-objdump -d ninth-def.o
```

Let's look at the caller first.

```text
0000000000000000 <caller>:
       0: 1141         	addi	sp, sp, -0x10
       2: e406         	sd	ra, 0x8(sp)
       4: 00850293     	addi	t0, a0, 0x8
       8: 4589         	li	a1, 0x2
       a: 460d         	li	a2, 0x3
       c: 4691         	li	a3, 0x4
       e: 4715         	li	a4, 0x5
      10: 4799         	li	a5, 0x6
      12: 481d         	li	a6, 0x7
      14: 48a1         	li	a7, 0x8
      16: e016         	sd	t0, 0x0(sp)
      18: 00000097     	auipc	ra, 0x0
      1c: 000080e7     	jalr	ra <caller+0x18>
      20: 60a2         	ld	ra, 0x8(sp)
      22: 0141         	addi	sp, sp, 0x10
      24: 8082         	ret
```

Arguments two through eight are constants. The compiler uses `li` to load them straight into `a1` through `a7`. It computes the ninth argument, `seed + 8`, in `t0`, then stores it at the top of the stack with `sd t0, 0(sp)`. The 16 bytes we subtracted from `sp` made room for that argument and `ra`. On entry to `ninth`, `0(sp)` points right at that slot.

```text
0000000000000000 <ninth>:
       0: 6502         	ld	a0, 0x0(sp)
       2: 8082         	ret
```

The callee doesn't do a thing more than it has to. A single `ld a0, 0(sp)` takes the ninth argument off the top of the stack and puts it in the return value register, and back we go. At Station 4 we'll lay out the arguments on the user stack and let the user program pick up its argument from `a0`. That's the same convention seen from the other end.

## The Stack Grows Down and Has to Stay Aligned

We just saw `sp` go down by some amount as soon as we entered a function. That's the RISC-V convention: the stack grows toward lower addresses. The startup code at Station 1 sets `sp` to `stack_top`, the address one byte past the end of the memory we reserved for the stack. Before writing to the stack for the first time, we decrement `sp` to bring it inside that region.

How much we subtract matters too. The psABI requires `sp` to be a multiple of 16 at the instant we call another function. <RefLink :id="2" preview="The stack pointer must be aligned to 16 bytes at a call." /> That's why `outer` used just 16 bytes and `caller` used 16 bytes too. Let's try a function with five 64-bit local variables.

```cpp
extern "C" __attribute__((noinline)) unsigned long sum(const unsigned long* words);

extern "C" unsigned long frame(unsigned long n) {
    unsigned long local[5] = {n, n + 1, n + 2, n + 3, n + 4};
    return sum(local);
}
```

We have to pass the address of `local` to `sum`, so the compiler can't tuck it away in registers. It has to put it on the stack. Save this as `frame.cpp`.

```bash
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -O2 -ffreestanding -mno-relax -c frame.cpp -o frame.o
llvm-objdump -d frame.o
```

```text
0000000000000000 <frame>:
       0: 7179         	addi	sp, sp, -0x30
       2: f406         	sd	ra, 0x28(sp)
       4: 00150593     	addi	a1, a0, 0x1
       8: 00250613     	addi	a2, a0, 0x2
       c: 00350693     	addi	a3, a0, 0x3
      10: 00450713     	addi	a4, a0, 0x4
      14: e02a         	sd	a0, 0x0(sp)
      16: e42e         	sd	a1, 0x8(sp)
      18: e832         	sd	a2, 0x10(sp)
      1a: ec36         	sd	a3, 0x18(sp)
      1c: f03a         	sd	a4, 0x20(sp)
      1e: 850a         	mv	a0, sp
      20: 00000097     	auipc	ra, 0x0
      24: 000080e7     	jalr	ra <frame+0x20>
      28: 70a2         	ld	ra, 0x28(sp)
      2a: 6145         	addi	sp, sp, 0x30
      2c: 8082         	ret
```

The five variables occupy `0(sp)` through `0x20(sp)`, 40 bytes in all. `ra` goes at `0x28(sp)`, in bytes 41 through 48. The `0x30` we subtract from `sp` is 48, an exact multiple of 16. The 8 bytes left empty in between hold nothing at all. They're just padding for alignment. `mv a0, sp` passes the address at the top of the stack to `sum` as a pointer. The local variables sit side by side on the stack, with `local[1]` exactly 8 bytes after `local[0]`.

Once we know the registers, the disassembly gets a lot easier to read. But look through the entire specification and you still won't find opcodes for instructions like `li`, `mv`, and `j`. What's going on? [Next, we'll sort out pseudoinstructions and how to read disassembly](./03-read-objdump.md).

As usual, type `kill` in GDB, answer `y` when it asks, then type `quit` to exit.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="RISC-V International" title="RISC-V ABIs: Register Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-register-convention.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="RISC-V ABIs: Procedure Calling Convention" url="https://docs.riscv.org/reference/abi/v1.0/riscv-cc-procedure-calling-convention.html" />
</ReferenceCard>
