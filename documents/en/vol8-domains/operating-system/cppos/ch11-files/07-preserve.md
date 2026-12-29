---
title: "Reading Back the Original Contents After a Failed Save"
description: "We'll try both an oversized write and an out-of-bounds address on the same note, check the file length and every byte, then fill all eight slots and try rewriting a file."
chapter: 11
order: 7
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch11-files/07-preserve.md
  source_hash: e200bb53bbea5f6dc5029fc21ce2b224f11e7f438b3783e4463f99cd522c513f
  translated_at: '2026-12-29T06:10:50+00:00'
  engine: anthropic
  token_count: 3103
---

# Reading Back the Original Contents After a Failed Save

Let's bring back [a few lines from the serial output last time](./06-read-only.md):

```text
hello from RAM
write: save failed
hello from RAM
```

If I showed you just these three lines, you'd probably think we'd already tried this and read back the original text even though the second write failed. But open `user/diagnostics/parent.cpp` and take a look. The arguments to the failed write were `hello denied`, while both reads were of `note`. What we established was that saving under a program's name fails and we can still read `note` alongside it. If we got halfway through writing to `note` itself before failing, that program really couldn't tell us.

I'd like you to stick to one name, `note`, from start to finish. In the terminal we'll save some contents with a zero in the middle, then make a second save to the same file fail. When you read `note` back, the length has to match the first write and even the letter after the zero has to stay the same. Back in our own kernel, we'll try again with the `hello from RAM` that `write` has already saved.

## Which Statement We Need to Fail

Go back to the project you wrote by hand and open `kernel/fs/ramfs.cpp`. I'd suggest working backward from the line with `storage_[entry.slot][i]` to see where there's still time to return `-1`. We're starting with a `note` we've already written, so this time `index_of` can find the name and `external` in the directory entry is a null pointer.

```bash
cd ~/cppos-lab/mine
less kernel/fs/ramfs.cpp
```

You'll find that even a full directory can't make this save fail. We're changing an existing file and don't need a new spot at all. An invalid name won't do either, because then we'd no longer be testing the original name. Look a little farther up at the conditions at the start of `write`. We can report a length one byte over the limit, or supply a null pointer while asking to write one byte. Whichever you choose, the function should return `-1` right here.

So why not just use `"x"` for the contents and pass in a length of 513? It'll return before it reads anything anyway. I'd rather not write a test like that. If we ever put the check in the wrong place and the program really does try to read the 513th byte, that array isn't nearly long enough. We can spare a few hundred bytes. Let's actually give it contents one byte over the limit.

## Making Changes Show Up on the Next Read

Press `q` to return to the terminal and create `preserve.cpp` in our lab directory. All we need this time are `RamFs` and the `Check` we wrote earlier, so we don't have to start the emulator. Here's the complete little Linux program. We'll compile it as C++23.

```bash
cd ~/cppos-lab/lab
```

```cpp
#include <cstdio>
#include <cstring>

#include "kernel/fs/ramfs.hpp"
#include "test/check.hpp"

namespace {
constexpr char kOriginal[] = {'x', '\0', 'y'};

void verify(const RamFs& files)
{
    char out[] = {'!', '!', '!', '!'};
    const int n = files.read("note", out, sizeof(out));
    Check(n == 3);
    Check(std::memcmp(out, kOriginal, sizeof(kOriginal)) == 0);
    Check(out[3] == '!');
    std::printf("note: %d bytes, %c %d %c, next: %c\n", n, out[0], out[1], out[2], out[3]);
}
}

int main()
{
    RamFs files;
    Check(files.write("note", kOriginal, sizeof(kOriginal)) == 3);
    verify(files);
    char large[fs::kFileSize + 1]{};
    large[0] = 'Z';
    Check(files.write("note", large, sizeof(large)) == -1);
    verify(files);
    Check(files.write("note", nullptr, 1) == -1);
    verify(files);
    char small[] = {'!', '!'};
    Check(files.read("note", small, sizeof(small)) == -1);
    Check(small[0] == '!' && small[1] == '!');
    Check(files.write("note", large, fs::kFileSize) == static_cast<int>(fs::kFileSize));
    Check(files.find("note").size == fs::kFileSize);
    std::puts("512 accepted, 513 refused");
}
```

