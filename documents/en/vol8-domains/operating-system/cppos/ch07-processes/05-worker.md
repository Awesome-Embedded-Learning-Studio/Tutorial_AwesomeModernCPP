---
title: "Letting worker Check Its Own Process ID"
description: "We pass different startup arguments to two workers and follow the user ELF disassembly to find the code that checks the process ID after Yield returns."
chapter: 7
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
  source: documents/vol8-domains/operating-system/cppos/ch07-processes/05-worker.md
  source_hash: cbdd8a93ff4b3ce63f1b1ca4cd26f2c94166f6bbd6f6ec9b592b36ca1e28b1e0
  translated_at: '2026-12-29T06:23:08+00:00'
  engine: anthropic
  token_count: 3365
---

# Letting worker Check Its Own Process ID

[Last time](./04-round-robin.md) we went around the table for five turns and got `1 2 1 2 1`. We're still not quite satisfied. Suppose we pick the right process every time but slip up once when restoring the registers. Could that little Linux program tell? It never ran a single user instruction.

So this time we'll have the user program do a check of its own. As you write the code below, think about this: if we're already going to print `A` and `B` on the serial port, why go out of our way to ask the kernel for an ID too?

## Is A a Name or a Process ID

Find the beginning of `Kernel::run` from last time. In a moment we'll pass `"worker"` as `initial`. Substitute that name and look at how little differs between the two calls:

```cpp
tasks_.spawn(kImage, initial, "A")
tasks_.spawn(kImage, initial, "B")
```

These two lines are just expressions we've taken out of `Require`. Don't add them to the project. Both calls get the same `kImage`, and the `name` arrays in the process table both get `worker`. But our two nicknames for the user programs, A and B, travel in the third argument. That's where the two letters you read from the two stacks for `hello` came from earlier.

If we quietly changed both third arguments to `"A"`, you'd see `A: running` twice on the serial port, but the IDs in the process table would still be 1 and 2. Conversely, you could write a single little program in the terminal that printed four lines with letters in them and line up A and B just as neatly. So we'd also like to know whether the process that spoke first still gets its own ID when it asks the kernel again after returning from `Yield`.

Create a new directory for `worker` in the Linux terminal. We'll use it specifically to check whether the kernel restores processes correctly, so we'll keep it separate from the commands we use day to day.

```bash
cd ~/cppos-lab/mine
mkdir -p user/diagnostics
```

```cpp
#include "user/runtime/runtime.hpp"

int Main(const char* args) {
    const long kPid = GetPid();
    Print(args);
    Print(": running\n");
    if (kPid <= 0 || Yield() != 0 || GetPid() != kPid) {
        return 1;
    }
    Print(args);
    Print(": resumed\n");
    return 0;
}
```

Once you've written it, look back at `boot/user.cpp`. When we write C++ programs on Linux we use `main`. How did it become `Main` with a capital M here? We don't have any of the startup code Linux usually provides for us. When we enter this ELF file, we go through the entry point we wrote ourselves:

```cpp
extern "C" [[noreturn]] void UserStart(const char* args) {
    Exit(Main(args));
}
```

Last time the loader put the address of the string on the user stack into `a0`. Our `UserStart` gets it as its first argument and passes it on to `Main`. Now read `Exit(Main(args))` from the inside out. When `Main` returns, that 0 or 1 becomes the argument to `Exit`, which passes it to our kernel. Why does just writing `return 1` in `worker` make `worker failed` appear on the serial port? Here's where we meet the `kExit` branch from the third article.

Read through that `if` slowly once more. If the first ID we get isn't even positive, there's no need to yield. Only once we get a positive number do we ask the kernel to let someone else run for a while. Only when `Yield` actually returns and gives us 0 do we ask for the ID a second time. This is the built-in C++23 logical OR. If the left side is already true, the following operand isn't evaluated. If you find during debugging that we never reached the second `GetPid()`, look back to see which earlier step already reported an error. <RefLink :id="1" preview="Built-in logical OR evaluates from left to right and skips the right operand if the left is true." />

## Answering GetPid Ourselves for Now

Let's try an experiment with `worker` on its own. Look at `GetPid() != kPid`. If we get the kernel right, the two IDs should match. How do we know it'll actually report an error when they differ? If you go back and modify the register-saving assembly just for this experiment, you might not even get a chance to ask for the ID a second time.

On Linux we'll write another implementation of these functions and compile it together with the `worker.cpp` you just typed. We won't link the user runtime this time. Create `ask.cpp` in the experiment directory:

