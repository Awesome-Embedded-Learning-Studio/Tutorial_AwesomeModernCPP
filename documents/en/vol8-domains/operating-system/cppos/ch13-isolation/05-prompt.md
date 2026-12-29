---
title: "After fault Exits, Is This Still the Same Shell"
description: "Within a single boot we check the shell's process ID with ps, write a file before a fault, run hello and read the file afterward, then add three consecutive accesses to the serial test."
chapter: 13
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
  source: documents/vol8-domains/operating-system/cppos/ch13-isolation/05-prompt.md
  source_hash: 0c3db45774f383d2c29abcc324be83de15911d5c125e0c03b0a386a03be426d8
  translated_at: '2026-12-29T06:25:42+00:00'
  engine: anthropic
  token_count: 2080
---

# After fault Exits, Is This Still the Same Shell

It took some doing last time, but we finally got to keep typing commands after `fault` ran into trouble. I've copied the last few lines here. Can you find the shell's process ID in there anywhere?

```text
fault: pid 5 cause 15 address 65536
exit 143
cppos> hello
hello from user
```

Look, 5 is the ID of the `fault` process that failed, and 143 is its exit code. Since `hello` ran, we certainly know some shell read the command we just typed. But if the original shell went down too and `init` started a new one for us, wouldn't it print exactly the same prompt?

Let's check the process ID once before the fault and again after `hello` exits. I'd also like to leave a temporary file in the directory. If the emulator shut down midway through and we accidentally started it up again, both `init` and the shell could get their original IDs back. Those few characters we left in memory, though, won't come back of their own accord when we boot.

## Filling In the Help Message

Open a Linux terminal and go back to the project where we got `fault` to run three times in a row last time. We're still compiling C++23 with Clang. This time we'll be editing the user program `user/system/shell.cpp`.

```bash
cd ~/cppos-lab/mine
```

Find `command.matches("help")` in `Shell::execute` and change the `Print` in that branch to look like this. Leave the original `exit` branch alone. There's no need to add another check where we call `run_child` below it, either.

```cpp
        Print(
            "help hello ps mem ls cat NAME write NAME TEXT fault [kernel|text] test check exit\n");
```

We put `kernel` and `text` in square brackets to show that you can type just `fault` or follow it with one of those arguments. Don't type the brackets or the vertical bar. Our `Command::parse` doesn't translate help notation into actual commands. If you include the opening bracket in the argument, the first character that reaches `Main` will be `[`. And remember, the `fault` we wrote last time looks only at the first character!

I deliberately waited until `fault` was up and running before changing the help message. The first time we added a command to our own shell, did it cross your mind to put another `else if` under `help`? Yet you just ran `fault` without even listing it in the help message. What `help` prints is a line of text for people to read. What `Spawn` consults is the directory we wrote at Station 10.

Take another look at the `check` we wrote in the first article. It can already check the parent's and child's global variables, so let's include its name in the help message too. When we add more checks in the sixth article, we won't have to touch this `Print` again.

## Comparing Two Numbers and a File

Go back to the terminal and run the commands below. I've put what we send to cppos together with the serial echo. You only need to type the text to the right of `cppos>`. Wait for a fresh prompt each time before typing the next line.

```bash
cd ~/cppos-lab/mine
cmake --build build-13 --target run
```

```text
cppos> help
help hello ps mem ls cat NAME write NAME TEXT fault [kernel|text] test check exit
cppos> ps
pid state name
1 waiting init
2 waiting shell
3 running ps
cppos> write probe keep
cppos> fault
fault: pid 5 cause 13 address 0
exit 141
cppos> fault kernel
fault: pid 6 cause 13 address 2149580800
exit 141
cppos> fault text
fault: pid 7 cause 15 address 65536
exit 143
cppos> hello
hello from user
cppos> cat probe
keep
cppos> ps
pid state name
1 waiting init
2 waiting shell
10 running ps
cppos> exit
all processes reaped, free pages: 256
```

Look at the first `ps`. We typed `help` before it, so how come it still got ID 3? Because the shell handled `help` itself without creating a process. It wasn't until `write probe keep` that we gave 4 to `write`. On success it didn't say a word. The prompt just appeared again on the next line. If you saw `write: save failed`, we need to go back and find out why the file didn't get saved. If we can't read `keep` later, we can hardly blame `fault` for that.

The next three IDs, 5, 6, and 7, all went to runs of the same `fault.elf`. Notice how the IDs of the faulting processes keep going up, but there are only two different cause codes. The `hello` we run next gets 8, and the `cat` that reads the file gets 9. Neither goes out of its way to print its own ID. When the last `ps` lists itself, you'll see 10.

What I'm more interested in here is the `2 waiting shell` in the middle. Every time we successfully create a process, `next_pid_`, the ID we'll give the next process, goes up by one. Reclaiming an old slot doesn't make it count back down. If `init` had started another shell along the way, the newcomer couldn't have got 2 again. Now that the last `ps` still sees 2 and the file we wrote at the start is still there, we have good reason to say we've been talking to the original shell all along.

If you're thinking the file alone proves we never changed shells, there's one more thing to consider. `probe` lives in the `Kernel` object's own `RamFs`. The `write` that actually wrote it exited ages ago, and the `cat` that read it was brand new. The kernel's directory can stick around even if we switch shells within a single boot. We've just reclaimed the entire address space of `fault`, and we certainly wouldn't want it to delete files other programs left behind as it exits.

## Which Line Comes from the Kernel and Which Has to Wait for the Parent

