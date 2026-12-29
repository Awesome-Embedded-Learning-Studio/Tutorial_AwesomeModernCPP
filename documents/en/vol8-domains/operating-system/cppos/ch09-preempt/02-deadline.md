---
title: "Getting the CPU to Notify the Kernel in Ten Milliseconds"
description: "We read the timer frequency from OpenSBI's boot messages, write the RV64 time read and SBI TIME call, and check the absolute deadline for a time slice."
chapter: 9
order: 2
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch09-preempt/02-deadline.md
  source_hash: d1160943f47464a7e037614eed65f1c7c2f498cf7d54314d98190f293fe06372
  translated_at: '2026-12-29T06:12:37+00:00'
  engine: anthropic
  token_count: 3436
---

# Getting the CPU to Notify the Kernel in Ten Milliseconds

Last time we [added a Yield to the loop](./01-busy.md). We even did a little arithmetic in the condition to give up the CPU only when `i` reached half the loop bound. Suppose I change the bound from a hundred million to a billion. How many more iterations will we have to run just to reach that halfway point? With a program we've never seen, we don't even know how many iterations it has. We can't expect the kernel to go through every program inspecting its loops, can we?

Let's ask a different question. It's time for `busy` to run, and we plan to give it ten milliseconds. If it's still computing after ten milliseconds, can the CPU let the kernel know? That would give the kernel a chance to save the work in progress and pick another program to run. We call the stretch of time we give a process a time slice.

Scroll back towards the start of the serial log we saved last time. Every time we boot, we're in a hurry to see the lines we printed ourselves. OpenSBI has been printing the number we need this time for us all along.

## Which number on the boot screen tells us about time

Go back to the terminal. We'll work in the original `mine` as before. If you didn't save the serial log, rerun [the QEMU command with tee from last time](./01-busy.md).

```bash
cd ~/cppos-lab/mine
grep -aE 'Platform Timer Device|Runtime SBI Version|Standard SBI Extensions' build-09/coop.log
```

I saw these lines on QEMU's `virt` machine. If you're using a different firmware version, the list of extensions and version numbers further down may differ.

```text
Platform Timer Device       : aclint-mtimer @ 10000000Hz
Runtime SBI Version         : 3.0
Standard SBI Extensions     : time,rfnc,ipi,base,hsm,srst,pmu,dbcn,fwft,legacy,dbtr,sse
```

Look at the `10000000Hz` at the end of the first line. That 10 MHz means the timer advances ten million steps per second. We'll call each step a tick. If the timer reading goes from 31 to 41, a difference of ten ticks, one microsecond has elapsed. How many instructions did the CPU execute in that time? The difference in timer readings alone can't tell us.

I'd like to give `busy` ten milliseconds. How many of those fit into the thousand milliseconds in a second? A hundred, as a quick calculation shows. Divide our ten million by a hundred and we know the timer advances a hundred thousand ticks in ten milliseconds. There are two numbers here that are easy to mix up: the timer frequency the platform gives us, and the number of pieces we plan to divide a second into. To try a twenty-millisecond time slice, change a hundred to fifty. Don't change the platform frequency too.

Create `kernel/drivers/timer_config.h` and put that conversion in it. We gave the page size a configuration file of its own before. This time we'll keep the numbers for our lab board together too, so we'll know where to look when we switch platforms.

```cpp
#pragma once

#include <stdint.h>

namespace timer {
inline constexpr uint64_t kTicksPerSecond  = 10'000'000;
inline constexpr uint64_t kSlicesPerSecond = 100;
static_assert(kSlicesPerSecond > 0 && kSlicesPerSecond <= kTicksPerSecond);
inline constexpr uint64_t kSliceTicks = kTicksPerSecond / kSlicesPerSecond;
}
```

Suppose our fingers slip and we add a few extra digits to `kSlicesPerSecond`. If the integer quotient doesn't amount to even one tick, when are we going to schedule the next interrupt? That's why I added a `static_assert` here. A zero denominator or a time slice shorter than a tick should give us a compile-time error. Dividing a second into three parts would pass this check, though. Integer division discards the remainder, so the three parts together would fall one tick short of a second.

Don't let the name `kSlicesPerSecond` make you think the kernel must schedule exactly a hundred times a second. The `mark` from the last article printed one line and exited. Would we have to wait for the rest of its time to run out before running anything else? We're specifying how much time we're prepared to give it this time. When it comes back of its own accord depends on what the program does.

## A hundred thousand ticks from now starts with a reading

When we requested shutdown at Station 1, we passed OpenSBI a service number for shutting down. The `time` on the third line of my output is another service OpenSBI provides. This time we'll use SBI TIME. Take a look at the parameter for `sbi_set_timer` in the specification. It says `stime_value is in absolute time`. The firmware wants us to tell it what reading the timer should reach before it notifies the kernel. <RefLink :id="1" preview="The SBI TIME extension ID, function ID, and absolute time argument." />

