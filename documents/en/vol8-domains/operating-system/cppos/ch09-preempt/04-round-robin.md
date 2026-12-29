---
title: "It's mark's Turn: Where busy Resumes Computing"
description: "We compare serial logs with StartSlice on and off, follow the round-robin scheduler to mark, and match the addresses saved on three interrupts to the loop in busy."
chapter: 9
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
  source: documents/vol8-domains/operating-system/cppos/ch09-preempt/04-round-robin.md
  source_hash: 8625f0112be54cf7dcf722f01a8fba85ef6e65dc6093f7339179389a16b592c7
  translated_at: '2026-12-29T06:14:18+00:00'
  engine: anthropic
  token_count: 3555
---

# It's mark's Turn: Where busy Resumes Computing

Last time we [deliberately slowed the kernel down by twenty milliseconds](./03-interrupt.md), and `mark: running` did squeeze in between the two lines just as we hoped. But when I checked the address, the CPU had interrupted the `ret` on the way back from `Write`. That's interesting. We've had our eye on those hundred million iterations all this time, yet by the time `mark` printed, `busy` might not even have written the first number in the loop to the stack.

This time we'll use the original project, without last time's extra twenty-millisecond wait. Open `user/diagnostics/busy.cpp` and check whether the `Yield()` we added in the first article is still in the loop. If you haven't removed it yet, remember to take out the surrounding `if` too.

## Teach the test to recognize the order of these lines

Open a Linux terminal, use the `pwd` below to confirm we're back in `mine`, and open `test/boot.cmake`. Check `run_slice` in the original project too. It should already have `StartSlice()` at the beginning. The `inside write` and `timer, pc=` prints from last time stay in `lab/late-timer`.

```bash
cd ~/cppos-lab/mine
pwd
```

Find `set(expected` at the top and replace the old list with the one below. Keep all the lines that checked the parent's waits. You just need to add four lines after `wait: reaped once`.

```cmake
set(expected
    "child: running"
    "child: resumed"
    "wait: status 37"
    "hello from user"
    "wait: reaped once"
    "busy: begin"
    "mark: running"
    "busy: end"
    "test: both children exited"
    "all processes reaped, free pages: 256")
```

Look a few lines further down. After finding an `event` on the list, we call `string(SUBSTRING ...)` again. Look at where it starts taking the substring. It drops the text we just found along with everything before it, so the next search only looks at what's left. If `busy` wrote `end` early, by the time we find `mark` we've also dropped that earlier `end`. Want to guess which error the test will report when we look for `end` in the remaining serial log now?

```bash
cmake --build build-09 --target check
tail -n 10 build-09/kernel.elf.serial.log
```

I ran `host.pages` and `host.space`, then `host.elf` and `host.process`. We run the remaining two tests in QEMU, one with our regular kernel and the other with undefined behavior checks enabled too. With CTest 4.5.2 on Arch, here's what I saw at the end:

```text
100% tests passed out of 6
```

An older CTest such as 3.28.3 also prints the number of failures for the same result:

```text
100% tests passed, 0 tests failed out of 6
```

As long as all six tests ran and none failed, we can bring up the serial log from the regular kernel.

```text
child: running
child: resumed
wait: status 37
hello from user
wait: reaped once
busy: begin
mark: running
busy: end
test: both children exited
all processes reaped, free pages: 256
```

If you still have [the serial log from the first article](./01-busy.md), let's take the last five lines of that one too:

```bash
tail -n 5 build-09/coop.log
```

Look, `test` got two zeros in both runs, and the kernel reclaimed all 256 pages both times. Yet `mark` ran at a different point. If all we checked was how many pages were left at the end, we could remove the entire timer driver and this test wouldn't notice.

## Who let mark run first

Look back at the `if` we added in the last article. I didn't even mention `mark` by name. All it does is change the current process's state to `kReady` and then `return`. Who picked `mark`, then?

Open `kernel/core/dispatch.cpp` and find the loop in `Kernel::run`. That's where we called `run_slice` from. Let's see what happens after it returns.

```cpp
    while (auto* current = tasks_.next()) {
        run_slice(*current);
    }
```

On the next iteration we have to call `tasks_.next()` again. Open `kernel/process/process.cpp` and see how `Processes::next()` chooses. Back when we wrote this code at Station 7, processes called `Yield` to give up the CPU themselves. Now a timer tells them to stop, and we don't have to change a single line here.