We put the answers for before and after yielding the processor in `before` and `after` respectively. `result` is the value we want `Yield` to return. We're not switching processes here. Even `Yield` just increments a call count and comes straight back.

```cpp
#include "user/runtime/runtime.hpp"
#include <cstdio>

long before = 0;
long after = 0;
long result = 0;
int asks = 0;
int yields = 0;

void Print(const char* text) { std::fputs(text, stdout); }
long GetPid() { return ++asks == 1 ? before : after; }
long Yield() {
    ++yields;
    return result;
}
void trial(long first, long second, long status) {
    before = first;
    after = second;
    result = status;
    asks = yields = 0;
    const int code = Main("B");
    std::printf("ask=%d yield=%d exit=%d\n", asks, yields, code);
}
int main() {
    trial(2, 2, 0);
    trial(2, 1, 0);
    trial(-1, 2, 0);
    trial(2, 2, -1);
    trial(1, 1, 0);
}
```

Now you can read `trial(2, 1, 0)` like this: we answer 2 the first time, wait for `Yield` to return 0 successfully, then fib and say you're process 1. Each `trial` starts counting the questions afresh. The `Main("B")` inside it calls the very user program you wrote for the kernel. Only the lowercase `main` at the bottom is the entry point for this Linux experiment. Type this in the terminal:

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ~/cppos-lab/lab/ask.cpp user/diagnostics/worker.cpp \
  -o ~/cppos-lab/lab/ask
~/cppos-lab/lab/ask
```

```text
B: running
B: resumed
ask=2 yield=1 exit=0
B: running
ask=2 yield=1 exit=1
B: running
ask=1 yield=0 exit=1
B: running
ask=1 yield=1 exit=1
B: running
B: resumed
ask=2 yield=1 exit=0
```

Follow the five `ask=` lines down. On both of the first two trials, it asked for the process ID twice and yielded once. Yet on the second there's no `resumed`. It caught the deliberately wrong 1 we gave it, so `Main` returned 1 early. Here `exit=` prints the return value of `Main`. The enclosing Linux program still has to go on to the third experiment. If you use `echo $?` to look, you'll get the exit status of that outer `main` instead.

Now look at `yield=0` on the third trial. We gave a negative number for the first ID, so it didn't even yield. You might ask why we still see `B: running` if the ID was wrong. We print right after asking for the ID. Only once we've finished printing do we get to the `if` below. On the fourth trial we give it the right ID but deliberately make `Yield` return a negative number. It yielded this time, yet the number of ID requests is still 1. If you change the order inside the `if`, even if you get the same final exit status of 1, the two columns of counts may well differ.

Here's another curious thing. The first and last trials give identical output. We've been passing `B` all along. On the first trial both answers were 2, but on the last we changed them both to 1. Look at the code above. Does `worker` have a table anywhere saying B has to get ID 2? Once we try this with the real kernel, you'll see what that has to do with whether our tests can catch a mistake.

If you see `multiple definition`, check how many source files you listed in the compile command. We've already written `Print`, `GetPid`, and `Yield` in `ask.cpp`. Compile in `user/runtime/runtime.cpp` too and the same program has two sets of implementations with the same names. You don't have to change any headers. Just specify the two source files as in the command above. When we cross-compile later, do the reverse and keep the experimental `ask.cpp` out of the build. We still need `ecall` to really hand the requests to the kernel.

## Building the User Program Separately

We have a process table for the kernel and a `worker` for the user, but CMake doesn't know which new source files we've added this time. Return to the project we're writing by hand and open the top-level source list:

```bash
cd ~/cppos-lab/mine
```

Extend the original `PORTABLE_SOURCES` as follows. Move the closing parenthesis down one line along with the new filename.

```cmake
set(PORTABLE_SOURCES
    kernel/memory/pages.cpp
    kernel/memory/space.cpp
    kernel/process/elf.cpp
    kernel/process/load.cpp
    kernel/process/process.cpp)
```

Now open `cmake/rv64.cmake` and find the `foreach` that lists the user programs in `cppos_image`. Replace only the start of the loop. Leave the code below it that extracts filenames and generates the image table alone, and keep the `endforeach()` at the end.

```cmake
foreach(source IN ITEMS
        user/commands/hello.cpp
        user/diagnostics/worker.cpp)
