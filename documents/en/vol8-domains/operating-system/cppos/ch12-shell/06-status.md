---
title: "Where That 1 Went When the Child Finished"
description: "We'll have the shell wait for the foreground process to exit, distinguish a failed start and a failed wait from a program's own nonzero exit code, and use a nested shell to check the reaping order."
chapter: 12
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
  source: documents/vol8-domains/operating-system/cppos/ch12-shell/06-status.md
  source_hash: d07c77a2efc94b9f096d13d889df7ccd483b89f34c8aca9873409dd93f675cfe
  translated_at: '2026-12-29T06:21:54+00:00'
  engine: anthropic
  token_count: 2956
---

# Where That 1 Went When the Child Finished

[Last time we had shell start cat](./05-command.md). If you just shut down, go back to `~/cppos-lab/mine` and type `cmake --build build-12 --target run` again. Try `cat absent` after `"cppos> "`. Here's what I saw before I'd ever written that file.

```text
cppos> cat absent
cat: read failed
cppos>
```

Open `cat.cpp` and you'll see a `return 1;` right after the line that prints the failure message, but there's not a trace of a 1 in the serial output. I'd like to print the return value of `Wait` too. Next time you mistype a name, we'll be able to tell just from the serial output whether the program failed to start or started but couldn't do its job.

## How Much That One Call to Wait Already Does

Type `exit` to return to the terminal and open `user/system/shell.cpp` in the project you wrote by hand. Last time all we wrote at the end of `run_child` was `Wait(kPid);`. That's where we threw away the return value.

```bash
cd ~/cppos-lab/mine
```

Since we aren't using the return value, could we just get rid of `Wait` too? When you type `hello`, the parent gets an ID as soon as `Spawn` creates the child. But the child may not even have executed its first instruction yet. If `run_child` went straight back to `execute` now, the outer `run()` would immediately print another `"cppos> "`. Imagine the fun when you're about to type the next line and only then does the child's `hello from user` pop up.

There's a trickier problem too. Turn to `Processes::finish`. If the parent is still alive when a child exits but isn't waiting for its result, we have to store the exit code in the process table. The pages it occupied have been returned, but the child's slot in the table is still marked `kZombie`. If `shell` never collects its children's exit codes, a few short commands could fill the process table. We only have eight slots, and `init` and `shell` themselves have already taken two.

So we'll start at most one direct child per line and wait for it to exit before taking the next line. You'll come across the term foreground command in Bash too. Normally when you run a program you wait for it to finish before you get the prompt back. If you want to put jobs in the background or switch back and forth between them, our shell can't do that yet. Even if you add a space and an `&` after the command, it'll just go along in the arguments as an ordinary character. <RefLink :id="1" preview="The Bash manual distinguishes waiting for a foreground command from asynchronous execution." />

## Where Minus One, Zero, and Positive Numbers Come From

Find the declaration of `run_child` under `private:` in the class and add `static void print_status(long status);` between it and `Line line_;`. Then replace the `Shell::run_child` from last time with the following function. We'll add the implementation for printing numbers right before it in a moment.

```cpp
void Shell::run_child(const Command& command) {
    const long kPid = Spawn(command.name(), command.args());
    if (kPid < 0) {
        Print("unknown command or spawn failed\n");
        return;
    }
    const long kStatus = Wait(kPid);
    if (kStatus < 0) {
        Print("wait failed\n");
    } else if (kStatus > 0) {
        Print("exit ");
        print_status(kStatus);
        Print("\n");
    }
}
```

Let's try substituting `cat lost`. There's a program named `cat` in the directory, and the kernel has prepared an address space for it, so `Spawn` returns its ID. Only then does `cat` look in the directory for a file called `lost`. We've never created that file, so `Load` returns a negative number and `cat` prints `cat: read failed` and returns 1. See, `cat` decided on that 1 itself. It could just as well assign different exit codes to different errors.

By the time `Wait` hands us 1, we've actually collected the child's result just fine. If you wrote `if (kStatus != 0) Print("wait failed\n");` here, you'd be telling us `shell` failed to wait for the child when what happened was that `cat` couldn't find the file. What would it take to get a real `wait failed`, then? In a moment we'll try collecting a result we've already collected.

Look back at `kPid < 0` too. If what we typed was a command that doesn't even exist, how could we have an exit code when we never created a child? We certainly won't wait on a negative ID either. That's why I just `return` here. The surrounding `execute` will still tell `run` it can keep reading.

Where did `kStatus == 0` go? Look through the entire function and you won't find a branch that prints anything for it. If `write` has written the contents, for instance, we just let the next prompt appear. As when all we had was that one call to `Wait`, we've collected the zero too, and the process table won't hold on to the child's slot.

## Printing 137 in User Mode

The kernel's `Decimal` has been able to print numbers for ages. Open `kernel/drivers/console.cpp` and look farther down. It uses `Put` to print a digit, which then calls a firmware service directly. But we're writing a user program. We haven't linked the kernel's `Decimal` into `shell.elf`, and we can't let a user program request firmware services the way we do in Supervisor mode. We can reuse the algorithm for separating out the decimal digits, though.