```cpp
Process* Processes::next() {
    for (size_t i = 0; i < slots_.size(); ++i) {
        auto& slot = slots_[cursor_];
        cursor_    = (cursor_ + 1) % slots_.size();
        if (slot.state == State::kReady) {
            slot.state = State::kRunning;
            return &slot;
        }
    }
    return nullptr;
}
```

Let's count through the normal boot sequence this time. `parent` occupies the slot at index 0. The slots `worker` and `hello` used have both been given back. Since `spawn` always looks for a free slot from the start of the array, `test` takes index 1 next, then `busy` and `mark` take 2 and 3. Don't confuse these indices with process IDs. Two processes have already exited. We can reuse the slots they freed, but the IDs we hand out keep going up.

When we picked `busy`, we took a reference to the slot at index 2, and immediately afterwards `cursor_` moved on to 3. Notice that at this point we haven't even executed the `if` below. When time runs out, we set index 2 back to ready, but the next call to `next()` starts looking at 3, where `cursor_` left off. `mark` is already there waiting. Naturally, it's up next.

Click “Next” until you reach “mark exits” and check the states of `busy` and `mark`. Then check “Control experiment: disable timer preemption” and go through it again from the start. Has the order of exit changed?

<CpposTaskWalk scene="timer" />

Uncheck the box and look at the step where `mark` exits again. The parent `test` is already waiting, so why is `mark` a zombie? Remember, the ID `test` is waiting for is that of `busy`. We compared `waiting_for` in `finish` and found that the parent was waiting for someone else. All we can do is keep the exit code of `mark` until `test` calls `Wait(kMark)` to collect it. If any child could wake `test` by exiting, all that work we did to wait by ID would be wasted.

We keep searching from index 4, wrapping back to 0 at the end of the process table. Remember who `parent` is waiting for? It wants the result of `test`, and `test` in turn is waiting for `busy`, so it's index 2 we find this time. Even if time runs out again later, `mark` has already exited. Send `next()` around the table again and the only process it can pick is `busy`. That's our round-robin scheduling. Each search starts just past the last slot we picked, and one full trip around includes the slot we picked last time too.

When we say the timer can preempt a user program, we mean the kernel can stop it when time runs out and choose again from the ready processes even if the program hasn't yielded the CPU itself. Does the next turn have to go to a different program? As we just saw, if only `busy` is ready, we have to pick it again. The demo leaves out the time slices where `busy` runs alone. I'd like you to print a few of them.

## Find the instruction where the loop was interrupted

Make a fresh copy. Don't reuse that slow `Write` from last time. We'll leave `busy` alone this time and record the user process's name and the registers we just saved only after the kernel has recognized a timer interrupt. If you've used `timer-pc` before, choose another name.

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/timer-pc && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/timer-pc/
cd ~/cppos-lab/lab/timer-pc
pwd
```

Find `Kernel::run_slice` in the copy and make sure you're in the timer interrupt branch. We want to take the sample before it sets the process back to ready:

```cpp
        if (kTrap.cause == rv64::kTimerInterrupt) {
            // Insert the sampling code below here
            current.state = State::kReady;
            return;
        }
```

We'll use a static local variable to count how many times we've printed. When we leave the function and come back, we'll keep counting from where we left off.

```cpp
            static unsigned samples = 0;
            if (samples < 3) {
                ++samples;
                Print(current.name);
                Print(" cause=");
                Decimal(kTrap.cause);
                Print(" pc=");
                Decimal(current.context.pc);
                Print(" a0=");
                Decimal(current.context.args.first);
                Print("\n");
            }
