---
title: "Which Process Gets the K You Type"
description: "We'll add a blocking Read for user programs to the kernel from Station 11 and have the scheduler poll the OpenSBI serial console so we can keep waiting when there's nothing to read."
chapter: 12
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
  source: documents/vol8-domains/operating-system/cppos/ch12-shell/01-read.md
  source_hash: 78aeb334ffedb1a833623777ab8fed83e36956640c001a869d17b7696748446e
  translated_at: '2026-12-29T06:21:54+00:00'
  engine: anthropic
  token_count: 2904
---

# Which Process Gets the K You Type

[Last time we checked whether a failed save could damage an existing file](../ch11-files/07-preserve.md), we wrote `run_child("write", "note hello from RAM")` in `parent`. Now I'd like to change one word. Could you wait until `file round-trip ok` comes up on the screen and then type `hi` to replace `hello`?

I'm afraid QEMU will have exited before we can even get our hands on the keyboard. And even if you're quick enough, which line of the program is going to take the characters you type? We've been writing to the serial port all this time and haven't once read a character coming in from it.

I'd like to try a little experiment. Once we boot and see `"key> "`, deliberately leave it hanging for a few seconds. Then type just one uppercase `K` and see whether `got: K` comes up on the screen before you've even touched Enter. Fetching one byte saves us even the array for storing a string, but to get the program to wait quietly for those few seconds, we'll have to go back and change the scheduling loop from Station 9.

## Reading One Byte When There's Nothing on the Serial Port Yet

Open a Linux terminal and return to the C++23 project as you left it at the end of Station 11. Once all eight existing tests pass, open `kernel/device/rv64/cpu.hpp`. We'll start with the firmware interface we used at Station 1.

```bash
cd ~/cppos-lab/mine
pwd
cmake --build build-11 --target check
```

Find `enum class Service` and add `kGetChar` after `kPutChar`, which prints a single character. We'll keep the original numbers for the timer and shutdown. Compare your changes with this when you're done.

```cpp
enum class Service : uint32_t {
    kPutChar  = 1,
    kGetChar  = 2,
    kShutdown = 8,
    kTime     = 0x54494d45,
};
```

Next open `kernel/drivers/console.hpp` and declare `long ReadConsole();` at the end of the file. Then open `console.cpp` in the same directory and write the following function after the closing brace of `Shutdown`.

```cpp
long ReadConsole() {
    return rv64::Firmware(rv64::Service::kGetChar);
}
```

Why use a `long` to read just one byte? Look at Console Getchar, number `0x02` in legacy SBI. On success we get the byte we read. Only on failure do we get `-1`. If I reserved zero for the latter case, where would we put a byte you actually sent with the value zero? So the return value needs room for that `-1` outside the range of a byte too. <RefLink :id="1" preview="Section 5.1.3 of SBI v3.0 specifies that a successful read returns the byte and a failed read returns -1." />

Remember the `-1` we reserved for `Wait` at Station 8? When the parent got that, it knew something had gone wrong with the wait. But in this experiment the firmware also gives us a `-1` when you haven't pressed a key yet. The number alone doesn't tell us why we didn't get a byte this time. If we made the user program keep entering the kernel to ask whether there's new input, who knows how many trips the processor would make between user mode and the kernel in just a few seconds away from the keyboard?

I want the user program to call `Read()` just once and only come out of the function when it has a byte. We'll pause the calling process and let it resume once there's input. That's what we mean by a blocking read here. As for `ReadConsole()`, which the kernel uses to ask the firmware, it comes right back after asking whether there's a character available at that moment.

::: warning
Both versions of OpenSBI we use in the experiments still provide the legacy console service, but RISC-V has deprecated it. If you change firmware, check that it still supports this service. Our kernel can't yet tell the difference between a device that never gets input and firmware that never gives us a character. A stationary cursor alone won't tell you the cause.
:::

## Keeping the User Program Inside Read

