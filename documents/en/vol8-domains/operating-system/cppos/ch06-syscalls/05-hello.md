---
title: "Getting hello to Print “hello from user” on Its Own"
description: "We replace probe with hello, locate the text in the user ELF file, and check writes, return values across batches, exit, and page reclamation."
chapter: 6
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
  source: documents/vol8-domains/operating-system/cppos/ch06-syscalls/05-hello.md
  source_hash: d5b667dd7255edc4adfb33bfba7a011127e368edcfe438b2a2faf3ab2916c7eb
  translated_at: '2026-12-29T06:23:52+00:00'
  engine: anthropic
  token_count: 3265
---

# Getting hello to Print “hello from user” on Its Own

[Last time, to get a good look at the return value](./04-resume.md), we changed the user program to write three bytes and then do a comparison. If all you want to write today is Hello World, having to count the bytes in the string yourself is a bit much. Time to put the `Print` we wrote for user programs to work.

## Replacing the Test Program from Station 5

Go back to the project we're writing by hand in Bash. Let's keep a copy of the temporary experimental `probe` outside the project too. We saved the original as `probe-original.cpp` last time. We'll call this experimental version `probe-return.cpp`.

```bash
cd ~/cppos-lab/mine
mkdir -p user/commands ~/cppos-lab/lab/ch06
mv -n user/diagnostics/probe.cpp ~/cppos-lab/lab/ch06/probe-return.cpp
```

If you've done this experiment before, `mv -n` won't replace an existing backup. Compare the two files and give the new backup a different name if you'd like to keep both. We're about to change the application list too, so even if the old file stays in the directory, building the kernel won't automatically pick it up.

Create `user/commands/hello.cpp` and put the following C++23 program in it. We don't need a startup argument just to say hello, but `Main` still has to accept one to match its declaration in `runtime.hpp`. Here we use `[[maybe_unused]]` to tell the compiler we're leaving that parameter unused on purpose.

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    Print("hello from user\n");
    return 0;
}
```

Now we don't even have to know the names of the kernel functions to write a user program. The `Print` we call in `Main` belongs to the user runtime. Who gets the result of `return 0`? `UserStart` in `boot/user.cpp` gets that zero and hands it straight to `Exit`. Don't slip back into writing `return 42`. We've changed the normal exit status to zero.

Open `cmake/rv64.cmake` and find `cppos_image`, where we create a target for each application. Scroll down to `foreach(source IN ITEMS ...)` and you'll see the old `probe.cpp` in the list. Replace it so the list has just `hello` left:

```cmake
    foreach(source IN ITEMS
            user/commands/hello.cpp)
```

Why the emphasis on replacing it? Take a look at `LoadUser(space, context, kPrograms[0].image, "")`. Our kernel can't pick an application by name yet. Append `hello` after the original `probe` and even if both ELF files build successfully, the kernel will still load only `probe`, the first one in the list.

Next open `test/boot.cmake` and change only the whole `set(expected ...)` block at the start to the following. The code that made the kernel print 42 at Station 5 is gone. Replace the corresponding expectation too.

```cmake
set(expected
    "hello from user"
    "user image released")
```

To compare with the local reference project, these are the only two build and test scripts we've changed this time. If `diff` prints nothing, your files match the reference project. If you do see differences, check them against the two edits above. There's no need to make your own comments match.

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch06-syscalls"
diff -u "$ref/cmake/rv64.cmake" cmake/rv64.cmake
diff -u "$ref/test/boot.cmake" test/boot.cmake
```

## Who Wrote Each of the Two Lines

Check `boot/kernel.cpp`. You should already have removed `count` and the register print statements we added last time to watch where we returned. Let's reconfigure and run the ordinary kernel.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-06 -G Ninja
cmake --build build-06 --target run
```

Here's what we saw below the OpenSBI boot messages this time:

```text
hello from user
user image released
```

You might think `hello` wrote the second line too. But look in `Main`. Where does it say `user image released`? Look for that message in `KernelMain` in `boot/kernel.cpp`. While you're there, look at the `Require` before it. It checks that the free page count is back to `memory::kPageCount`. Our configuration has 256 pages in all. Return even one too few and we won't reach the second line.

Does that mean the user definitely wrote the first line? Let's check one step further. Even if we moved the first line into `KernelMain` too, you'd never tell just by looking at those two lines of English on the terminal. Let's look inside the embedded user ELF file.

```bash
cd ~/cppos-lab/mine
llvm-objdump -s -j .rodata build-06/kernel-programs/hello.elf
llvm-objdump -d build-06/kernel-programs/hello.elf
```

```text
Contents of section .rodata:
 1009a 68656c6c 6f206672 6f6d2075 7365720a  hello from user.
 100aa 00                                   .