```

Look at the final `Decimal`. To find `a0` among the user program's registers, we need `args.first` in `Context`. The kernel itself has already called several functions by now. The `a0` it's using is no longer the number the user had a moment ago.

```bash
cmake -S . -B build-09 -G Ninja -DBUILD_TESTING=ON
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tail -n 8
```

```text
busy: begin
busy cause=9223372036854775813 pc=65698 a0=831442
mark: running
busy cause=9223372036854775813 pc=65698 a0=1664641
busy cause=9223372036854775813 pc=65698 a0=2497840
busy: end
test: both children exited
all processes reaped, free pages: 256
```

That's quite a number! Every time I see an interrupt cause in decimal, I have to ask the terminal to turn it into hex I can read. Fill in the `cause` and `pc` from your first record in the following command, then check the `busy.elf` built in that same copy.

```bash
printf '0x%x 0x%x\n' 9223372036854775813 65698
llvm-objdump -d --no-show-raw-insn build-09/kernel-programs/busy.elf | tail -n 24
```

```text
0x8000000000000005 0x100a2
```

The first number is exactly the timer interrupt cause we wrote in `cpu.hpp`. The address that follows lands on the `bne` from the first article. Let's look back two instructions.

```text
1009e:       sw      a0, 0x4(sp)
100a0:       addiw   a0, a0, 0x1
100a2:       bne     a0, a1, 0x1009e <.text+0x9e>
```

In the first record, `a0` is `831442`. We've just written a number to the stack and incremented the register. Next comes the comparison. So `progress` on the stack is still one behind the register at this point. The value we just wrote was `831441`. If I reported how many iterations we'd done from `a0` without looking at the address, I could easily get even the question of whether we'd finished this iteration wrong.

Next, after `mark` has printed, we see a larger number at the same branch. Now you can explain why we can't just clear `a0` to zero or add four to `pc` when time runs out. Look at that disassembly. Add four to `0x100a2` and we get `0x100a6`. We've skipped the very test for branching back, and the program goes straight out of the loop.

::: warning
Identify the registers from your own disassembly. With another compiler the counter might not be in `a0`, and the interrupt might not land on `bne` all three times. We've added prints to the kernel to observe it, which changes the timing from then on too. These numbers only tell us where this particular run got to. They don't tell us how many iterations every time slice must fit.
:::

## Does doubling the time slice double the count exactly

We're still in the `lab/timer-pc` copy, and we've conveniently printed the register values too. I'd like you to change the time we calculated in the second article. Remember the two numbers in `timer_config.h`? Which one would you multiply by two?

If you remember that the platform sets the number of timer ticks per second, that leaves only `kSlicesPerSecond` to change. But this is the number of slices we divide a second into. To make each slice twice as long, we actually have to divide the original hundred by two. Open `kernel/drivers/timer_config.h`. Change `kSlicesPerSecond` to `50`, keep the original `kTicksPerSecond`, and repeat the experiment we just ran.

```bash
cd ~/cppos-lab/lab/timer-pc
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tail -n 8
```

```text
busy: begin
busy cause=9223372036854775813 pc=65694 a0=1664775
mark: running
busy cause=9223372036854775813 pc=65698 a0=3331316
busy cause=9223372036854775813 pc=65694 a0=4997848
busy: end
test: both children exited
all processes reaped, free pages: 256
```

What we've changed is the time slice we give out at each scheduling decision. Look at `StartSlice()` at the start of `run_slice`. Whether we pick `test` or `busy`, this time we calculate the deadline using twenty milliseconds. If the process blocks or exits partway through, of course it won't use all twenty milliseconds.

All three records I got this time came from `busy`. Look, even the address where we stopped the first time has changed. Type `printf '0x%x\n' 65694` and we get `0x1009e` this time. Scroll up and we're right back at `sw`. Before, the interrupt came after the increment with the `bne` comparison up next. Now we've finished the comparison and just jumped back, ready to write the new number to the stack.

Compare the first number printed for each of the two time slice lengths. Double the original `831442` in `a0` and we'd expect `1662884`, but this time we saw `1664775`. It looks like we got a little more done, and the difference is more than an iteration or two. Look one line further down in the ten-millisecond experiment. By the second interrupt the cumulative count was `1664641`, much closer to what we saw this time at twenty milliseconds.

Our original slices were both ten milliseconds, so why did we get less done in the first one? Think about the first turn for `busy`. Can we execute `sw` in the loop the moment `StartSlice` reads the time? We still have to enter the user program, work out the length of the opening string, and wait for `Write` to finish printing before we get there. But the second time `busy` gets a turn, we resume from the saved `pc`. We don't even have to go through the start of `Main` again. Simply multiplying the first number by two would effectively deduct the time spent printing that opening message twice.

All I can tell from the code here is that the two runs took different paths. We haven't timed each function separately. If you tried to convert that difference of over a thousand iterations into a time per character written to the serial port, you'd be including time spent switching page tables and restoring registers too. To measure the cost of the serial write, we'd have to move the timer reads to just before and after the actual write.

There's a practical issue too. If we let `busy` compute for twenty milliseconds at a stretch, `mark` waits longer to print. But if we make the time slice very short, `busy` still has just as many iterations to do, so we have to go in and out of the kernel more often. Even if `busy` is the only runnable process left and we pick it all over again after a full pass, we've already spent instructions saving and restoring registers. I picked ten milliseconds here to make the experiment convenient. If you ask me what length works best, that depends on which program you want to get the CPU sooner and how much extra time you're willing to spend entering and leaving the kernel for it.

Set `kSlicesPerSecond` in the copy back to `100` and repeat the build and run commands above. Next we'll return to the version without the extra prints. If we changed the time slice and the prints at the same time, we couldn't tell afterwards which change affected the result.

## Can mark still get in without StartSlice

Last time we only removed the line that enabled interrupts. The firmware still got a request to set a deadline. This time I'd like to remove the entire call and see whether the current kernel can reproduce the order from Station 8. That way we won't need to switch back to the Station 8 kernel, and we can even use the automated test we just added unchanged.

We already changed the copy to get a good look at the addresses. Go back to `mine` and make another copy without those prints. Open `kernel/core/dispatch.cpp` in the new copy and find the start of `run_slice`. Just put `//` before `StartSlice();`. Leave the `if` that recognizes the interrupt below it alone.