Open `kernel/abi/syscall.hpp` and add `kRead = 11,` between `kSave = 10,` and `kInvalid` in `Call`. Didn't we just put in a 2? How did it turn into 11 here? The system call number we've assigned for user programs is 11. The number the kernel uses to get a character from the firmware is 2 in `Service`.

Add `long Read();` after the declaration of `Write` in `user/runtime/runtime.hpp`. Then in `runtime.cpp` in the same directory, write this function immediately below `Write`.

```cpp
long Read() {
    return rv64::Invoke(Call::kRead);
}
```

Last time we read a file with `Load`, we had to give the kernel both the address of the buffer and its size. This time all we pass is a call number. Where does the byte we read go? Remember the `a0` we used to get a process ID from `GetPid()`? It can certainly hold one byte too. We've saved ourselves the trouble of checking a user buffer, but if you type `hello`, we'll have to enter the kernel five times just to read those five letters.

Open `kernel/process/process.hpp` and add `kReading,` after `kZombie,` in `State`. We also need `Kernel` to be able to ask whether the process table has anyone waiting to read from the serial port, so declare `[[nodiscard]] Process* reader();` below the public member `entries()` in `Processes`. Don't put it under `private:`.

There's one more spot I'd like to remind you of. The `ShowTasks` we wrote in `kernel/fs/files.cpp` uses the state value directly as an index to look up a name. If you only add the enumerator, the first time `ps` actually comes across a process reading input, it'll read past the end of the array. Add `reading` to the end of `kStates` too.

```cpp
    constexpr const char* kStates[] = {"free", "ready", "running", "waiting", "zombie", "reading"};
```

You might be tempted to reuse `kWaiting`. Take a look at `Processes::finish`. The parent is waiting for the exit code of a particular child, so when a child finishes we have to check `waiting_for` too. If serial input could wake up a parent like that and your `K` happened to go to a parent waiting for `cat`, it would think `cat` had returned 75.

## Completing One System Call in Two Stages

Open `kernel/core/dispatch.cpp` and insert these lines before `case Call::kInvalid:` in `Kernel::system_call`. Keep the `return` at the end of the existing `kSave` branch.

```cpp
    case Call::kRead:
        caller.state = State::kReading;
        return;
```

We're returning already? Look where that `return` takes us. We're still in `run_slice` in the kernel, but `caller` has changed from `kRunning` to `kReading`, so the surrounding `while` ends here. We won't enter `RunUser` again on this trip. The next time we restore the user registers, the processor can pick up at the instruction after `ecall` because we already added four to `caller.context.pc` before entering the `switch`.

How do we finish the other half? Go to `kernel/process/process.cpp` and write the `reader()` we just declared immediately after the definition of `Processes::next()`.

```cpp
Process* Processes::reader() {
    for (size_t i = 0; i < slots_.size(); ++i) {
        auto& slot = slots_[(cursor_ + i) % slots_.size()];
        if (slot.state == State::kReading) {
            return &slot;
        }
    }
    return nullptr;
}
```

Looks a lot like `next`, doesn't it? But see if you can find a line that changes `cursor_`. We're just borrowing the starting point of the round-robin scheduler to look around the table once. Even if we find a process reading from the serial port, how can we run it before we've even got the byte? As long as neither the process table nor the cursor changes, asking twice in a row will find the same process.

Add `void poll_console();` below the declaration of `run_slice` in `kernel/core/dispatch.hpp`. Then go back to `dispatch.cpp` and add its implementation before `Kernel::run`.

```cpp
void Kernel::poll_console() {
    if (auto* reader = tasks_.reader()) {
        const long kByte = ReadConsole();
        if (kByte >= 0) {
            reader->context.args.first = kByte;
            reader->state              = State::kReady;
        }
    }
}
```

Read inward from the outer `if`. If nobody's waiting to read, we don't even ask the firmware. If we took a byte in advance, where would we store it? Even once we've found a process waiting to read, there's still the inner `if` to consider. If the firmware gives us `-1`, we leave the process in `kReading`. Only once we get a byte do we put the return value in the process's saved `a0` and change its state back to ready.