```

Count from address `0x1009a`. The `0a` at the end of the first line is the newline. It's the `00` on the next line that marks the end of the string. Subtract the start address from the address of the terminator and `0x100aa - 0x1009a` gives exactly 16. If you got 17, you probably counted the zero the program uses to detect the end as part of the output too.

Let's look in the disassembly for a use of `0x1009a`. The user file has had its symbols stripped, so you can start with `Main`, which the entry point calls. Here are the instructions we found:

```text
   10082: 00000517     auipc a0, 0x0
   10086: 01850513     addi a0, a0, 0x18
   1008a: 00000097     auipc ra, 0x0
   1008e: fa4080e7     jalr -0x5c(ra) <.text+0x2e>
   10092: 4501         li a0, 0x0
```

Work out the first two instructions. `0x10082 + 0x18` is the string address we found. The next two instructions call the code at `0x1002e`. In that block you'll find `lbu` reading one byte at a time and `li a1, 0x200` loading the limit into a register. Only after `Print` returns do we use `li a0, 0x0` to prepare the return value of `Main`.

You won't find `ecall` at the address from the last article this time. After the change of programs, our user `ecall` is at `0x10078` and the following `ret` at `0x1007c`. We have to let the user program continue after a write request, so we add four bytes to the saved `context.pc` before calling `WriteConsole`. Do the arithmetic and we land right on `ret`. We don't have to put `0x10078` in the kernel.

`Exit` goes through the same `ecall`, so why don't we execute `ret` again? Go back to `run_image`. In the `kExit` branch we return as soon as we've checked the exit status. We never even reach the line below that adds four to `context.pc`.

Here's another easy mistake. Search for `hello from user` in the outer `kernel.elf` and you may find it there too, because we embedded the entire user file. How can we verify who chose those words? Open `user/commands/hello.cpp` and change just the string passed to `Print` in `Main` to `"hello from mine\n"`. There's a `user` in `user/runtime/runtime.hpp` at the top too. Don't change the header path! Leave the kernel and test code alone and run again.

```bash
cd ~/cppos-lab/mine
cmake --build build-06 --target run
```

```text
hello from mine
user image released
```

We changed the text supplied by the user program. Only the first line on the terminal changed with it. If you still see `hello from user` on the first line, check `.rodata` in `hello.elf`. If it still says `user` there, make sure you edited the source under `mine`. If the user file has changed, find the command that generates `images.S` in `cmake/rv64.cmake`. We need `${programs}` in `DEPENDS` so relinking the user program updates the kernel too. <RefLink :id="1" preview="Updating an executable target listed in DEPENDS regenerates the output" />

## Can We Print 513 Bytes After All

Return to `Main`, change just the greeting in `Print` back to `"hello from user\n"`, then back up the corrected short program outside the project. We'll try a slightly longer piece of code in the same file and need the backup to restore the original `hello` afterward.

```bash
cd ~/cppos-lab/mine
cp user/commands/hello.cpp ~/cppos-lab/lab/ch06/hello-short.cpp
```

Temporarily replace all of `user/commands/hello.cpp` with the following. We checked some of these sets of numbers for `WriteAddress` on the host. This time we'll let a program actually running in U mode pass them to the kernel.

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    if (WriteAddress(0x7fffff, 2) != -1 || WriteAddress(0x80200000, 1) != -1 ||
        WriteAddress(0, 1) != -1 || WriteAddress(0, 0) != 0) {
        return 1;
    }
    char line[514];
    for (size_t i = 0; i < 512; ++i) {
        line[i] = 'x';
    }
    line[512] = '\n';
    line[513] = '\0';
    if (Write(line, 513) != -1) {
        return 2;
    }
    Print(line);
    Print("hello from user\n");
    return 0;
}
```

