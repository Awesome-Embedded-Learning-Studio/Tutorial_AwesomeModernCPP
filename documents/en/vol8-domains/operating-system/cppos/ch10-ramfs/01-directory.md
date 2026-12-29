---
title: "Why We Need a Directory When We Can Already Start Programs by Name"
description: "Starting from the Station 9 code that looks up hello, we design an in-memory directory for the kernel that owns the program names but borrows the ELF bytes."
chapter: 10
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
  source: documents/vol8-domains/operating-system/cppos/ch10-ramfs/01-directory.md
  source_hash: cd403e2d83cda324dad36567d9f4399ae491be6a677d3bc35d0c25946fb898ef
  translated_at: '2026-12-29T06:18:04+00:00'
  engine: anthropic
  token_count: 2415
---

# Why We Need a Directory When We Can Already Start Programs by Name

If I asked you to write an `ls` for our operating system right now to list all the programs we can start, where would you look for the names?

If you remember `Spawn("hello")`, you probably think I'm making this harder than it needs to be. Last time we supplied just a name. We didn't even tell the kernel where the first instruction of `hello` was, and it ran the program just fine, didn't it? Why not read through the `kPrograms` we used to find programs back then and print each name as we come to it?

If `ls` were all we wanted, that's how I'd write it too. But at the next station we'll also let users save some text as a file. Suppose you call that file `hello`. The next time we run `Spawn("hello")`, what exactly will the kernel find? Of course we could start a separate table for ordinary files. But then every time we add another operation that uses a name, we'll have to think through the search order again and decide what to do if the same name appears in both tables.

While all we have is programs, I'd like to give one object responsibility for **which names are valid and which are already taken**. We can try a little experiment while we're at it. We'll register the same program under two different names, then change the string we used to register it and see what we've actually changed.

## Find the hello from last time

Open a Linux terminal and go back to the project you finished at Station 9. We'll generate a kernel from the original code, but this time we'll use `build-10` as the build directory. Once we change the source, you'll still have the build from the last station for comparison. Repeat both `export` lines below every time you open a new terminal. We're still using the LLVM 20 we installed at Station 1, with Clang doing the C++23 compilation as usual.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-10 -G Ninja -DBUILD_TESTING=ON
cmake --build build-10 --target check
grep -nE 'find_image|kPrograms' kernel/core/dispatch.cpp
grep -E 'hello|kPrograms|quad 0' build-10/kernel-programs/images.S
```

If all the tests passed but you didn't see `mark: running` in the terminal, that's because the terminal only reports which tests passed. We still have to look in the serial log to see whether it came between the two prints from `busy`. Press `q` to return to the command line when you're done.

```bash
less build-10/kernel.elf.serial.log
```

Go back to the output from checking `images.S` and see what follows `name_hello`. I've left out a line with a local absolute path. You should still see `data_hello:` on your machine. Immediately after it comes `.incbin` with the path to `hello.elf`.

```asm
name_hello: .asciz "hello"
end_hello:
```

You won't find a long list of numbers between `data_hello` and `end_hello`, because `.incbin` puts the bytes of `hello.elf` there for us exactly as they are. Now find `kPrograms:` further down and see which numbers we set aside for `hello`:

```asm
.quad name_hello, data_hello, end_hello - data_hello
```

Open `kernel/process/program.hpp` and compare the members of `Program` with that line. We use the first 8 bytes for the address of the name. The remaining 16 bytes fit `Image` exactly. To find the definition of `Image`, look in `kernel/process/elf.hpp`. I've included it below too. We don't need to write another copy in the project.

```cpp
struct Image {
    const unsigned char* data;
    size_t               size;
};