If we didn't get anything this time, when do we ask again? I'll put `poll_console` at the top of the scheduling loop. When we come back around, if `reader()` can still find a process waiting to read, we'll ask the firmware again. Repeatedly asking like this is called polling. Notice that `poll_console` fetches at most one byte per pass and gives it only to the process `reader()` found.

## No Ready Processes Doesn't Mean It's Time to Shut Down

Remember `while (auto* current = tasks_.next())` in `Kernel::run`? Suppose all we've started is a single `parent` and it happens to be waiting for you to type. Of course `next` can't find a ready process. The old loop would exit right here. When we checked next whether we'd reaped all the processes, the `kReading` left in the table would earn us an `unreaped process`. We haven't even had a chance to type yet.

Replace `Kernel::run` in `dispatch.cpp` with the following. The code that mounts programs at the beginning and checks the page count at the end is the same as last time. We're changing the loop in the middle that picks a process.

```cpp
void Kernel::run(const char* initial) {
    mount_programs();
    Require(
        tasks_.spawn(process::kNoParent, files_.find(initial), initial, "") == process::kInitPid,
        "initial process");
    for (;;) {
        poll_console();
        if (auto* current = tasks_.next()) {
            run_slice(*current);
        } else if (tasks_.reader()) {
            StartSlice();
            rv64::WaitForInterrupt();
        } else {
            break;
        }
    }
    for (const auto& slot : tasks_.entries()) {
        Require(slot.state == State::kFree, "unreaped process");
    }
    Require(Pages::self().available() == memory::kPageCount, "leaked frames");
    Print("all processes reaped, free pages: ");
    Decimal(Pages::self().available());
    Print("\n");
}
```

Trace one pass for `parent` on paper. It just called `Read`, and when we asked the serial port at the top of the loop, there was no character to read. `next()` can't find a process to run, yet `reader()` can still find `parent`. This is when we use `StartSlice` from Station 9 to set the timer for a point in the future. The `wfi` that follows gives the processor a chance to stop and wait a bit.

If you never press a key, does the processor have to wait forever? We just set the timer, and when the time comes its interrupt request can wake the processor. So even if you haven't typed a single character, we get another chance to ask the firmware. We haven't written an interrupt handler for the serial port.

When we [looked at the interrupt enable bits in Supervisor mode at Station 9](../ch09-preempt/03-interrupt.md), we deliberately left `sstatus.SIE` off. So how can we wait for an interrupt here? Pay attention to what RISC-V says about `wfi`. If the processor resumes execution, it doesn't necessarily enter the Supervisor-mode interrupt handler. As long as the corresponding interrupt source is enabled, its request can wake the processor when it arrives, even with the global switch still off. What's more, `wfi` may even be implemented as a no-op, so when we resume after `wfi` we still have to go back to the top of the loop and ask whether the serial port has sent a new byte. <RefLink :id="2" preview="How WFI wake-up conditions relate to global interrupt enables and when WFI may be implemented as a no-op." />

What if there's another process we can run? We'll go into `run_slice` and run it. When it yields the processor or uses up its time slice, we'll go back to the top of the loop and ask the serial port again. If you think one process calling a blocking `Read` brings the whole computer to a standstill, we'll have a chance to try that in a moment.

## Trying a Single K

We'll need `parent` for comparison later, so I'm going to replace it temporarily in an experimental copy. Back to the terminal. If you've used the lab directory before, pick another name.

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/one-key && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/one-key/
cd ~/cppos-lab/lab/one-key
pwd
```

Once you've checked that the path `pwd` prints ends in `lab/one-key`, replace the entire `parent.cpp` in the copy with the program below. We have just one byte in `kByte`, so we use `Write` to say explicitly that we're writing only one. If you gave its address to `Print`, where would it find a terminating zero?

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    Print("key> ");
    const long kInput = Read();
    if (kInput < 0) {
        return 1;
    }
    const char kByte = static_cast<char>(kInput);
    Print("got: ");
    Write(&kByte, 1);
    Print("\n");
    return 0;
}
```