```bash
cd ~/cppos-lab
mkdir lab/no-preempt && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/no-preempt/
cd ~/cppos-lab/lab/no-preempt
pwd
cmake -S . -B build-09 -G Ninja -DBUILD_TESTING=ON
cmake --build build-09 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-09/kernel.elf | tail -n 5
```

```text
busy: begin
busy: end
mark: running
test: both children exited
all processes reaped, free pages: 256
```

Even though the `if` that recognizes the interrupt is still there, if we don't schedule the next interrupt, that branch never gets a chance to change the state of `busy`. Stay in this copy and run just the regular kernel test:

```bash
ctest --test-dir build-09 -R '^rv64\.kernel$' --output-on-failure
```

See what happened with the string search we looked at earlier? The script found `mark: running`, but it couldn't find `busy: end` anywhere after that. If you see `Missing or out-of-order event`, our test really did catch the change in print order.

Restore `StartSlice();` in the copy, rebuild `kernel`, then repeat that `ctest` command. Once you've confirmed the individual test passes, go back to `mine` and let each of the two kernels in the original project run three more times. `until-fail:3` means run each test up to three times and stop repeating that particular test if any run fails. <RefLink :id="1" preview="CTest's --repeat until-fail option." />

```bash
cd ~/cppos-lab/mine
cmake --build build-09 --target check
ctest --test-dir build-09 -R '^rv64\.' --repeat until-fail:3 --output-on-failure
```

My last line was `100% tests passed out of 2`. It only reports two tests, but scroll up and you'll see each kernel ran three times. We can also look at the kernel output directly in the terminal:

```bash
cmake --build build-09 --target run
```

Open `cmake/qemu.cmake` and see how the arguments we pass to QEMU differ. The automated tests have this extra set of options compared with `run`:

```text
-icount shift=2,sleep=off
```

We included this part in our manual comparison too. The way QEMU does the arithmetic, `shift=2` advances virtual time by two to the power of two nanoseconds per instruction. That comes to four nanoseconds per instruction. We also specified `sleep=off`, so even if all virtual CPUs are asleep, virtual time can jump straight to the next scheduled timer event. That way, when we run the same program repeatedly, other programs running on your computer at the same time have less influence on the timing and order of events inside. <RefLink :id="2" preview="QEMU virtual instruction counting, clock advancement, and the sleep option." />

Divide ten milliseconds by four nanoseconds and you get two and a half million. Look again at the three instructions we found in the loop. No wonder our first number was around 830,000. But in that time we also ran the code to enter user mode, the first print, and the system call. We can't give the loop all two and a half million instructions. Still less can we use this number to infer the clock speed of a RISC-V development board. The emulator isn't working out how many CPU cycles each instruction actually takes here.

We normally use `run` without these options, so the messages may appear in a different order. Suppose `test` creates `busy` but runs out of time before it gets around to creating `mark`. The first time `busy` gets a turn, there's no slot for `mark` in the process table yet. So if you get a different order, rerun with the same kernel and options, then check the interrupt cause and address. Our automated test fixes the order we want to observe in this experiment. It can't guarantee that any two programs will both get a time slice within ten milliseconds.

By now we have several programs that can run independently, yet to find out which programs we have, we still need to go to the terminal and dig through `cmake/rv64.cmake` from the build. At the next station I'd like you to [give these programs a home](../ch10-ramfs/index.md) so `ls` in our own system can list their names for us.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="Kitware" title="CTest command-line reference" url="https://cmake.org/cmake/help/latest/manual/ctest.1.html" />
<ReferenceItem :id="2" author="QEMU Project" title="System Emulation: Invocation, -icount" url="https://www.qemu.org/docs/master/system/invocation.html" />
</ReferenceCard>
