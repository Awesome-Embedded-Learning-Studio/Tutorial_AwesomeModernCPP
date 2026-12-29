---
title: "The Directory Rejects Writes Under a Program's Name"
description: "We'll deliberately give write the name hello, check the exit status, serial output order, and original image, then reverse the registration order to test the rule for duplicate names."
chapter: 11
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
  source: documents/vol8-domains/operating-system/cppos/ch11-files/06-read-only.md
  source_hash: 74b2d90071b03ef1eb0cb97769431733fc4243f52db0303a134792dddd8b5adb
  translated_at: '2026-12-29T06:10:50+00:00'
  engine: anthropic
  token_count: 2216
---

# The Directory Rejects Writes Under a Program's Name

Last time we had `write` create `note`, then had `cat` [read it out](./05-cat.md). Now I'll change just one thing, the name we're writing to, and make it `hello`. We already have a program called `hello`. You even had the parent process start it explicitly. If you were writing the file system, what would you do with this save request?

You might think that since we can't touch the contents of the program, we could just find another spot for the data and call it `hello` too. The original program stays intact and the user gets to write the file. But now I call `files.find("hello")`. Which one do we hand back?

## Our Lookup Function Takes Just One Name

Go back to the project you wrote by hand in the terminal. If you just finished the binary data experiment from last time, pay particular attention to the output of `pwd`. This time we're editing `parent` in `mine`.

```bash
cd ~/cppos-lab/mine
pwd
less kernel/fs/ramfs.cpp
```

Search for `index_of` and look at the loop we wrote earlier. We start at the beginning and compare the characters of the two names one at a time, including the characters where we stop. If the stored name is `hello` and you supply `hell`, one side still has an `o` while the other has reached zero, so we keep looking. If both reach zero together, we return the index right away. We don't even look to see whether there's another record with the same name farther down.

If we really did append a file with the same name, the next time you came to read it, you'd still find the program that came first. Suppose I reverse the search order and start with the file we just wrote. Now we can read the data. But look at `Kernel::spawn` in `kernel/core/dispatch.cpp` again. It turns out we use `files_.find(name)` to find the image when we start a program too. If we hand it a few letters, where's it supposed to load the code for `hello` from?

Of course, you could give programs a directory of their own and data files a separate one. Or we could make every caller specify which kind it wants to look up. But we'd have to change our current interface to match. I'm going to keep the names together and let the original file keep any name it's already registered. If a program has the name, we won't even allow a write of an empty file. If a writable file has the name, writing again replaces the contents using the original directory entry.

One more thing I'd like to point out. We haven't given files a permission bit that says whether they're executable. If you have `Spawn` look for an ordinary file, `find` will give you its address and length just the same. Only then does the loader check whether it can load the contents as an ELF file. All we're looking at here is whether a write under the same name can change an already registered program. Don't take that to mean we've implemented a full set of execute permission checks.

## Counting This Failure as a Successful Run

Press `q` to leave `less` and open `user/diagnostics/parent.cpp`. I want `parent` to keep going after the calls from last time. Once we've seen the contents of `note`, we'll try writing `denied` to `hello`. Hold off on appending code for a moment. Let's look back at this little function.

```cpp
bool run_child(const char* name, const char* args = "", long expected = 0) {
    const long kPid = Spawn(name, args);
    return kPid > 0 && Wait(kPid) == expected;
}
```

Look at the two calls in `mine` that just wrote and read `note`. We passed no third argument to either, so `expected` used its default value of 0. Remember how we had `cat` read the file before it was written in the `lab/cat-bytes` copy last time? We deliberately wrote `run_child("cat", "note", 1)` then. This time we want to wait for a 1 too, only we're waiting for `write`.

Look at `Main` in `write`. We returned 1 when the save failed. If you still use the default value, `Wait` hands us a 1, which doesn't match the expected 0, so `run_child` returns `false`. The parent then returns 1 too, so the kernel has to report `initial process failed`. Here we are with the very protection we wanted to test doing its job, and the entire boot gets marked as a failure.

So find `Print("directory ok\n");` and replace everything from that statement through the end of `Main` with the following. Keep the earlier code that waits for `worker`, runs `hello`, and checks the directory. Don't put in the closing brace at the end of the function twice.

```cpp
    Print("directory ok\n");
    if (!run_child("write", "note hello from RAM") || !run_child("cat", "note") ||
        !run_child("write", "hello denied", 1) || !run_child("cat", "note")) {
        return 1;
    }
    Print("file round-trip ok\n");
    return 0;
}
```

Read that third call to `run_child` on its own. The program we're starting is still `write`. It's the filename we're giving it that's `hello`, the contents to write are `denied`, and we expect the child to return 1 on exit. If we couldn't even find `write`, `Spawn` would give us a negative number and we wouldn't get past the earlier `kPid > 0`. We aren't saying just any old error will do.

But there's another possibility here. What would `write` do if you accidentally wrote `"hello"` for the arguments and left off `denied`? It returns 1 when it sees empty text too. If all the parent checks is the exit status, it can't tell where things went wrong. Luckily, when we wrote the program last time, we printed different messages on the two failure paths.

## Giving the Serial Test a Say Too

Open `test/boot.cmake` and find `"directory ok"` in `set(expected`. Replace everything from there through the closing parenthesis of `set(expected` with the following. Leave the code from `math(EXPR limit ...` onward alone.