Add the complete `print_status` below the class definition and above the `run_child` we just wrote. We'll pass in only exit codes greater than zero. We've already handled negative errors at the call site.

```cpp
void Shell::print_status(long status) {
    constexpr long kRadix = 10;
    if (status >= kRadix) {
        print_status(status / kRadix);
    }
    const char kDigit = static_cast<char>('0' + (status % kRadix));
    Write(&kDigit, 1);
}
```

Let me try 137. Divide it by ten and we get a quotient of 13 and a remainder of 7, the units digit. If we printed the remainder as soon as we got it, the first digit you'd see would be the units digit. So we let the inner call print 13, and printing 13 in turn calls in to print 1. Only now that the number is less than ten do we reach `Write`.

Now come back out one level. The number we still have is 13, and its remainder on division by ten lets us print 3. Only when we get all the way back to the outermost call is it time for that 7 we kept. <RefLink :id="2" preview="Quotients and remainders in integer division. Here we handle only positive exit codes." />

Why not just write the 7 directly here? When you [used Backspace to fix that `x`](./04-prompt.md), you saw the bytes on the serial port. The letter `x` corresponds to hexadecimal `78`, and digit characters have encodings of their own too. Here we add 7 to `'0'` so what we write is the character `'7'`. Since `kDigit` holds just one character, we still use `Write` to write one byte. We haven't put a string's terminating zero after it.

::: warning
We keep the low eight bits of the exit code, so the largest value we can get back is just 255. Even counting the outermost call, `print_status` will go at most three levels deep. Don't use this function as is to print negative numbers. I haven't handled a minus sign in it, and taking the remainder of a negative number directly won't give us the digit character we want to write either.
:::

## Whether a Failed Start Uses Up a Process ID

Save your changes and boot again. Let's type the commands in the order below. If you run anything else in between, the IDs will change accordingly.

```bash
cmake --build build-12 --target run
```

```text
cppos> ps
pid state name
1 waiting init
2 waiting shell
3 running ps
cppos> hello
hello from user
cppos> ps
pid state name
1 waiting init
2 waiting shell
5 running ps
cppos> unknown
unknown command or spawn failed
cppos> ps
pid state name
1 waiting init
2 waiting shell
6 running ps
```

The first `ps` got 3, the second got 5, and the 4 in between went to `hello`. But you definitely typed a line with `unknown` next. Why did the next `ps` go only from 5 to 6? Look at the end of `Processes::spawn`. Only once we've successfully put the new process in the table do we execute `next_pid_++`. The attempt that couldn't find the program didn't even use up an ID.

Don't shut down. Let's keep going with the next few lines. `lost` is a file we haven't created yet, while `hello` is a program we've already mounted. They're just what we need to try two different errors.

```text
cppos> write
usage: write NAME TEXT
exit 1
cppos> cat lost
cat: read failed
exit 1
cppos> write hello no
write: save failed
exit 1
cppos> hello
hello from user
```

Look at the explanations above the three `exit 1` lines. Every one is different. The first time we gave `write` no arguments, so it printed its usage and returned without ever getting as far as saving a file. `cat` couldn't find the file it was supposed to read, while the other `write` failed because a program already had the name. In `shell` we don't know the specific files or which argument the caller got wrong, so we just print the result. The program that knows what happened still has to explain the details itself.

## Starting Another shell and Tracking Who Waits for Whom

When we listed the directory with `ls` last time, `shell` was in there too. Try typing `shell` right at the prompt we just saw. Once you're in, use `ps` to look at the process table. Come back out with `exit`, then type `ps` again for comparison.

```text
cppos> shell
cppos> ps
pid state name
1 waiting init
2 waiting shell
11 waiting shell
12 running ps
cppos> exit
cppos> ps
pid state name
1 waiting init
2 waiting shell
13 running ps
cppos> exit
all processes reaped, free pages: 256
```

We counted up to 6 just now. The three commands that reported errors afterward all had nonzero exit codes, but the programs really did start, so we've used IDs 7 through 9. Another successful `hello` took 10, so the new `shell` inside is process 11.

Read up from `12 running ps`. It's the `shell` with ID 11 that's waiting for it to print the process table, while the `shell` with ID 2 is waiting for 11. At the very top, `init` has been waiting for 2 ever since we booted. The prompt we just saw looked exactly the same, but a different process was printing it.

The first time you typed `exit`, we ended only the command loop of process 11. The outer `shell` got zero back from `Wait` and asked you to type another line. Look at the process table printed by process 13 and 11 is already gone. Only when the outer `shell` returned zero too did `init` finish along with it. That's when we finally got the message that all the pages were back.

You can also reboot to make another comparison. Type `mem` to check the page count, go inside with `shell`, and type `mem` again in there. Come back out with `exit`, then type `mem` once more before shutting down with `exit`. My three runs of `mem` reported 226, 216, and 226 free pages, respectively. Remember that every time we ask, `mem` itself needs some pages just to run. Your programs may come out a different size. What you want to compare is whether the count you get back outside returns to its original value once the inner shell finishes.