This time we'll create `build-12` in the copy. Use the same configure command I did here.

```bash
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target run
```

Wait for `"key> "` before typing `K`. We haven't implemented echo yet, which means displaying the character you just typed, so on my screen the `K` appears only after `got:`.

```text
key> got: K
all processes reaped, free pages: 256
```

If you wait and wait but no character comes through, check that the terminal running QEMU still has focus and that `cmake/qemu.cmake` still uses `-serial stdio -monitor none`. We've connected the emulated serial port to the current process's standard input and output. Typing in another terminal window won't get through. To interrupt the experiment, press `Ctrl+C` in the terminal running `run`. <RefLink :id="3" preview="QEMU options for connecting a serial port to standard input and output." />

## Running ps Before We Press a Key

All we did just now was make `parent` wait a few seconds. If I put a loop inside `Read` that kept asking the firmware and only returned when there was a character, you'd still see `got: K`. How do we know we really gave the processor to another process?

Stay in `lab/one-key` and add a child to the `parent.cpp` we just wrote. Let's pick the `ps` we wrote a couple of stations ago. It can print the parent's state for us too. Replace everything from the start of `Main` through `const long kInput = Read();` with the following, leaving the checks and printing after the read alone.

```cpp
int Main([[maybe_unused]] const char* args) {
    const long kChild = Spawn("ps");
    if (kChild < 0) { return 1; }
    Print("key> \n");
    const long kInput = Read();
```

Finally, replace `return 0;` at the end of the function with `return Wait(kChild) == 0 ? 0 : 1;` so there's someone to collect the result once `ps` finishes printing. Notice that this time `Wait` comes after the read. Put it before `Read` and what `ps` should see is a parent waiting for its child.

This time we'll start QEMU directly.

```bash
cd ~/cppos-lab/lab/one-key
cmake --build build-12 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-12/kernel.elf
```

I used [the timing method from our comparison at Station 9](../ch09-preempt/04-round-robin.md) here in the hope that the few statements from `Spawn` to `Read` would finish in the same time slice. Don't type as soon as you see `key>` this time. Let's wait until `2 running ps` comes up before typing `K`.

```text
key>
pid state name
1 reading parent
2 running ps
got: K
all processes reaped, free pages: 256
```

Look at the line below `1 reading parent`. `ps` has already got the processor. If the kernel were still busy asking the serial port for input inside the `Read` branch, how could we see the process table before typing anything?

Think a little farther ahead. `ps` exits once it's printed the table, but `parent` is still waiting for you to press a key. Since the parent hasn't executed `Wait` yet, we have to keep the child's exit code in the table for the time being. Only once you type `K` and `parent` gets the byte will it reach the `Wait` at the end and collect the child's result.

If you pressed a key too early and there's already a character waiting at the serial port, `poll_console` may hand it over right away and you might not see `reading` in the table. Start it up again and this time wait until the process table appears before pressing a key. To try the original version that read just one character on its own, restore `parent.cpp` in the copy to the first complete program above.

Type `cd ~/cppos-lab/mine` to return to the original project. We don't need to bring back any changes from the copy. If you mistyped a character just now, the program probably exited with the wrong character before you could even reach Backspace. In the next article we'll [hold on to the characters until you press Enter](./02-line.md).

<ReferenceCard title="References">
<ReferenceItem :id="1" author="RISC-V International" title="SBI v3.0: Legacy Extensions" url="https://docs.riscv.org/reference/sbi/v3.0/ext-legacy.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Machine-Level ISA: Wait for Interrupt" url="https://docs.riscv.org/reference/isa/v20260120/priv/machine.html" />
<ReferenceItem :id="3" author="QEMU Project" title="System Emulation: Invocation" url="https://www.qemu.org/docs/master/system/invocation.html" />
</ReferenceCard>