```cmake
    "directory ok"
    "hello from RAM"
    "write: save failed"
    "hello from RAM"
    "file round-trip ok"
    "all processes reaped, free pages: 256")
```

We put `hello from RAM` in the test twice. Could it count the first match twice? Follow `foreach(event IN LISTS expected)` down. Once we've found the text we're looking for, we calculate the position just past its end and use `string(SUBSTRING ...)` to extract the remaining text. By the time we search again, the phrase we've already used is no longer in there.

Notice too that we're looking for pieces of text appearing in sequence. They don't have to match entire lines. If `cat` printed a few extra letters but the text we wanted happened to be in there too, we might still see the test pass. That's why I'll still be asking `host.ramfs` for help checking the file's byte count and contents later on.

```bash
cd ~/cppos-lab/mine
cmake --build build-11 --target check
tail -n 6 build-11/kernel.elf.serial.log
tail -n 6 build-11/kernel_ubsan.elf.serial.log
```

Here's the end of my serial output for the regular kernel:

```text
directory ok
hello from RAM
write: save failed
hello from RAM
file round-trip ok
all processes reaped, free pages: 256
```

If you see `usage: write NAME TEXT` here, check the arguments you just gave it. If `panic: initial process failed` comes right after the first `hello from RAM`, without even a message about the failed save, check whether the test for `external` is still in `RamFs::write`. If you get the save failure message but don't see the output from the second `cat`, go back and see whether you left off that final 1 in `run_child`.

::: warning
Don't delete the message containing `failed` from `test/boot.cmake` just to get the test to pass. We specifically want it to appear here, and it has to come between the two file reads. Even with the same exit status, without that message we can't confirm that the program got as far as calling `Save`.
:::

## Running hello One More Time

I have to admit that the serial output we just saw still doesn't answer our opening question. What did the last `cat` read? `note`. Yet the file we tried to change was `hello`. Even if someone messed up the length of `hello`, the two reads would still give us the same text as long as the contents of `note` stayed put. As for the `hello from user` you saw earlier, we hadn't tried writing to `hello` yet at that point.

Let's add another run of the program to an experimental copy. Run the following commands in your terminal and only enter the new directory once it's been created. If you've used this name before, pick a fresh one.

```bash
cd ~/cppos-lab
mkdir lab/readonly && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/readonly/
cd ~/cppos-lab/lab/readonly
pwd
```

In the copy, add the following block before `Print("file round-trip ok\n");`. I've thrown in a call to `ls` too so we can see whether anyone added another record for the same name.

```cpp
    if (!run_child("hello") || !run_child("ls")) {
        return 1;
    }
```

```bash
cmake -S . -B build-11 -G Ninja
cmake --build build-11 --target run
```

This time look only at the part after `write: save failed`. Here's what I saw in the copy:

```text
write: save failed
hello from RAM
hello from user
busy cat hello ls mark mem parent ps test worker write note
file round-trip ok
all processes reaped, free pages: 256
```

See, the `hello` we just used as a filename can start again, and it shows up only once in the directory. But let me be a little more particular. Is every single byte in the entire ELF file still the same as before? All we can say this time is that the contents needed to get as far as printing that message and exiting normally are still there. To know whether any byte of the ELF file has changed, we still need an original we can compare against byte by byte.

## Reversing the Registration Order

Type `cd ~/cppos-lab/mine` and open the `test/ramfs.cpp` we copied over in the second article. Look at `check_mounted_image`. We use an array of 513 bytes as a read-only image and give it the name `sh`. Don't go looking for that program in the directory we just listed. We're only testing the class on Linux and never actually execute the array as a program.

We try writing one letter to `sh`, then try writing zero bytes. Both calls have to return `-1`, and the address and length `find` hands back afterward must still match the originals. Look farther down. The test gives `read` a large enough receiving array and hands the bytes it reads and the original to `std::memcmp`. We give it the full 513 bytes of the original as the length, so it won't stop at a zero in the middle. In C++23, only a return value of 0 from this comparison means the contents match throughout the specified range. <RefLink :id="1" preview="std::memcmp compares a specified number of bytes at the start of two memory regions." />

There's something else you can see here. We can read 513 bytes by calling `RamFs::read` directly, but the receiving array in `cat` has only 512 bytes. If you ask `cat` to read an image that big, the fact that it won't fit tells you nothing about whether it's read-only. Read-only means we can't change its contents through `write`. Register a tiny image that fits in your receiving array and `read` will copy the bytes into it just fine.

What if we already have a writable file and then try to register a program under the same name? Go down to `check_writes`. We wrote an empty file called `s` and the very next thing we checked was `!files.mount("s", kImage)`. Since `mount` checks whether the name has already been registered, whether there's anything in the file makes no difference. Let's run this group on its own:

```bash
cd ~/cppos-lab/mine
cmake --build build-11 --target host_ramfs
ctest --test-dir build-11 -R '^host\.ramfs$' --output-on-failure
```

If it fails only after you reverse the order, look back at `index_of(name) != count_` in `mount`. Adding a check to `write` alone to reject writes to programs can't stop a duplicate name from being registered through the other entry point.

There's one more kind of write I'd like to try. We won't touch a program name at all. We'll just write to our existing `note` again, only this time the write won't go through. In the next article we'll [read back the old contents using the same name](./07-preserve.md) to see whether the failure left the file half changed.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="cppreference" title="std::memcmp" url="https://en.cppreference.com/w/cpp/string/byte/memcmp.html" />
</ReferenceCard>
