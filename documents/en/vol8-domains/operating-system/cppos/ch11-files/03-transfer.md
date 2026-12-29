---
title: "Moving Bytes In and Out with Save and Load"
description: "We'll define the arguments for our file system calls, check names and contents through the caller's page table, and try a read from user mode that crosses the top of the stack."
chapter: 11
order: 3
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch11-files/03-transfer.md
  source_hash: e6347271493954b91479aefa01042dde2c391351b361d87aa2bea7c3d7a13278
  translated_at: '2026-12-29T06:08:32+00:00'
  engine: anthropic
  token_count: 2569
---

# Moving Bytes In and Out with Save and Load

Now that [we've tried reading and writing on Linux](./02-storage.md), I'd like to move `files.write("note", text, 3)` from our test program into a user process. Try putting that line in `parent` and you'll find we can't even get past the first word, `files`. We could add `RamFs files;` to `parent` to get an object, but once `cat` adds a line just like it, which directory are the two of them reading and writing?

We need the kernel to use the `files_` inside `Kernel`. Last time we asked the kernel to write to the serial port, we had to tell it which address to start fetching bytes from and how many to fetch. This time we'll give it a filename too, so it knows which file to save those bytes in. What about reading a file? We still have to supply an address and a byte count, only this time they're for the array that will receive the contents. Once the kernel is done, we'll ask it how many bytes it actually read.

## Taking Two More System Call Numbers

Back to the terminal. We'll keep using the C++23 project we configured earlier.

```bash
cd ~/cppos-lab/mine
```

Insert these two lines between `kList` and `kInvalid` in `Call`. We need to leave number 0, `kWrite`, for the original serial output. Two articles from now you'll see why. We'll be reading a file and writing to the serial port in the same program.

```cpp
    kLoad    = 9,
    kSave    = 10,
```

To save `abc`, we'd write `Save("note", "abc", 3)` in the user program. Here `note` is a null-terminated name. We don't pass its length separately. But the data that follows counts as 3 bytes even if you put a zero between `a` and `c`. To read it back, we'll write `char out[8];` and pass the array we've prepared to `Load("note", out)`. I've lined up the contents of the same registers for both calls so you can compare them.

| On entry to the kernel | Saving a file | Reading a file |
| --- | --- | --- |
| `a7`, or `args.call` | `kSave`, 10 | `kLoad`, 9 |
| `a0`, or `args.first` | User address of the name | User address of the name |
| `a1`, or `args.second` | Where the data comes from | Where the data goes |
| `a2`, or `args.third` | Length to save, 3 | Capacity of the receiving array, 8 |

That last row tells us why we can't always return the third argument unchanged. We only wrote 3 bytes. Even if you bring an array that can hold 8, you should still get 3 back after the read. If the kernel returns 8, the person who wrote the file certainly has no idea what's in those last 5 positions.

## Making These Calls from a User Program

Open `user/runtime/runtime.hpp` and start a new group after `#include <stdint.h>` with `#include <span>`. Add the declarations for reading and writing files after the declaration of `List()`:

```cpp
long              Load(const char* name, std::span<char> output);
long              Save(const char* name, const char* data, size_t size);
```

We'll also do a little experiment with an out-of-bounds address, so add one more line after the existing declaration of `WriteAddress`. It takes the numeric value of an address, which saves us from trying to put together an array out of objects that don't even exist for our experiment.

```cpp
long LoadAddress(const char* name, uintptr_t address, size_t capacity);
```

Next open `user/runtime/runtime.cpp`. We'll need `span` here too. Find the line that already includes `stdint.h`, leave a blank line, and add `span`:

```cpp
#include <stdint.h>

#include <span>
```

Go down to the closing brace at the end of `List`. Put the following code between that brace and the next function, `Yield`.

```cpp
long LoadAddress(const char* name, uintptr_t address, size_t capacity) {
    return rv64::Invoke(Call::kLoad, reinterpret_cast<uintptr_t>(name), address, capacity);
}

long Load(const char* name, std::span<char> output) {
    return LoadAddress(name, reinterpret_cast<uintptr_t>(output.data()), output.size());
}

long Save(const char* name, const char* data, size_t size) {
    return rv64::Invoke(Call::kSave, reinterpret_cast<uintptr_t>(name),
                        reinterpret_cast<uintptr_t>(data), size);
}
```

We're using C++23 here. `std::span<char>` has been around since C++20. Think of it as the starting point and character count of a contiguous sequence of characters. We passed `out` directly just now, and the span got the number 8 from the array. If you pass an array to a function that takes only a `char*` and don't think to work out the capacity until you're inside, it's too late to measure that pointer with `sizeof`. We'll pass the range while we still know the array's size, then just call `data()` and `size()` inside `Load`. <RefLink :id="1" preview="std::span refers to a contiguous sequence of elements, and size returns the element count." />

You may think I've made things a little lopsided. We use a `span` to read a file, so why pass the two pieces separately when we write? When we implement `write` shortly, we'll need to pick the file contents out of an argument string. Since we'll already have worked out where the text starts and how long it is, we can pass both straight to `Save`. Even if you change both sides to use `span`, we'll still have to give `Invoke` the address and length separately before `ecall`.

To see exactly how things end up in the registers, look at `Invoke` in `kernel/device/rv64/cpu.hpp`. We put the call number first when we write the call, but `Invoke` moves it to the fourth argument when it passes it on to `EnvironmentCall`. Now look at `cpu.S` in the same directory. The `mv a7, a3` puts it in the position shown in the table above. This time we use exactly the three argument slots we left ourselves last time, so we don't need to add a single line of assembly.

## How the Kernel Gets the Filename

Open `kernel/fs/files.hpp` and add this line after the declaration of `ListFiles` at the end of the file. We already included the process and directory headers last time, so we have `Process` available.

```cpp
long TransferFile(RamFs& files, const Process& caller);
```

Open `kernel/fs/files.cpp`. We'll need the system call numbers this time, so add `syscall.hpp` just above the line that includes the serial port header:

```cpp
#include "kernel/abi/syscall.hpp"
#include "kernel/drivers/console.hpp"
```

Append the following function to the file. I deliberately put both directions together. Look above and below `if (args.call == Call::kSave)` and see how far we get before we touch the file.

```cpp
long TransferFile(RamFs& files, const Process& caller) {
    char         name[fs::kNameSize];
    char         data[fs::kFileSize];
    const auto&  args  = caller.context.args;
    const size_t kSize = args.third;
    if (kSize > sizeof(data) || !caller.space.string(name, args.first, sizeof(name))) {
        return -1;
    }
    if (args.call == Call::kSave) {
        return caller.space.read(data, args.second, kSize) ? files.write(name, data, kSize) : -1;
    }
    const int kRead = files.read(name, data, kSize);
    return kRead >= 0 && caller.space.write(args.second, data, kRead) ? kRead : -1;
}
```

Walk through `Save("note", "abc", 3)`. The temporary array we've prepared for the kernel has only 512 bytes, so we have to see whether `args.third` exceeds that number. Then we ask the current process's `space.string` to fetch the name at the user address. As before, we fetch one byte at a time, stopping at the terminating zero. We give it the full size of `name`, 16. If we get through the 16th byte without finding a zero, the request fails.

What about a name consisting of just a space? You won't find any code in `Space::string` that rejects spaces. All we've checked so far is whether we can read a terminated string of characters from this process's memory. Only once we reach `RamFs::write` do we check the name against the directory's requirements. Even if the user program has already checked it, the kernel can't count on every caller having written the same checks.

For the contents we can't use `string` anymore. If you hand us `a`, zero, `c`, how would `string` ever get to `c` if it stopped at the zero? We have `space.read` fetch all 3 bytes from the user and put them in the kernel's `data`. Look at `files.write` to the right of the question mark. We call it only if we got all 3 bytes first. The temporary array only has to last for this function call because last time we made the directory copy the contents itself.

Going the other way, when we read a file we have `files.read` fill the kernel's temporary array. The length we just looked up is 3, and 3 is what we pass to `space.write` next. The 8 you passed in no longer comes into it. What if we didn't find the file? This time `kRead` holds a negative number. We have to stop before it turns into an unsigned length. Follow `&&` to the right. We touch user memory only if `kRead >= 0` on the left is true.

::: warning
If you mix up the directions of `space.read` and `space.write`, ask yourself whose memory we're accessing. Saving a file means reading the user's memory, while retrieving a file means writing to the user's memory. Don't cast the number the user supplied to a kernel pointer and read or write through it directly, even if both addresses print out the same.
:::

## Just One Byte Short

Take a look at the `Space::check` we wrote earlier in `kernel/memory/space.cpp`. We check from `address` all the way to the end of the range we'll use this time. If it crosses a page boundary, checking the permissions of the first page isn't enough. We have to go on to the next one. For each page we have to check whether its page table entry allows user access. When the kernel writes back, we have to check the page's writable bit too. If you've forgotten what those bits mean, take another look at the page table diagram from the MIT course. <RefLink :id="2" preview="The user-access bit and read/write permissions in RISC-V page table entries." />

I'd especially like you to look at that subtraction. We've already ruled out a starting address greater than or equal to `kUserTop`. Now we compare the remaining space, `kUserTop - address`, with the length. Start writing at `kUserTop - 2` and you have only two positions left. The third byte is out of bounds. We compare the length with the remaining space to avoid adding an enormous length to the address and getting a small number as the sum wraps around.

Now look at `Space::write`. We check the entire range before copying page by page. So even if the file has 3 bytes and you've left it only two positions before the upper bound, we won't write two bytes and only then report an error. What if you report a capacity of 513? Even if the file holds just 3 bytes, we won't get as far as `files.read`. Look back at the start of `TransferFile`. We compared the capacity with the size of the temporary array before we even looked up the file. The underlying `RamFs::read` itself sets no such upper limit on the receiving array.

## Letting the Dispatcher Find Us

Find `Kernel::system_call` in `kernel/core/dispatch.cpp` and insert the following code before `case Call::kInvalid:`. The `kList` above it already has its own `return`. Don't put the new code before that `return`.

```cpp
    case Call::kLoad:
    case Call::kSave:
        args.first = TransferFile(files_, caller);
        return;
```

We're using the same handler for both call numbers. Don't add a `break` after `kLoad` or we'll end up past the `switch` reporting failure. There's a question of timing here too. On entry `args.first` holds the address of the filename, so we have to wait until `TransferFile` has finished using it before writing the return value back to the same place.

You can build now. We haven't added any new programs yet, so the boot checks from the previous station should still work. If the compiler says it can't find `kSave` in `Call`, check whether you edited the header of the same name in the reference project instead. If the linker still can't find `TransferFile`, compare the `const Process&` in the declaration and definition, then check whether the definition ended up inside another function.

```bash
cd ~/cppos-lab/mine
cmake --build build-11 --target check
```

## Trying the Calls in a Real User Program

None of the existing tests call `Save` or `Load`, so we still need to try them. I'll keep the experiment in a copy so `parent` doesn't write `note` ahead of time and get in the way of watching the first write. In the terminal, copy your sources with the following commands, leaving out the existing build directories. If `mkdir` says the directory already exists, pick a new name for the copy and change the paths below accordingly.

```bash
cd ~/cppos-lab
mkdir lab/transfer && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/transfer/
cd ~/cppos-lab/lab/transfer
pwd
```

Check that the path `pwd` prints ends in `lab/transfer`. We'll need `memory::kUserTop` in the copy of `parent.cpp`, so add this line at the top of the file above the line that includes `runtime.hpp`:

```cpp
#include "kernel/memory/page_config.h"
```

Now find `Print("directory ok\n");` at the end of `Main`. Insert the following code between that print statement and the original `return 0;`.

```cpp
    char out[8]{};
    if (Save("note", "abc", 3) != 3 || Load("note", out) != 3 ||
        out[0] != 'a' || out[1] != 'b' || out[2] != 'c') {
        return 1;
    }
    if (LoadAddress("note", memory::kUserTop - 2, 3) != -1) {
        return 1;
    }
    Print("transfer and range ok\n");
```

This time we're deliberately claiming a capacity of 3. If you give it 2, `files.read` will notice the entire file won't fit and return straight away. We'll never get around to checking the address. See how we even have to choose the number we give the preceding function carefully if we want to exercise that later call to `space.write`?

```bash
cmake -S . -B build-11 -G Ninja
cmake --build build-11 --target run
```

Here's what I saw at the end of the serial output:

```text
directory ok
transfer and range ok
all processes reaped, free pages: 256
```

If you see `panic: initial process failed`, put a `Print("read back ok\n");` between the two `if` blocks. Build and run again. If even the line we just added is missing from the serial output, check the return values of the save and the normal read separately. If you see that line before the failure, check the upper address bound and the length of the last read instead.

When you're done with the experiment, type `cd ~/cppos-lab/mine`. In the next article we'll [have the parent process start write](./04-write.md) instead of making `parent` handle both saving and reading all by itself.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="cppreference" title="std::span" url="https://en.cppreference.com/w/cpp/container/span.html" />
<ReferenceItem :id="2" author="MIT 6.1810" title="Virtual memory" url="https://pdos.csail.mit.edu/6.1810/2024/lec/l-usingvm.pdf" />
</ReferenceCard>