Let's compile it. If the compiler says it can't find `test/check.hpp`, see whether you're still in `lab/readonly` from last time. Only once you're back in `lab` does `-I../mine` point to the project you wrote by hand alongside `lab`.

```bash
cd ~/cppos-lab/lab
clang++ -std=c++23 -I../mine preserve.cpp ../mine/kernel/fs/ramfs.cpp -o preserve
./preserve
```

I got three identical lines, one for the read after writing the original, one after handing over 513 bytes, and one after passing a null pointer:

```text
note: 3 bytes, x 0 y, next: !
note: 3 bytes, x 0 y, next: !
note: 3 bytes, x 0 y, next: !
512 accepted, 513 refused
```

Look inside `verify`. Every time we read, we start with a fresh array filled with exclamation marks. Suppose you kept using the array that held the original last time and the next `read` reported the right length but didn't copy a single byte. What would happen? The array happens to have the right answer left in it, so of course the comparison passes. With the array full of exclamation marks, we'll notice even one missing letter.

If we only want to read three bytes, why did we leave a fourth position? If you helpfully added a zero for the caller when you wrote `read`, the first three bytes could be right and the return value could be 3, but the exclamation mark in the fourth position would be gone. I want to catch a write of one extra byte too. We've given it a large enough array that even if the program really writes one byte too many, it's still within the space the test provided.

Now look at why we're using `std::memcmp` here. Suppose we changed the `y` after the zero to `z`. A C string comparison function would stop at the zero. We explicitly pass `sizeof(kOriginal)`, so even the last letter has to be compared. I wrote out the three characters individually when I initialized the array, so the array size is 3. If you change that to `constexpr char kOriginal[] = "x\0y";`, C++23 will add a trailing zero as well, making `sizeof` 4. <RefLink :id="1" preview="Comparing memory contents over a specified byte count." /><RefLink :id="2" preview="A string literal can contain an embedded zero, and its array also has a trailing zero." />

At the end we deliberately give the same `large` array another turn, only this time we pass 512. If you wrote greater than or equal instead of `size > fs::kFileSize`, both earlier rejections would happen just as we expected, yet 512 wouldn't get through. When I test an upper limit, I generally keep the case that just fits too, so we don't end up rejecting valid input as well.

## What Happens If We Change the Length Too Early

Just looking at passing results is a little dull. Let's make the test fail once. In the terminal, make another copy of `ramfs.cpp` in the lab directory. We'll also have to change the last source file in the compile command below to the copy. If you've done this experiment before, give the copy a fresh name so you don't overwrite your earlier changes.

```bash
cd ~/cppos-lab/lab
cp -i ../mine/kernel/fs/ramfs.cpp early.cpp
```

In the copy, temporarily insert the following lines just after the opening brace of `int RamFs::write(...)` and before the first statement that checks the arguments. All I want to simulate is someone intending to replace the old contents, finding the existing writable file, and clearing the length to zero before checking the arguments. Leave the original checks and copying code that follow in place.

```cpp
    if (valid_name(name)) {
        const auto old = index_of(name);
        if (old != count_ && entries_[old].external == nullptr) {
            entries_[old].size = 0;
        }
    }
```

```bash
clang++ -std=c++23 -I../mine preserve.cpp early.cpp -o early
./early
```

The first time we successfully write three bytes, the original function sets the length back to 3 after copying, so the first `verify` still passes. The second time, when we supply contents that are too long, the function has already cleared the length to 0 by the time it discovers they won't fit and returns `-1`. See, the line that checks the return value still passes, but `Check(n == 3)` fails in the `verify` immediately afterward. The file and line number `Check` reports point to where we noticed the problem. The statement we just broke is in another file altogether.

::: warning
This time we deliberately made `Check` terminate the program. Once you see `check failed`, you can go back and run the original `./preserve` again. Don't put `early.cpp` back into the project you wrote by hand. Even if the original three bytes are still in the array, once the length is zero the caller can no longer read them.
:::