struct Program {
    const char* name;
    Image       image;
};
```

Those 24 bytes we read on RV64 don't contain even the `h` in `hello`. You have to follow the address in `name` to see it. To read the `0x7f` at the start of the ELF file, we have to follow `image.data` instead. Why is the last item a subtraction? `end_hello` marks the address just past the last byte of the file. Subtract the starting address marked by `data_hello` and the assembler has the file's length in bytes.

You may remember that an ELF file can have plenty of zero bytes in the middle. Read it as a string and we'd probably stop before we even got through the file header. That's why we only use `.asciz` for the name, letting the assembler add a zero at the end. For the file we put in with `.incbin`, we read exactly the length we just calculated. <RefLink :id="1" preview="The assembler uses .incbin to include the bytes of a file unchanged." />

Now look back at `kernel/core/dispatch.cpp`. The `find_image` from Station 9 starts at the first row of `kPrograms` and returns as soon as it finds a matching program name. What if it never finds one? We added `.quad 0, 0, 0` at the end of the generated assembly. The loop stops as soon as it reads a null pointer in `name`. Don't confuse that with the zero after `hello`. The zero in a string ends just one name.

I'm quite fond of this little function. It finds a name in a dozen or so lines. Try writing `hello` on two consecutive rows on paper, with the address on the first row pointing to `hello.elf` and the one on the second pointing to a different program. Our original lookup returns at the first row. We'll never find the second. Yet if the `ls` we were planning to write prints from start to finish, it'll print `hello` twice.

## Have the kernel check once at boot

We'll keep the original table. At build time we've already listed the user programs that need to go into the kernel in the build script, and each file has a definite path. Once the kernel is running, we'll register the programs in `kPrograms` one by one. If we come across a second `hello`, the kernel will refuse to go any further. We can go straight back to where we made the image and fix it, rather than waiting until a user program runs the wrong thing to find out.

You may be wondering whether we've just added a whole table out of nowhere and now have to look up each name twice. It does take a little more memory. We check for duplicates as we register programs at boot, and we still have to look them up on each launch. I haven't even changed the search algorithm. We still start at the first entry and compare names one by one. The advantage is that from now on, to ask “is this name taken?” we no longer need to know how the assembly adds zeros at the end of the table. At the next station, when we can save files of our own, we'll have a place to check the registered program names too.

We'll call this in-memory directory `RamFs`. Normally when you type `ls /usr/bin` in a terminal, you have to find `usr` under the root directory and then `bin` under `usr`. We're leaving out both levels and putting all the names in one directory. This is what's commonly called a flat directory. We wrote `hello` in `user/commands`, but `busy` in `user/diagnostics`. Even if the source files are in different directories, the programs we build into the kernel can't share a name.

> If you look up Linux ramfs, you'll find an explanation of how the kernel uses caches to store files and directory entries. Our `RamFs` is much smaller and also uses only memory. We fix the size of the directory when we write the class, so it doesn't have to keep asking the page pool for memory as more files arrive. I've linked the original Linux article at the end for comparison. <RefLink :id="2" preview="Rob Landley describes how Linux ramfs uses the page cache and dentry cache." />

## How many letters fit in one name

Create `kernel/fs` in `mine`. We'll put the capacities in `fs_config.h`. The process table will also need to get the name length from here later.

```bash
cd ~/cppos-lab/mine
mkdir -p kernel/fs ~/cppos-lab/lab
```

```cpp
#pragma once

#include <stddef.h>

namespace fs {
inline constexpr size_t kNameSize     = 16;
inline constexpr size_t kMounts       = 16;
inline constexpr size_t kListCapacity = kMounts * kNameSize;
}
```

Save your changes. The two `16`s happen to be equal, but I suggest giving each one a unit. We've reserved 16 **bytes** for a name. Take away the terminating `\0` and we have room for only 15 visible ASCII characters. `kMounts`, on the other hand, controls how many programs fit in the directory. We've allowed for 16 **entries**. If you want room for more programs later, just change the second number.

How large an array do we need to put all the names on one line? Try it with two names of maximum length. The letters alone take 30 bytes, plus a space between the names and a zero at the end. We're still using 32 bytes, just as we were when each name had a zero of its own. Now try adding another name. The old final zero becomes a space, and we still leave a zero after the new name. So multiplying the first two numbers gives us `kListCapacity`. When we write `ls`, we'll see where the directory stops writing and who has to supply that last zero.

Next, create `kernel/fs/ramfs.hpp` and write the class definition below. The kernel uses the functions under `public`. To see what actually goes into the directory, look at `Entry` under `private`.

```cpp
#pragma once

#include <stddef.h>

#include "kernel/fs/fs_config.h"
#include "kernel/process/elf.hpp"