Suppose the reading this time is `2'300'000`. Pass `100'000` to the firmware as is, and it understands “let me know when you reach a hundred thousand.” But a hundred thousand is long past! We should tell it `2'400'000`. The next time we switch processes, the timer will have moved on again, so we'll need another reading.

Where do we read “now”? RISC-V gives us a register called `time`, and `rdtime` reads it. We're using RV64, so we get the whole 64-bit value in one go. Later, in the instruction manual, you'll see the similarly named `rdcycle` and `rdinstret`. The former reads the cycle count and the latter the count of retired instructions. We're giving the firmware a point in time, so we'll use `rdtime` here. <RefLink :id="2" preview="RDTIME, RDCYCLE, and RDINSTRET in Zicntr." />

Open `kernel/device/rv64/cpu.S` and find the existing `EnvironmentCall`. Insert these two blocks after it returns, leaving the following `WaitForInterrupt` in place. Don't miss the `.global` line for either new function.

```asm
.section .text.ReadTime,"ax"
.global ReadTime
ReadTime:
    rdtime a0
    ret

.section .text.EnableInterrupt,"ax"
.global EnableInterrupt
EnableInterrupt:
    csrs sie, a0
    ret
```

In the first block we write a value to `a0` and immediately return. Think of an ordinary C++ function. The return value the caller wants is precisely the reading we put into `a0`. In the second block the direction is reversed. This time `a0` holds an argument the caller passed in, asking the assembly to set the corresponding bits in `sie` to one.

Look at the name `sie`. The `s` stands for Supervisor mode, and `ie` means interrupt enable. We need to enable a class of interrupts before the CPU can hand requests of that class to Supervisor mode. Notice that we've written `csrs` here. It sets the bits indicated by the number we pass and leaves the rest alone. If we used `csrw` as we did for `satp`, we'd rewrite the entire register. <RefLink :id="3" preview="The bit-setting operation of CSRRS and the CSRS shorthand." />

## Same ecall, different register contents

Open `cpu.hpp` in the same directory. I've put the revised file below so you can add to the original as you follow along. Look at the service number this time. It takes a full eight hexadecimal digits. The `uint8_t` we originally used for `Service` has only one byte, so it won't fit. We'll switch to `uint32_t`.

```cpp
#pragma once

#include <stdint.h>

#include "kernel/abi/syscall.hpp"

namespace rv64 {
inline constexpr uintptr_t kUserEcall      = 8;
inline constexpr uintptr_t kEcallBytes     = 4;
inline constexpr uintptr_t kTimerCause     = 5;
inline constexpr uintptr_t kInterruptBit   = 1ULL << 63U;
inline constexpr uintptr_t kTimerInterrupt = kInterruptBit | kTimerCause;

enum class Service : uint32_t {
    kPutChar  = 1,
    kShutdown = 8,
    kTime     = 0x54494d45,
};

extern "C" uint64_t ReadTime();
extern "C" void     WaitForInterrupt();
extern "C" void     EnableInterrupt(uintptr_t mask);

namespace detail {
extern "C" long EnvironmentCall(uintptr_t first, uintptr_t second, uintptr_t third,
                                uintptr_t number);
}

inline long Invoke(Call call, uintptr_t first = 0, uintptr_t second = 0, uintptr_t third = 0) {
    return detail::EnvironmentCall(first, second, third, static_cast<uintptr_t>(call));
}

inline long Firmware(Service service, uintptr_t value = 0) {
    return detail::EnvironmentCall(value, 0, 0, static_cast<uintptr_t>(service));
}

inline void EnableTimer() {
    EnableInterrupt(1ULL << kTimerCause);
}
}
```

Write the value of `kTime` out in bytes as `54 49 4d 45` and look up the corresponding letters in an ASCII table. They spell `TIME` exactly. The SBI interface we're using this time needs the extension ID in `a7` and the function ID within that extension in `a6`. The function ID for setting the timer happens to be zero. Reread our original `EnvironmentCall` and you'll see why that works out nicely. <RefLink :id="4" preview="The SBI conventions for passing arguments in registers and returning an error code in a0." />

```asm
EnvironmentCall:
    mv a7, a3
    li a6, 0
    ecall
    ret
```

Follow the `value` argument of `Firmware`. It's first in line by the time we reach `EnvironmentCall`, so the absolute deadline goes into `a0`. We put the extension ID last. It arrives in `a3`, then `mv` moves it to `a7`. Look at the `li` right after that. We've been setting `a6` to zero all along. The legacy serial service didn't need it, but it happens to be just right this time. If we come across a service with a nonzero function ID later, we'll need to pass that number separately.