## The User Address Can Be Wrong Too

Now think about that example with 513 bytes. If we moved it into a user program, could we exercise the same line of code? Open `kernel/fs/files.cpp`. There's a `kSize > sizeof(data)` right at the beginning of `TransferFile`. This time the kernel turns down the request without even fetching the filename. Testing the directory on its own on Linux lets us get at the code behind that check.

But if we call `files.write` directly in the terminal, we can't test how the kernel handles an incorrect address from a user program. So let's make one more copy and have our own `parent` submit a request with a perfectly good length but an address range that crosses the upper bound. If you remember the third article, we tried reading a file when it wouldn't fit in user memory. Now let's go the other way and see what happens if we can't fetch all the contents when writing a file.

```bash
cd ~/cppos-lab
mkdir lab/save-again && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/save-again/
cd ~/cppos-lab/lab/save-again
pwd
```

Check that you've successfully created a fresh lab directory. Add the following lines alongside the original headers at the top of `parent.cpp`. I want to use `Invoke` to pass the numeric address directly, so I'm including that little bit of user-side calling code from earlier too.

```cpp
#include "kernel/abi/syscall.hpp"
#include "kernel/device/rv64/cpu.hpp"
#include "kernel/fs/fs_config.h"
#include "kernel/memory/page_config.h"
```

Find `Print("file round-trip ok\n");` and add the following code between it and `return 0;`. We've already had `write` write `note`, so we'll use the contents it just wrote as our original. I didn't write a separate `SaveAddress` because this experiment is the only place we need to give an address we can't read all the way from.

```cpp
    constexpr char kExpected[] = "hello from RAM";
    constexpr char kName[] = "note";
    char large[fs::kFileSize + 1]{};
    char out[fs::kFileSize]{};
    const auto unchanged = [&]() {
        if (Load(kName, out) != static_cast<long>(sizeof(kExpected) - 1)) {
            return false;
        }
        for (size_t i = 0; i < sizeof(kExpected) - 1; ++i) {
            if (out[i] != kExpected[i]) {
                return false;
            }
            out[i] = '!';
        }
        return true;
    };
    if (!unchanged() || Save(kName, large, sizeof(large)) != -1 || !unchanged()) {
        return 1;
    }
    const long result = rv64::Invoke(Call::kSave, reinterpret_cast<uintptr_t>(kName),
                                     memory::kUserTop - 2, 3);
    if (result != -1 || !unchanged() || !run_child("cat", kName)) {
        return 1;
    }
    Print("old note survived both saves\n");
```

If the `[&]()` notation is still a little unfamiliar, think of `unchanged` as the name we're giving this piece of checking code. Each time you call `unchanged()`, you read again into the outer `out` array. As soon as we compare a letter, we change that position to an exclamation mark so that the next read won't find the previous right answer in the receiving array. `sizeof(kExpected) - 1` gives us the 14 bytes we actually wrote. Don't count the trailing zero.

On the second try we deliberately pass a length of just 3. It doesn't exceed the size of the temporary array, and the name comes through just fine too. Only when the kernel goes looking for the contents does it discover there isn't room for three bytes starting at `kUserTop - 2`. Look back at the left of the question mark in `TransferFile` now. This is where `caller.space.read` returns `false`, and the function on the right that changes the file never gets a chance to run.

```bash
cmake -S . -B build-11 -G Ninja
cmake --build build-11 --target check
tail -n 4 build-11/kernel.elf.serial.log
```

Here are my last few lines:

```text
file round-trip ok
hello from RAM
old note survived both saves
all processes reaped, free pages: 256
```

Notice that this time `hello from RAM` comes after `file round-trip ok`. If all you see are the two earlier occurrences, check that you've opened the log from the copy. If it stops just past `file round-trip ok`, add a `Print("long save checked\n");` before `rv64::Invoke`. That'll tell you whether the first check with the oversized write went wrong or the trouble came when we fetched data from the user address.

## When All Eight Slots Are Taken