class RamFs {
public:
    [[nodiscard]] bool  mount(const char* name, Image image);
    [[nodiscard]] Image find(const char* name) const;
    [[nodiscard]] int   list(char* data, size_t capacity) const;

private:
    struct Entry {
        char  name[fs::kNameSize];
        Image image;
    };

    [[nodiscard]] static bool valid_name(const char* name);
    [[nodiscard]] size_t      index_of(const char* name) const;
    Entry&                    append(const char* name);

    Entry  entries_[fs::kMounts]{};
    size_t count_        = 0;
    size_t listing_size_ = 0;
};
```

## Why only the name gets an array

Compare `Entry` with the earlier `Program`. The old `name` was a pointer. Now it has space of its own for characters. Suppose you fill an array with `hello`, pass it to `mount`, and change that same array to `ps` after registration. Will the first name change along with it? As long as we copy the letters into `Entry` when we register it, the directory will still hold `hello`. That's what I mean when I say the directory owns the name.

But look at `image`. Why is it still a pointer and a length? Because the contents of the ELF file are already in memory along with the kernel. As long as the kernel is using our directory, that original read-only data will still be there. We can just store its address and length and read it from there when we need to load the program. That's what we mean by borrowing. Give the same ELF file two names and we use one extra directory entry, but there's still only one copy of the ELF file in memory.

::: warning
If you create a temporary byte array in a function, pass its address to `mount`, and try to start the program after leaving the function, we're in trouble. In C++23, the storage duration of an ordinary local array ends when its enclosing block ends. Writing the pointer as `const unsigned char*` only says we can't change the bytes through it. It doesn't extend the array's storage duration. <RefLink :id="3" preview="Automatic and static storage duration in C++." />
:::

There's no rush to define the functions. First I'd like you to try something on Linux. What's the difference between copying a name and copying a pointer? We'll write the experiment here:

```text
~/cppos-lab/lab/entry.cpp
```

To avoid changing `private` to `public`, I wrote a separate little structure just like `Entry` in the experiment. We'll also let the compiler check whether the header we just wrote is usable.

```cpp
#include <cstdio>
#include "kernel/fs/ramfs.hpp"

struct Sample {
    char  name[fs::kNameSize];
    Image image;
};

int main() {
    static constexpr unsigned char kBytes[] = {0x7f, 'E', 'L', 'F'};
    Sample a{"hello", {kBytes, sizeof(kBytes)}};
    Sample b = a;
    a.name[0] = 'H';
    std::printf("%s %s, same bytes: %d\n", a.name, b.name, a.image.data == b.image.data);
    std::printf("entry: %zu, directory: %zu\n", sizeof(Sample), sizeof(RamFs));
}
```

If you've kept the experiment from Station 1, `lab/entry` is already a directory. We'll give the executable another name, `ramfs-entry`, and leave the original directory alone.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ../lab/entry.cpp -o ../lab/ramfs-entry
../lab/ramfs-entry
```

Here's what I got on 64-bit Linux:

```text
Hello hello, same bytes: 1
entry: 32, directory: 528
```

Look, we changed the first letter in `a`, but `b` still has the lowercase letter, and the two addresses compare equal. Where does the `528` on the second line come from? Multiply 32 bytes per entry by 16 and add two counters of 8 bytes each. That's exactly the directory size I measured this time. Don't take it as a requirement for every C++ platform, and certainly don't add in the sizes of the ELF files.

What do our two counters count? Once you register `hello` and `ps`, `count_` counts those two entries, while `listing_size_` counts the 8 bytes occupied by `hello ps`, including the space in the middle. If you try to register `hello` again, I want both numbers to stay exactly as they are. We'll [write mount in the next article](./02-mount.md) and try that failed registration in particular.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="GNU Binutils" title="Using as: .incbin" url="https://sourceware.org/binutils/docs/as/Incbin.html" />
<ReferenceItem :id="2" author="Rob Landley" title="Ramfs, rootfs and initramfs" url="https://docs.kernel.org/filesystems/ramfs-rootfs-initramfs.html" />
<ReferenceItem :id="3" author="cppreference" title="Storage duration and linkage" url="https://en.cppreference.com/w/cpp/language/storage_duration.html" />
</ReferenceCard>