```

Search for `base/bytes.cpp` in the same function and you'll find it twice. The first occurrence is for `${kernel}_runtime`. We certainly can't add the kernel's system call handling code to the user program. Scroll down to `add_executable` and check that its first argument is `${kernel}`. Once you've found the kernel target, add the source file for system call dispatch below the second `base/bytes.cpp`:

```cmake
add_executable(${kernel} ${PORTABLE_SOURCES} "${dir}/images.S"
    boot/boot.S
    boot/kernel.cpp
    kernel/device/rv64/trap.S
    kernel/device/rv64/cpu.S
    base/bytes.cpp
    kernel/core/dispatch.cpp
    kernel/drivers/console.cpp
    kernel/drivers/output.cpp
    kernel/memory/page_access.cpp)
```

To check where you made your edits, compare directly with the reference directory. If both `diff` commands below print nothing, the corresponding configuration files match. Even a few spaces will produce output. Don't remove the comments you left earlier just for the sake of a space.

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch07-processes"
diff -u "$ref/CMakeLists.txt" CMakeLists.txt
diff -u "$ref/cmake/rv64.cmake" cmake/rv64.cmake
cmake -S . -B build-07 -G Ninja
cmake --build build-07 --target kernel_app_worker
ls build-07/kernel-programs/*.elf
```

If you've been following along, the directory should now have the `hello.elf` from last time and the newly built `worker.elf`. Even if you intend to start `worker` ten times, we don't need to compile a separate `A.elf` and `B.elf`.

If Ninja says it doesn't recognize `kernel_app_worker`, go back to the `foreach` we just changed. Did you leave the closing parenthesis after `hello.cpp`? Move it after `worker.cpp` and reconfigure. If you only discover that `Processes::finish` is missing when you build the entire kernel, that's the function we'll add next time. Just build the user program for now.

## Where We Resume After `Yield`

All we wrote in C++ was one `if`, so this time a look at the assembly is particularly rewarding. Type the command below in the same terminal. Once `less` opens, press `/`, type `ecall`, and press Enter to find the instruction. Press `q` to quit when you're done. If you used a versioned `llvm-objdump` earlier, keep using the command you installed.

```bash
llvm-objdump -d build-07/kernel-programs/worker.elf | less
```

We compiled the ordinary user program with Clang 23.1.7 and found the common entry point for several requests. Our CMake setup passes `-s` when linking the user ELF file, so what you see will probably be `.text` plus an offset. Don't be surprised if you can't find the name `EnvironmentCall`.

```asm
10094: 88b6          mv a7, a3
10096: 4801          li a6, 0x0
10098: 00000073      ecall
1009c: 8082          ret
```

Add the 4 we added in the kernel last time to `0x10098` and you get exactly `0x1009c`. So the very first instruction A executes when it gets back to User mode turns out to be a `ret`. But there's no `resumed` above, and no instruction comparing process IDs. Where does `ret` go?

We need to find its caller. Scroll up to `li a3, 0x3` and you'll recognize the number we assigned to `Yield`. The entry point for `Yield` is `0x1003e`. Its final `jr` jumps to the `0x10094` we just saw without overwriting the return address. Now look further down for the call to `0x1003e` and you'll find the following instructions in `Main`. We've included the earlier instructions that get the first ID too, leaving out the print instructions in between.

```asm
100a8: 842a          mv s0, a0
100aa: 00000097      auipc ra, 0x0
100ae: f84080e7      jalr -0x7c(ra) <.text+0x2e>
100b2: 84aa          mv s1, a0
```

```asm
100d0: 02905b63      blez s1, 0x10106 <.text+0x106>
100d4: 00000097      auipc ra, 0x0
100d8: f6a080e7      jalr -0x96(ra) <.text+0x3e>
100dc: e50d          bnez a0, 0x10106 <.text+0x106>
100de: 00000097      auipc ra, 0x0
100e2: f50080e7      jalr -0xb0(ra) <.text+0x2e>
100e6: 02951063      bne a0, s1, 0x10106 <.text+0x106>
```

Look at `0x100d8` now. When we call `Yield`, `jalr` leaves the address of the next instruction, `0x100dc`, in `ra`. Only when that `ret` uses it do we reach `bnez` to check whether the result in `a0` is nonzero. We were so busy adding 4 to `pc` earlier, and here we still need another register to get back to the middle of the `if`. Save only one instruction address per process and we couldn't get through this part. <RefLink :id="2" preview="RISC-V JALR saves the address of the following instruction, and RET returns using the address in ra." />

