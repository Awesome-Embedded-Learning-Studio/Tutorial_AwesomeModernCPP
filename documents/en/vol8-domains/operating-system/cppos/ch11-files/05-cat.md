---
title: "The Parent Starts cat to Read the File Byte by Byte"
description: "We'll print the file using the length Load returns, check the serial log for an embedded zero, and try reading note before we write it."
chapter: 11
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
  source: documents/vol8-domains/operating-system/cppos/ch11-files/05-cat.md
  source_hash: 2310c443d1a87bfe6c421d79a85b2bfe0cc32aae164bd81b6bffef1dc03f16aa
  translated_at: '2026-12-29T06:08:32+00:00'
  engine: anthropic
  token_count: 2264
---

# The Parent Starts cat to Read the File Byte by Byte

[Last time we called `ls` once more](./04-write.md) and saw `note` at the end of the directory. Now I'm a little uneasy. We went to all that trouble to keep the spaces in the text, but what if `write` accidentally saved the letters `note` in there too? We can't tell from the output of `ls` alone. We need a program we can tell absolutely nothing but the filename and have it fetch the contents for itself.

You've probably used `cat` in a terminal plenty of times. We normally have it send the contents of a file to standard output, and you can even list several files in one go. We'll borrow the name here, but this time we'll read just one file and write its contents straight to the serial port. To keep the diagnostics that follow from running into the text, I'll also add a newline when needed. Don't count on `cat` on Linux to add that newline for you. <RefLink :id="1" preview="GNU cat sends the contents of the specified files to standard output." />

## A Tempting First Try

Back to the terminal. We'll keep using C++23. Create `user/commands/cat.cpp` under `mine`. Before you put the example below into it, I'd like you to see what's wrong with using `Print` here when it's served us so well for several stations now.

```bash
cd ~/cppos-lab/mine
```

```cpp
// For discussion only. Please don't put this in your project.
char data[fs::kFileSize]{};
if (Load("note", data) >= 0) {
    Print(data);
}
```

If what we read really is `hello from RAM`, you might not see anything wrong yet. I deliberately initialized the entire array to zero. `Load` changed the first 14 bytes, but there's still a zero at index 14. Guess how far `Print` reads before it stops? Right there.

Now make the file 512 copies of `a`. That's our maximum file size, so we can read it in, using every position in the array. How many of those original zeros are left? Not one. Look in `user/runtime/runtime.cpp`. The outer loop of `Print` still has to check whether `*text` is zero, and we haven't given it a 513th position.

What if I add one more position just for the terminating zero? Careful. If you give `Load` the whole 513-element array, the `TransferFile` we wrote earlier will turn it down as soon as it sees a capacity greater than 512. Suppose you give `Load` just the first 512 positions and add a zero at the end yourself. Let's try another file.

This time we'll put a zero between `A` and `B`. The entire file is only 3 bytes long. Ask `Print` to read it out and it'll stop at the second position. If we want the program to send that final `B` to the serial port too, we still need to go back to the number `Load` just gave us.

## Passing the Length Along This Time

Put the complete program below into the `cat.cpp` you just opened. We'll leave the fixed, printable messages to `Print` and give the bytes from the file to the `Write` we wrote at Station 6.

```cpp
/** @brief Display one file by byte count, without assuming a trailing NUL. */
#include "kernel/fs/fs_config.h"
#include "user/runtime/line.hpp"
#include "user/runtime/runtime.hpp"

int Main(const char* args) {
    Command file{};
    if (!file.parse(args) || file.empty() || file.args_size() != 0) {
        Print("usage: cat NAME\n");
        return 1;
    }
    char       data[fs::kFileSize];
    const long kSize = Load(file.name(), data);
    if (kSize < 0) {
        Print("cat: read failed\n");
        return 1;
    }
    if (kSize > 0 && Write(data, kSize) != kSize) {
        return 1;
    }
    if (kSize == 0 || data[kSize - 1] != '\n') {
        Print("\n");
    }
    return 0;
}
```