Now look at `EnableTimer`. The number we give `EnableInterrupt` is `1ULL << 5`, or `0x20` in hexadecimal, just what we want. The enable bit for Supervisor timer interrupts is bit 5 of `sie`, so all we need to do is set bit 5. What's `kTimerInterrupt` at the top of the file for, then? When we [identify the interrupt cause in the next article](./03-interrupt.md), we'll compare it with the value in `scause`. Don't pass it as the argument to enable the interrupt. <RefLink :id="5" preview="The Supervisor interrupt-enable register sie and cause register scause." />

## Write a function to start timing

Go back to `kernel/drivers` and create `timer.hpp`. All the scheduler outside needs to know is that it's time to start the clock for this slice. We'll leave the details of which register to read and how to talk to the firmware to `timer.cpp`.

```cpp
#pragma once

void StartSlice();
```

Next, create `timer.cpp` alongside it. Let's put in the addition we just worked out on paper. Here's the entire file.

```cpp
#include "kernel/drivers/timer.hpp"

#include "kernel/device/rv64/cpu.hpp"
#include "kernel/drivers/console.hpp"
#include "kernel/drivers/timer_config.h"

void StartSlice() {
    const auto kDeadline = rv64::ReadTime() + timer::kSliceTicks;
    Require(rv64::Firmware(rv64::Service::kTime, kDeadline) == 0, "SBI TIME");
    rv64::EnableTimer();
}
```

Notice that as soon as we've handed the deadline to the firmware, we check the return value. That zero means the firmware accepted our request. It doesn't say ten milliseconds have passed. If `Firmware` insisted on waiting the full ten milliseconds before returning, wouldn't our chosen program run out of time before it had executed a single instruction? We need it to return promptly so we can enable timer interrupts and get on with running the user program we picked.

What about the pending interrupt if the previous time slice has already expired? Go back to the description of SBI TIME. When we set the deadline to a time in the future, the firmware must clear the pending timer interrupt. Each time we schedule a new point in the future, we also take care of the previous expiration. But the firmware only schedules the next one for us. We still have to schedule each one after that ourselves.

::: warning
Don't call `StartSlice` in `run_slice` just yet. The Station 8 code recognizes a user `ecall`, but we haven't written a branch for timer interrupts. If we let interrupts in now, our old `Require` will report `unexpected user trap` as soon as a time slice runs out.
:::

## Check the compiled function before we use it

Open `cmake/rv64.cmake` and find the section listing the kernel sources. It starts with `add_executable(${kernel}`. Don't edit the user program list from last time by mistake. Compare it with the lines below. We're only adding one line after `output.cpp` to build the `timer.cpp` we just wrote.

```cmake
        kernel/core/dispatch.cpp
        kernel/drivers/console.cpp
        kernel/drivers/output.cpp
        kernel/drivers/timer.cpp
        kernel/memory/page_access.cpp)
```

Rebuild the kernel and look directly at the object files before linking. If you go looking in `kernel.elf`, we gave the linker `--gc-sections`, so it may well have removed the unused functions already.

```bash
cd ~/cppos-lab/mine
cmake --build build-09 --target kernel
llvm-objdump -d --no-show-raw-insn build-09/CMakeFiles/kernel.dir/kernel/device/rv64/cpu.S.o
llvm-objdump -drC --no-show-raw-insn build-09/CMakeFiles/kernel.dir/kernel/drivers/timer.cpp.o
```

Look for `rdtime a0` and `csrs sie, a0` in the first output. We've added `-r` for the second one so that even before the linker has filled in the function addresses, the names alongside tell us who the compiler wants to call. I found these lines starting at `ReadTime`.

```text
0000000000000004:  R_RISCV_CALL_PLT ReadTime
       8:       jalr    ra <StartSlice()+0x4>
       c:       lui     a1, 0x18
       e:       addi    a1, a1, 0x6a0
      12:       add     a0, a0, a1
```

We agreed to add a hundred thousand. How come there's no `100000` in sight? Let's do the arithmetic in the terminal. `lui` puts `0x18` up high with zeros in the low twelve bits, then `addi` adds `0x6a0`.

```bash
printf '%d\n' "$(( (0x18 << 12) + 0x6a0 ))"
```

Now you should see `100000`. Look at the two source operands of `add`. One is `a0`, returned by `ReadTime`, and the other is the `a1` we just worked out. So far we can check the instructions the compiler generated. The firmware hasn't received a request from us yet.

## Print both the current reading and the deadline we have in mind