While you're here, look at `0x100b2`. The compiler moved the ID returned by the first `GetPid` from `a0` to `s1`. At `0x100e6` the second ID has reached `a0`, and `bne` compares exactly `a0` and `s1`. We often talk about keeping a local variable around for later in a function. This time you can actually point to the register that kept the first ID. The `saved[0]` and `saved[1]` you find in `Context` correspond to `s0` and `s1`. Try tracing back to see where the address of the startup argument went too.

::: warning Don't turn the compiler's choice into a kernel convention
We're reading the ELF file we just built ourselves. Change an optimization option and the first ID might go in a different register or land on the stack. We'll still restore the entire user context. Don't leave out all the other registers just because we happened to see `s1` this time.
:::

## Printing the Numbers the User Program Actually Gets

If you've seen [the kernel's selection trace](./04-round-robin.md), you may already have seen the IDs on the serial port. But the kernel took those straight from `current.pid`. We still haven't seen what the user program actually received. Let's hear from the user program itself.

Once you've made the experimental copy in the next article, open `user/diagnostics/worker.cpp` in that copy. Find the first `Print(args)`. We've just written one letter and haven't had a chance to write `: running` yet. Insert these two statements right here. Do you think `GetPid` will get the right number this time?

```cpp
const char kNumber[] = {':', static_cast<char>('0' + GetPid()), '\0'};
Print(kNumber);
```

The kernel already has a perfectly good `Decimal`, so why are we doing arithmetic with the character `'0'`? We're compiling the user program now. The kernel function that prints characters through the firmware isn't linked in. All we have is a `Print` that outputs strings, but luckily our process IDs are single digits for now. We convert the ID to a digit character, put a colon before it, and follow it with a terminating zero. For a general process ID printing function you'd need another way to handle several digits. And if the call above returns a negative number, this won't print a number with a minus sign either.

Run the ordinary kernel in the copy and see what's appeared beside each letter:

```bash
cmake --build build-07 --target run
```

```text
A:1: running
B:2: running
A: resumed
B: resumed
all processes reaped, free pages: 256
```

The extra `:1` and `:2` here both came from the user program's own `Print`. If you're wondering why B still hasn't got a turn when A has already printed a letter and asked for its ID again, go back and count through the branches we just wrote. Neither `Write` nor `GetPid` changes A's running state. We have to wait for A to call `Yield` before the outer loop knows it's time to switch.

We deliberately put this little experiment after the disassembly because as soon as you add calls to `Main`, the compiler might change how it uses registers and the stack. Don't go hunting for instruction addresses printed before the change in the modified program. Once you've tried it, remove the two new statements from the copy and rebuild with the commands above. If you run the original tests with the extra IDs, the script can't find the `A: running` it wants in `A:1: running`. Don't mistake that for a broken scheduler.

## What If the Kernel Answers 1 Whoever Asks

We tried changing `kernel/core/dispatch.cpp` in the copy to have `kGetPid` put 1 in for everyone. This time A and B both got 1 on the first request. When they came back after yielding the processor, they still got 1 on the second. Which check in `worker` could catch that?

Once we've [connected exit and reaping](./06-reap.md), you can repeat this experiment in the separate copy from the next article. Find the `kGetPid` branch and change only the line that fills in the caller's return value to this:

```cpp
args.first = 1;
```

We ran `check` with the deliberately broken kernel. Believe it or not, here's what CTest 4.5.2 reported:

```text
100% tests passed out of 6
```

With CMake 3.28.3 you'll also see `0 tests failed` in the summary line. How did all six tests pass? We really did assign different IDs to the two runs in the process table, and the host tests check the process table. But `worker` only requires the ID it gets to be positive and the same both times. It hasn't seen the other process's answer, so of course it doesn't know the kernel reported the same ID to both of them.

How can we catch this mistake? In the copy, add a check specific to this fixed startup order. The process that gets argument B must also get ID 2. We won't write the correspondence between letters and IDs into the general-purpose `worker`. Next time you might just want B to go first. When you've tried it, remove the extra check for B and restore the assignment in `kGetPid`:

```cpp
args.first = caller.pid;
```

<ReferenceCard title="References">
<ReferenceItem :id="1" author="cppreference" title="Logical operators" url="https://en.cppreference.com/w/cpp/language/operator_logical.html" />
<ReferenceItem :id="2" author="RISC-V International" title="RV32I Base Integer Instruction Set: Control Transfer Instructions" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/rv32.html" />
</ReferenceCard>