Open `user/system/shell.cpp` again. There's no special handling for 141 or 143 in there. Once the original `run_child` gets its process ID back from `Spawn`, it reaches the lines below. Read them alongside the output we just saw.

```cpp
const long kStatus = Wait(kPid);
if (kStatus < 0) {
    Print("wait failed\n");
} else if (kStatus > 0) {
    Print("exit ");
    print_status(kStatus);
    Print("\n");
}
```

When you read `fault: pid 7 cause 15 address 65536`, it's still the kernel at work. Look at last time's code. That message goes out over the serial port before `tasks_.finish`. But the `exit 143` on the next line has to wait for the shell to get a positive number from `Wait(7)` before `print_status` gets its turn to print it. If you see only the first line, check whether anything ran the shell after `finish`. Just because the kernel printed the numbers doesn't mean the wait succeeded.

Now look at the return type of `run_child`. It's `void`. It won't pass the child's 143 all the way back to `init` as its own return value. `Shell::execute` returns `false` only for the built-in `exit`, and what we just ran was an external command. Once `run_child` returns, `execute` still returns `true`. Now go back to these lines in `Shell::run`:

```cpp
case Edit::kReady:
    Print("\n");
    if (!execute()) {
        return 0;
    }
    Print("cppos> ");
    break;
```

That explains the fresh `cppos>` below `exit 143`. If we returned the child's nonzero result unchanged from `Shell::run`, `Exit(Main(args))` in `boot/user.cpp` would make the shell itself exit too. Only then would `init`, waiting outside, get a chance to print `init: restarting shell`. Don't mix up the two uses of `exit` here, either. One is the program reporting an exit status to you. The other is a command you type into the shell.

## Adding the Three Accesses to Our Earlier Serial Test

Now that we've tried it by hand, let's add a few lines to the `test/boot.cmake` we left at Station 12. Type the following commands in the terminal to see how the two scripts read the serial log. As long as you see `file(STRINGS` in both, it doesn't matter if your line numbers differ from mine.

```bash
cd ~/cppos-lab/mine
grep -n 'file(STRINGS' test/console.cmake test/boot.cmake
```

> If the `grep` above came up a line short, open the corresponding script and take a look. Older versions used `file(READ ...)`. You can make the changes by comparing your copy against the script of the same name in `~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch12-shell/test/`. With `test/boot.cmake` open in front of you, here's the line we use to read the result after `execute_process` finishes:
>
> ```cmake
> file(STRINGS "${LOG}" output LIMIT_INPUT ${limit} NEWLINE_CONSUME NO_HEX_CONVERSION)
> ```
>
> Now look at `test/console.cmake`. While we're waiting for the prompt, we need to keep reading in a loop. Once you've checked that, we'll go back to `test/boot.cmake` to carry on writing.
>
> ```cmake
> file(STRINGS "${LOG}" transcript LIMIT_INPUT ${LIMIT} NEWLINE_CONSUME NO_HEX_CONVERSION)
> ```

We're looking for lines of text in the serial output, but some firmware banners can have zero bytes mixed in. Reading the log as text in both places keeps a zero in the middle of the banner from hiding the prompt that follows. Notice `NEWLINE_CONSUME`. It keeps the newlines in the content, so we can match a command together with the newline immediately after it. Give CMake an Intel Hex or Motorola S-record file and it'll even convert it to binary for us. We turn that feature off with `NO_HEX_CONVERSION`. <RefLink :id="1" preview="CMake documentation for file(STRINGS) and its input options." />

Find `step("write hello no" "write: save failed")` and insert the following three lines between it and the `step(hello "hello from user")` immediately after it. Keep the earlier run of `hello` too. It'll give us a chance to compare what it prints before and after the faults.

```cmake
step(fault "fault: pid " "cause 13 address 0" "exit 141")
step("fault kernel" "fault: pid " "cause 13 address 2149580800" "exit 141")
step("fault text" "fault: pid " "cause 15 address 65536" "exit 143")
```

Notice we didn't put 5, 6, or 7 after `"fault: pid "`. The script has already run `mem` and `test`, and `test` started two children of its own, so the order is different from what we just typed by hand. What we want is for the cause to match the address, for the corresponding exit status to appear afterward, and for us to see the greeting from `hello` too. As for the actual IDs here, you can look them up in the log.

```bash
cmake --build build-13 --target check
grep -a -m1 -A10 '^cppos> fault' build-13/kernel.elf.serial.log
```

If your terminal shows that the tests passed but no excerpt from the log, use `less build-13/kernel.elf.serial.log` and search for `/fault: pid`. Here's what I got in the automated test:

```text
cppos> fault
fault: pid 12 cause 13 address 0
exit 141
cppos> fault kernel
fault: pid 13 cause 13 address 2149580800
exit 141
cppos> fault text
fault: pid 14 cause 15 address 65536
exit 143
cppos> hello
hello from user
```

::: warning
If you see `Unexpected number of 'fault: pid '`, don't rush to loosen the script's checks. Each time we type `fault`, just one child should terminate. An extra fault in the log may well mean some other program didn't run properly either. Find the extra message along with the command that preceded it. If even the prompt disappears after you enter a command, check which line the script is waiting for, then go back to `Shell::run` and the code that handles the wait.
:::

We can keep working after an external command faults now. But if we quietly lost one usable slot in the process table with every fault, a single run of `hello` probably wouldn't tell us. Next time we'll [finish writing check](./06-check.md), have it fill all the remaining slots in one go, and see if we can reuse the ones we get back.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="Kitware" title="CMake file: STRINGS" url="https://cmake.org/cmake/help/latest/command/file.html#strings" />
</ReferenceCard>