Our first request starts at the very last byte at the top of the stack. Reading two takes us past the upper bound. The second request gives the address of kernel code, and the third points to page zero, which isn't mapped at all. Read those addresses directly in a user program and we might not even get a chance to make the request. Now we're passing integers, so the kernel can check them and return -1.

Compare the last two `WriteAddress` calls. Both give address zero. How can changing only the length from 1 to 0 make the request succeed? Under the `Space::check` we wrote, address zero is below the upper bound and we don't need to access any pages, so this time we should get zero back.

Now look at the array. We really did reserve 514 bytes on the stack. The first 512 slots all hold `x`, leaving two for the newline and terminator. The length in `Write(line, 513)` is well within the array size. If it fails, some other limit must have kicked in. Next we give **the very same array** to `Print`. Surely this time even the newline should come out?

To save us from counting a screenful of `x` characters, temporarily add the following three lines just above `context.pc += rv64::kEcallBytes;` in `boot/kernel.cpp`. We've already handled the exit branch, so here we can see the second argument of the remaining requests.

```cpp
        Print("size=");
        Decimal(args.second);
        Print("\n");
```

When we use `tee`, we save the OpenSBI boot messages too. Remember the zero bytes we ran into at Station 4? With OpenSBI 1.3, leaving off `-a` gave us just a binary file match notice, so we still need to ask `grep` to read the output as text.

```bash
cd ~/cppos-lab/mine
cmake --build build-06 --target run | tee ~/cppos-lab/lab/ch06/sizes.log
grep -aoE 'size=[0-9]+' ~/cppos-lab/lab/ch06/sizes.log
```

```text
size=2
size=1
size=1
size=0
size=513
size=512
size=1
size=16
```

Only because the first four calls all returned to the user program could we make the fifth attempt to write 513 bytes directly. It too returned -1 as expected. Otherwise we'd have returned 2 from `Main` and the 512 and 1 that follow would never appear. The final 16 is the length of the short string. Along the way we've verified we can get text both from the user stack and from read-only data.

We deliberately left the start-of-line anchor out of the `grep` expression. There's no newline after those 512 `x` characters yet, so in the raw output `size=1` follows right after the last `x`. Only once the kernel finishes printing the diagnostics does the separately requested user newline go to the serial port, so there's also an extra blank line right after that.

If all you see is `panic: user exit`, temporarily add `Decimal(args.first);` and `Print("\n");` above the `Require` in the exit branch. If the exit status is 1, work through the requests in order to see which address check didn't give the expected value. If it's 2, check whether `Write` split the request on its own, and check the size comparison in `WriteConsole`. Remove both statements when you're done.

## Did the Bytes We Can't See on Screen Actually Go Out

Remove the three lines that print `size`. In the third article we wrote our own host `Put` and saw that `WriteConsole` kept calling `Put` even on a zero. But that was a substitute we wrote ourselves. Will we still see the same result when we hand the bytes to OpenSBI?

We'll keep using `user/commands/hello.cpp`. Replace its contents with the following. If you'd like to keep the version with the long array, save it separately as `~/cppos-lab/lab/ch06/long.cpp`. Don't overwrite `hello-short.cpp`. We still need it to restore the short program.

```cpp
#include "user/runtime/runtime.hpp"

int Main([[maybe_unused]] const char* args) {
    const char text[] = {'A', '\0', 'B', '\n'};
    Print(text);
    return Write(text, sizeof(text)) == 4 ? 0 : 1;
}
```

This time we've deliberately given `Print` and `Write` the same array. Since there's a zero immediately after `A`, the string we give `Print` ends there, without even the newline that follows. The `Write` afterward gets the length of the entire array. If it too writes just one byte and returns 1, our program will exit with 1.

You can watch with `run` directly, but if a zero goes missing you won't notice just by looking at the letters the terminal displays. Let's have Bash write this run's output to a separate file, then use `od` to check each byte in hexadecimal. Here `-An` omits the addresses on the left, `-tx1` groups the data one byte at a time, and `-v` displays even repeated lines as usual.