I picked `2'300'000` out of the air for that example. Once we've booted and actually picked `busy`, how far has the timer advanced? Make a copy of the project we just finished. This time we won't call `StartSlice`. We'll take just the line that calculates the deadline and use the print functions from the last station to look at the numbers on both sides of the addition.

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/read-clock && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/read-clock/
cd ~/cppos-lab/lab/read-clock
pwd
```

Make sure you're editing the files in `lab/read-clock`. If you've used that directory already, choose another name before you start. The file already includes `cpu.hpp` and `console.hpp` at the top. Add this line below the one that includes `output.hpp`:

```cpp
#include "kernel/drivers/timer_config.h"
```

Find the definition of `Kernel::run_slice` and put the following lines at the start of the function, above the existing `while`.

```cpp
    const auto kNow = rv64::ReadTime();
    Print(current.name);
    Print(" now=");
    Decimal(kNow);
    Print(" deadline=");
    Decimal(kNow + timer::kSliceTicks);
    Print("\n");
```

Why do I save the reading separately? If all you want is the current reading, you can save yourself a variable by writing this:

```cpp
Decimal(rv64::ReadTime());
```

But if you read the timer again after printing and use that second reading to calculate the deadline, the starting point has changed. Subtract the first reading from the deadline now and you'll get not just those hundred thousand ticks but also the time it took to write the characters to the serial console in between.

```bash
cmake -S . -B build-09 -G Ninja -DBUILD_TESTING=ON
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tail -n 10
```

I've kept the lines starting at `test` below. Your system may take a different amount of time to boot. Just compare the difference between the two numbers on each line, then see how the readings change from one line to the next.

```text
test now=447102 deadline=547102
busy now=449954 deadline=549954
busy: begin
busy: end
mark now=12451400 deadline=12551400
mark: running
test now=12452761 deadline=12552761
test: both children exited
parent now=12454331 deadline=12554331
all processes reaped, free pages: 256
```

Look at the line for `test`. If it used the full ten milliseconds, the timer should reach `547102`. Yet the next line reads only `449954`, and we're already working out the time for `busy`. That's because `test` called `Wait` itself, so the kernel could give the CPU to another process early. If we kept the original `547102` now, we'd be giving `busy` the time `test` had left over. We want to give a process the full ten milliseconds every time we pick it, so we start counting again from `449954`.

Look further down. If we already worked out `549954`, how come `mark` didn't get a turn until `12451400`? Because all I did was print that number. I never told the firmware when to notify the kernel. Take the two readings from when we picked `mark` and `busy` and work out the difference in ticks in the terminal:

```bash
echo $((12451400 - 449954))
```

I got `12001446` ticks. At ten million ticks per second, more than a second of simulated time has gone by. That includes the time spent printing and handling the exit. We can't attribute it all to the loop itself.

While we're here, look at the later `test` line. After all that time asleep in `Wait`, the parent wakes up with the same process ID. But the `deadline` next to it has changed from `547102` to `12552761`. The old deadline is long past, so of course we can't use it to limit this run. Look in the definition of `Process`. We've deliberately left out any member that permanently stores a deadline for each process. Right now we have just one CPU and one running process. When another process gets a turn, we can simply schedule a different time for that CPU.

Count the prints on the screen and you'll notice something else. `busy` clearly printed twice, so why is there only one `busy now=`? Go back to `run_slice` in the copy and see whether the line that prints the name is inside or outside the `while`:

```cpp
Print(current.name);
```

We only print the name once each time we enter `run_slice`, but we can go in and out of user mode repeatedly inside the `while`. After writing the opening line, `busy` is still the running process. We go around again from the `while`, never passing the line that prints the name.

That's also why I wanted you to read the time here. Move the print inside the loop just before `RunUser` and you'll see a reading every time we return to user mode instead. Only a loop condition separates the two positions. But giving a process time once per scheduling decision and giving it fresh time after every system call have quite different effects. When we hook up the timer in the next article, try comparing the output we just saw with the code.

Type `cd ~/cppos-lab/mine` to go back to the original project. Leave the prints in the copy. In the next article we'll go back to [the assembly that brings us back from user mode](./03-interrupt.md), recognize the new reason for returning, and then call the `StartSlice` we just wrote.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="RISC-V International" title="SBI v3.0: Timer Extension" url="https://docs.riscv.org/reference/sbi/v3.0/ext-time.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Zicntr and Zihpm Extensions for Counters" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/counters.html" />
<ReferenceItem :id="3" author="RISC-V International" title="Zicsr Extension for Control and Status Register Instructions" url="https://docs.riscv.org/reference/isa/v20260120/unpriv/zicsr.html" />
<ReferenceItem :id="4" author="RISC-V International" title="SBI v3.0: Binary Encoding" url="https://docs.riscv.org/reference/sbi/v3.0/binary-encoding.html" />
<ReferenceItem :id="5" author="RISC-V International" title="Supervisor-Level ISA, Version 1.13" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
</ReferenceCard>