## What Happens to the Process Table If shell Starts Children Without Waiting

We guessed earlier that taking out `Wait` would eventually use up the free process table slots. I'd like you to type `ps` a few times in a row and see whether the earlier instances of `ps` that have already exited are still in the table. Let's make a separate directory for the experiment. If the directory already exists, pick a different name.

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/no-wait && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/no-wait/
cd ~/cppos-lab/lab/no-wait
pwd
```

In the copy, find `const long kStatus = Wait(kPid);` in `run_child`, the line that waits for the child. Temporarily replace only the `Wait(kPid)` to the right of the equals sign with `0`. Now we aren't waiting for the child at all, yet we're pretending it gives us zero every time. Be sure to leave the very similar line in `init.cpp` alone. We still need it to reap `shell` at the end.

```bash
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target kernel
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -icount shift=2,sleep=off -kernel build-12/kernel.elf
```

Type `ps` seven times in succession, waiting for the process table to finish printing each time before typing again. Notice that the prompt may already be printed to the left of the process table header. You won't get a separate one below the table, so just keep typing. I've pulled out the last few lines here.

```text
cppos> pid state name
1 waiting init
2 reading shell
3 zombie ps
4 zombie ps
5 zombie ps
6 zombie ps
7 zombie ps
8 running ps
ps
unknown command or spawn failed
cppos> exit
all processes reaped, free pages: 256
```

Look at `2 reading shell`. `shell` is already back to reading the next line while the `ps` it just started is still printing. Once process 8 has finished printing and exited too, we can't find a free slot on our seventh attempt to run `ps`. It started perfectly well the last time, and now it's just as if we'd typed a nonexistent name. It turns out a full process table also gets us `unknown command or spawn failed`, just like the missing name or the image we couldn't load last time.

But if the table's full, how can we still type `exit`? Because it's a builtin we wrote inside `execute` last time. We don't need to create another child at all. When `shell` itself finishes, `finish` also goes through the children it left behind and frees the entries that are already zombies. See how we still get 256 pages at the end? Yet we really did run out of room to create processes partway through. If all you look at is the number of pages left at exit, you'll miss those slots we lost along the way.

Change that `0` in the copy back to `Wait(kPid)` and type `cmake --build build-12 --target run` to boot again. Type `ps` seven times in a row this time. Will any of them still fail to create a process? I saw everything from `3 running ps` through `9 running ps`, and not one table still contained the previous `ps`.

You're still at `cppos>` at this point, so we'll need to type `exit` once more. Once you see `all processes reaped, free pages: 256` and you're back at your shell prompt, we'll make the next copy from the original project.

## Getting a Real Three-Digit Result from hello

When we printed 1, the recursive function we just wrote didn't even enter that `if` inside it. I'd like you to make another experimental copy and have `hello` deliberately return 137. We picked that number ourselves to test printing. It has nothing to do with interpreting signals received by a program on Linux. If you've already created `shell-status`, pick a fresh name for the copy.

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/shell-status && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/shell-status/
cd ~/cppos-lab/lab/shell-status
pwd
```

In the copy, replace `return 0;` at the end of `Main` with `return 137;`, leaving the text it prints above that alone. Once the prompt appears, type `hello` once, then `exit` after it finishes.

```bash
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target run
```

```text
cppos> hello
hello from user
exit 137
cppos> exit
all processes reaped, free pages: 256
```

You see `exit` twice here. The first one came from our `print_status` working together with the `Print` before it. Only the second one is the command we typed. `hello` handed back 137, but that's the child's exit code. `shell` itself is still waiting for you to type, so naturally `init` hasn't restarted it.

Restore `return 0;` in `hello.cpp`. Then go to the copy of `shell.cpp` and find `const long kStatus = Wait(kPid);` in `run_child`. Add the following lines immediately afterward so we ask again about an ID whose result we've already collected. Keep all the checks that follow.

```cpp
    if (Wait(kPid) < 0) {
        Print("again: wait failed\n");
    }
```

```bash
cmake --build build-12 --target run
```

```text
cppos> hello
hello from user
again: wait failed
cppos> exit
all processes reaped, free pages: 256
```

We've finally managed to produce a real wait failure. We already got zero on the first call and reaped the child's table entry, so of course we can't collect it a second time with the same ID. Remove this temporary `if`, then type `cd ~/cppos-lab/mine` to return to the original project. We have a long string of commands like these left to try, and I don't want to type the whole thing from scratch every time. In the next article we'll [let a script type the next line once it sees the prompt](./07-console-test.md).

<ReferenceCard title="References">
<ReferenceItem :id="1" author="GNU Project" title="Bash Reference Manual: Lists of Commands" url="https://www.gnu.org/software/bash/manual/bash.html#Lists" />
<ReferenceItem :id="2" author="cppreference" title="Integer quotient and remainder" url="https://en.cppreference.com/w/cpp/numeric/math/div.html" />
</ReferenceCard>