Compare the check at the entry point with the one in `write`. The interesting bit is the last condition. If `write` sees empty text, it asks you to try again. But if you put text after the filename you give `cat`, it complains you've given it too much. Does `"note   "` count as too much? We skip the spaces after the name when we parse it, so we'll still accept that. Pass `"note other"` and `args_size()` is no longer zero.

Next we'll have `Load` put the contents into `data`. This time I've even left the `{}` off the array because whatever was in that memory before, we only read the part that `Load` confirms it filled in. Notice the type of `kSize`. We need room for `-1`, so I used `long` to hold the return value. Only once we know it's nonnegative can we treat it as a length.

We can follow `Write` through again too. On the user side, `Write` passes the starting address and length to `kWrite`. In the kernel, `WriteConsole` fetches the data from user space and calls `Put` one byte at a time. Look in `kernel/drivers/output.cpp`. The loop tests `i < size`, regardless of the value of `text[i]`. Even if we've just sent a zero, we'll fetch the next byte as long as we haven't reached the specified length.

Open `kernel/drivers/console_config.h` too. The `kConsoleChunk` we set for the serial port earlier is also 512. So even with a full file we can hand it to the serial port in one go, which is why we can use the check `Write(data, kSize) != kSize`. If you raise the file capacity to 1024 later on, don't just enlarge the receiving array in `cat` to match. At that point we'll have to send the data to the serial port in several calls or change the limit on serial writes too.

## When to Add a Newline

I have a small ulterior motive here. We passed in `note hello from RAM` without the newline we'd normally put at the end. If `cat` prints only the 14 bytes in the file, the kernel's next message, `all processes reaped`, will run straight into `RAM`. Let's add a newline, then. But what if the file already ends in one?

So after writing, we'll take a look at the last byte. Count the indices. The length just now was 14, so the last byte is at index 13. But if the file is empty, even with 512 positions in the array there's no such thing as a last byte. We put `kSize == 0` on the left of `||`. If the left side is true, we don't look at the right. That's short-circuit evaluation for the built-in logical OR in C++23. Swap the two sides and an empty file will have us reading `data[-1]`. <RefLink :id="2" preview="Built-in logical OR skips its right operand when its left operand is true." />

::: warning
The newline we add appears only in the serial output. The file length hasn't changed. If you need to hand a file to another program exactly as it is, use the byte count from `Load`. Don't try to work out the file length from that extra line on the terminal.
:::

## This Time We Give It Only the Name

Open `cmake/rv64.cmake` and find the `foreach` that lists the programs. You'll see `hello.cpp` immediately after `busy.cpp`. Insert `cat.cpp` between them. Keep the `write.cpp` we added after `worker.cpp` last time too.

```cmake
            user/diagnostics/busy.cpp
            user/commands/cat.cpp
            user/commands/hello.cpp
```

Then open `user/diagnostics/parent.cpp` and replace the entire temporary `if` block that calls `ls` after `directory ok` with the following.

```cpp
    if (!run_child("write", "note hello from RAM") || !run_child("cat", "note")) {
        return 1;
    }
```

Don't replace the original, earlier call to `ls` too. That's the directory check from the previous station. We also have to change the expected results in `test/boot.cmake`. Replace the entire line that used to start with `busy hello ls` with the one below. The program order matches the `foreach` you just edited.

```cmake
    "busy cat hello ls mark mem parent ps test worker write"
```

Now find `"directory ok"` and add `"hello from RAM"` on the next line, followed by the original line containing `all processes reaped`. Let's run the boot test so we'll have a serial log in `build-11` we can go back to as often as we like.

```bash
cd ~/cppos-lab/mine
cmake --build build-11 --target check
tail -n 3 build-11/kernel.elf.serial.log
```

Here's what you want to see at this step:

```text
directory ok
hello from RAM
all processes reaped, free pages: 256
```

Look, the second argument `parent` gave `cat` was just `note`. The parent didn't sneak the text into the previous child's return value either. The exit status we waited for was just 0. If you want to double-check, change the arguments to `write` to `"note red  blue"`. I deliberately left two spaces between the words. Use `cmake --build build-11 --target run` to see whether the output of `cat` changes too. Restore the arguments afterward so the later tests don't go looking for the original text in vain.

If you see `usage: cat NAME` in the serial output, we haven't reached the file read yet. Check whether you gave `cat` the whole argument string for `write` again. Only `cat: read failed` tells you `Load` didn't do its job. In that case, temporarily add a `run_child("ls")` between the two calls and check the filename in the directory, paying particular attention to the case of the letters.

## The Zero the Terminal Didn't Draw

So far we've only seen a few letters, though. I'd still like to try the `A`, zero, `B` from earlier. We can't send that zero in the startup arguments to `write` because fetching the arguments would stop there. Make a fresh experimental copy and this time we'll have `parent` call `Save` itself. Remember the question we left open in the first article? Let's have `cat` look for `note` before `parent` has made even one call to `Save`.

```bash
cd ~/cppos-lab
mkdir lab/cat-bytes && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/cat-bytes/
cd ~/cppos-lab/lab/cat-bytes
pwd
```

If you've created a directory with the same name before, pick a new name and do the copy again so you don't change the old one. Once you've confirmed you're in the lab directory, replace the `if` block that ran `write` and `cat` in turn with the following. Keep the parent's original `return 0;` at the end.

```cpp
    const char bytes[] = {'A', '\0', 'B'};
    if (!run_child("cat", "note", 1) || Save("note", bytes, sizeof(bytes)) != 3 ||
        !run_child("cat", "note")) {
        return 1;
    }
```

The third argument `1` you see this time tells `run_child` that we expect `cat` to be unable to read the file on its first try, so its exit status should be 1. Leave that out and we'll exit at the first failure, never getting to the save that follows. We'll redirect the output of `run` to a separate file so we don't have to ask the boot test to search for contents with an embedded zero as ordinary text. Leave `test/boot.cmake` in the copy alone. This time we'll inspect the raw bytes ourselves.

```bash
cmake -S . -B build-11 -G Ninja
cmake --build build-11 --target run > build-11/bytes.log
tail -c 96 build-11/bytes.log | od -An -tx1 -v
```

We'll use `tail -c` to take the last 96 bytes of the log, then `od` to display them in hexadecimal one byte at a time. Look for `41 00 42` in sequence. An `od` line break might fall right in the middle. Sure enough, I found a `00` between the `41` for `A` and the `42` for `B`. If all you see is `41` followed immediately by a newline, check whether you used `Print(data)` again.

Now run the command with `--target run` again and inspect the bytes the same way. You can also type `grep -a -F 'cat: read failed' build-11/bytes.log`. The `-a` makes `grep` print the matching line even in a log containing zero bytes. By the time we shut down last time, we'd definitely had `cat` read `41 00 42`. Yet look at the output from the second boot. The `cat` that runs before the write still can't read `note`. If the file had really survived from last time, `cat` would have exited with status 0 and the parent wouldn't even have passed its first check. Moving the read a little earlier finally let us rule out the effect of rewriting the file at every boot.

When you're done, type `cd ~/cppos-lab/mine` to return to the project you wrote by hand. We can now save something under a new name. In the next article I'll make a little trouble and [try writing a file under the existing program name hello](./06-read-only.md).

<ReferenceCard title="References">
<ReferenceItem :id="1" author="GNU coreutils" title="cat(1)" url="https://man7.org/linux/man-pages/man1/cat.1.html" />
<ReferenceItem :id="2" author="cppreference" title="Logical operators" url="https://en.cppreference.com/w/cpp/language/operator_logical.html" />
</ReferenceCard>