```bash
cd ~/cppos-lab/mine
cmake --build build-06 --target run > ~/cppos-lab/lab/ch06/bytes.log
tail -c 96 ~/cppos-lab/lab/ch06/bytes.log | od -An -tx1 -v
```

Look for consecutive `41 41 00 42` near the end. Our first `41` comes from `Print`, and the following `41 00 42` from `Write`. Look for the `0a` after that to spot the user program's newline. If your output has an extra carriage return `0d` around the newline, distinguish it from the `00` in the middle. The zero we're looking for sits between the second `A` and `B`.

One small detail: we didn't add another zero at the end of `text`, so how can `Print` use it? It already found a zero at index 1 and never needs to touch the `B` after it. If you change index 1 to an ordinary space, the array no longer contains a string terminator. To actually try that, make another slot for `\0` at the end of the array. Now the array has five bytes, so change the length we pass to `Write` to `sizeof(text) - 1` to write just the first four.

## How the Test Script Knows the Program Finished

Deliberately keep the four-byte version for now and run the commands below. We'll build only the ordinary kernel and let CTest run just its boot test. You should see one failure. The program exited normally, but we didn't have it print the `hello from user` the test expects.

```bash
cd ~/cppos-lab/mine
cmake --build build-06 --target kernel
ctest --test-dir build-06 -R '^rv64\.kernel$' --output-on-failure
```

Go back to `test/boot.cmake` and see how the script searches for text in `foreach(event IN LISTS expected)`. Once we've found the first piece, we calculate where it ends and leave the rest for the next iteration to search for the second piece. So even if you print both messages, if the only reclamation message comes before the user's greeting, the script won't find it after the greeting. The test will still fail.

Why also check for `panic:` in the output? Remember the experiment last time when we removed the reference. The kernel clearly reported an error but still called `Shutdown`, and QEMU exited along with it. If we only checked whether the virtual machine process had ended, we'd miss the very error the kernel reported. The script also caps runtime and log size, so if you run into repeated execution of `ecall` again, don't mistake it for an ordinary text mismatch.

Notice that `cmake --build` and `ctest` are two commands. Change the source and run only the second, and CTest still starts the kernel already on disk. We deliberately spelled out the build step just now. Our usual `check` already lists both kernels and the host tests as dependencies. Next time you change a user program and want to check the whole project too, `check` will be much more convenient.

## Leaving the Little Program Ready for the Next Station

::: warning A passing boot test can still leave experimental code in place
Our `test/boot.cmake` looks for two pieces of text in order but doesn't restrict what else appears on the serial port. When we ran `check` with the long array version, all five tests passed too. Make sure you've removed the three lines in the kernel that print `size`, then let's restore the short program.
:::

```bash
cd ~/cppos-lab/mine
cp ~/cppos-lab/lab/ch06/hello-short.cpp user/commands/hello.cpp
cmake --build build-06 --target run
cmake --build build-06 --target check
```

Check that the end of `run` has only `hello from user` and `user image released` left. `check` also runs the host tests for the page pool, address spaces, and ELF, then starts the ordinary kernel and the kernel with undefined behavior checks in turn. After restoring the program we got this result with CTest 4.5.2:

```text
100% tests passed out of 5
```

If you're using CMake 3.28.3, you'll see `100% tests passed, 0 tests failed out of 5`. Both run five tests.

Take another look at the loop in `run_image`. When we return from `RunUser`, we have to look at `kTrap.cause` to know whether the user program executed `ecall`. If a page is missing on an instruction fetch, our kernel reports `panic: unexpected trap` and shuts down. Only once we've confirmed a user-mode `ecall` and the user program hasn't asked to exit do we call `RunUser` again with the same `Context`. That's how our `hello` got back to the `ret` after `ecall` once it made its write request.

What if we run the same `worker` program twice? Could we keep the first run's `Context` around and let the second `worker` print a few characters too? At [Station 7, where we'll let several processes take turns](../ch07-processes/index.md), you'll see two processes each pick up where it last stopped.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="Kitware" title="CMake: add_custom_command, DEPENDS" url="https://cmake.org/cmake/help/latest/command/add_custom_command.html" />
</ReferenceCard>