Let's return to `~/cppos-lab/mine`. Take another look at `check_capacity` in `test/ramfs.cpp`. We use all eight rows of storage here and fill each one with 512 bytes, using the first letter of each name as its last byte. When we go back and look up each name, the last byte can tell us whether two files ended up using the same row. If you filled all eight files with zeros, we might get the row numbers wrong without even noticing.

Give it a new name, `overflow`, at this point and `write` should return `-1`. Immediately afterward we also need to use `find` to see whether the name was left in the directory. If you call `append` before checking for room, we've used up even the directory entries by now, so we'll write past the end of the directory array. Yet try changing the first file to `ok` and we can still read back the two bytes we just wrote. How can we write when we don't have a single free spot? We're changing an existing file, so we still use the row we allocated to it on its first write.

Now run the whole station in the project you wrote by hand. I checked the output below on Arch Linux, compiling and linking with Clang and LLD 23.1.7 and building with CMake 4.5.2. I also used QEMU 11.2.0 and OpenSBI 1.8.1. You don't need to tweak the program IDs or timings to match mine.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-11 -G Ninja -DBUILD_TESTING=ON
cmake --build build-11 --target check
tail -n 6 build-11/kernel.elf.serial.log
```

Both `host.ramfs` and `host.line` ran here, followed by boot tests for both kernels. Here's what CTest reported:

```text
100% tests passed out of 8
```

Older versions of CTest, such as 3.28.3, may give the final tally as `100% tests passed, 0 tests failed out of 8`. All we care about is whether all eight passed. Even the punctuation doesn't have to match the output above.

If you only ran seven tests, list their names with `ctest --test-dir build-11 -N` and see whether the `host.line` we added later is missing. If you see eight but both kernels are looking for the same old directory listing, check whether you added `cat` and `write` to the line of program names in `mine/test/boot.cmake`. Make sure you didn't leave out the message from the second file read either.

There's a very practical condition behind our ability to keep the old contents intact here. Follow the code that saves a file. Every check that can report failure to the caller finishes before we touch the original file. After that we just write the prepared bytes into a fixed array and record how many we wrote. If we were writing to a disk and the device didn't report an error until halfway through the write, we'd have to come up with something else. We haven't tested multiple processors changing the same file at the same time here either, and we certainly can't recover files after a power loss.

## Which Project to Keep for the Next Station

The one you want to keep now is `~/cppos-lab/mine`. Open `user/diagnostics/parent.cpp` and check that after `directory ok` we start `write`, then `cat`, then the `write` that tries to write to `hello`, then the `cat` that reads `note` again, in that order. Once we've printed `file round-trip ok`, we should `return 0;`. If you temporarily tried two spaces, restore the text to `hello from RAM`. We've already replaced the extra directory listing from `ls` with `cat`. Don't delete the original call to `ls` before `directory ok`.

Leave the changes we made under `lab` there. If you've done all the experiments in copies, there's no code to restore in the project you wrote by hand. Keep both the extended `test/ramfs.cpp` and the new `test/line.cpp`, and don't leave `ramfs` or `line` out of the test list. Next time, once we get a whole line of text from the serial port, we'll need the `Command` we just used to parse filenames. We'll still need to run the original tests for spaces.

Take one more look at `test/boot.cmake`. You should still find `write: save failed` between the two occurrences of `hello from RAM`. Earlier, to look at zero bytes, we had `cat` read the file before we wrote it. You should only see that `cat: read failed` in the experimental log under `lab/cat-bytes`. We'll wait until we've written the input code at the next station to replace the original startup program and serial test.

Right now, if you want to replace `hello from RAM` with something you just thought up, you still have to open `parent.cpp`, change the arguments passed to `write`, and then build the kernel all over again. I'm getting tired of that too. At the next station we'll [write a shell of our own](../ch12-shell/index.md) and let the program wait for you to type that sentence over the serial port.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="cppreference" title="std::memcmp" url="https://en.cppreference.com/w/cpp/string/byte/memcmp.html" />
<ReferenceItem :id="2" author="cppreference" title="String literal" url="https://en.cppreference.com/w/cpp/language/string_literal.html" />
</ReferenceCard>
