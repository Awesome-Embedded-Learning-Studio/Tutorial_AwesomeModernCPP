---
title: "Setting Aside Storage Next to the Directory and Saving Files by Name"
description: "We'll give RamFs eight slots for writable files, create or replace entire files by name, and check lengths, capacity, and read-only images on Linux."
chapter: 11
order: 2
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch11-files/02-storage.md
  source_hash: 695651c9a799c3b3d6d144b7dc78072c78a86d9f63df6d7857e62f4a4bc75dc0
  translated_at: '2026-12-29T06:08:32+00:00'
  engine: anthropic
  token_count: 3483
---

# Setting Aside Storage Next to the Directory and Saving Files by Name

Let's pick up where we left off [when we changed a letter last time](./01-directory.md). Once I hand `abc` to the directory, I want to be free to do whatever I like with the original array and still have you get `abc` when you read `note`. But let's not get carried away and stuff the `hello.elf` we registered earlier into a little array too. Measure the size of that program in the terminal and you'll see why.

```bash
cd ~/cppos-lab/mine
wc -c build-11/kernel-programs/hello.elf
```

If you can't find the file, build the project from last time with the commands in the previous article. `wc -c` prints the byte count for the whole file. Don't just count the letters in that one line, `hello from user`. We're handing the loader an ELF file, complete with the file header, program headers, and contents of all the segments. We're planning to set aside 512 bytes per writable file. Now you can see why we need to keep the two kinds of content separate.

## How Much Space to Give Each Name

Let's lay it out on paper. Suppose you've already registered `hello` and `ls`, then written a file called `note`. Their directory indices are 0, 1, and 2, respectively. Which slot in writable storage would you like `note` to occupy? I'd like it to be slot 0. The first two programs already have contents of their own and have no need for space in our new array.

If we used the directory index to locate the storage, we'd have wasted two slots already. Now try it with the directory from Station 10. It already has nine programs alone. I'm only planning to set aside eight slots for writable files, with indices from 0 to 7. If we used directory index 9 to write the very first file, we'd be out of bounds right off the bat.

So we'll record a separate row number, `slot`, in the directory entry for the storage area. To find a file, we'll look up the name in the directory as before. Only once we've found the directory entry do we look at the row number it holds. Bigger file systems also use the name to find a record and the record to find the contents. Here we put the location right in the record to save ourselves another table lookup. <RefLink :id="1" preview="How names in Unix directories map to file records." />

In `mine`, open `kernel/fs/fs_config.h` and replace its contents with the following. I've kept the 16 bytes we set aside for a name at the previous station. The final zero has to fit in the last position, so you can actually use at most 15 bytes.

```cpp
#pragma once

#include <stddef.h>

namespace fs {
inline constexpr size_t kNameSize     = 16;
inline constexpr size_t kFileSize     = 512;
inline constexpr size_t kMounts       = 16;
inline constexpr size_t kFiles        = 8;
/** @brief All names, separators and a caller-supplied terminator. */
inline constexpr size_t kListCapacity = (kMounts + kFiles) * kNameSize;
}
```

Try working out `kListCapacity` yourself. With every spot taken, we'll have 24 names. At the maximum of 15 bytes apiece, the names alone take up 360 bytes. Put a space between each pair of adjacent names and there go another 23 bytes. Who gets the last byte? Last time we added a zero at the end so `ListFiles` could call `Print`. Including that, we need 384 bytes. If you enlarge the directory but forget to change `kListCapacity`, you won't notice anything wrong the first few times you use `ls`. The trouble starts once you have more names.

## Where to Keep the File Length

Next we'll change `kernel/fs/ramfs.hpp`. This time I've included the entire class declaration below so you can compare it with the original members as you edit. Notice that `entries_` has 24 entries while `storage_` has only 8 rows. The two arrays use the two separate indices we just worked out.

```cpp
#pragma once

#include <stddef.h>

#include "kernel/fs/fs_config.h"
#include "kernel/process/elf.hpp"

/**
 * @brief   A single directory with separate quotas for images and writable files.
 * @note    Names use graphic ASCII bytes, excluding path separators,
 *          the single dot and the double dot. Byte counts exclude terminators.
 */
class RamFs {
public:
    /** @brief   Borrow a nonempty, immutable image for the filesystem lifetime. */
    [[nodiscard]] bool mount(const char* name, Image image);

    /** @brief   Return a borrowed view or a null pointer if absent. */
    [[nodiscard]] Image find(const char* name) const;

    /** @brief   Create or replace a file, returning the byte count or -1. */
    [[nodiscard]] int write(const char* name, const char* data, size_t size);

    /** @brief   Copy a whole file or return -1 without touching the buffer. */
    [[nodiscard]] int read(const char* name, char* data, size_t capacity) const;

    /** @brief   List names in creation order, separated by spaces, or return -1. */
    [[nodiscard]] int list(char* data, size_t capacity) const;

private:
    struct Entry {
        char                 name[fs::kNameSize];
        size_t               size;
        const unsigned char* external;
        size_t               slot;
    };

    [[nodiscard]] static bool valid_name(const char* name);
    [[nodiscard]] size_t      index_of(const char* name) const;
    Entry&                    append(const char* name);

    Entry         entries_[fs::kMounts + fs::kFiles]{};
    unsigned char storage_[fs::kFiles][fs::kFileSize]{};
    size_t        count_        = 0;
    size_t        used_         = 0;
    size_t        listing_size_ = 0;
};
```

Look at `external` in `Entry`. This is where the address from last time's `Image` now lives. We fill it in when we register a program. When you write a file of your own, this field stays a null pointer and we look at `slot` instead. I didn't use `slot == 0` as a marker because we really do want to use row 0.

What about an empty file? We allocate it a row and record a `size` of 0. Look it up again and you can still get the address of that row. Only when we can't find the name do we return an `Image` with no address. Don't assume a file doesn't exist just because the length is 0 in both cases. Soon `cat` will have to decide whether to print a blank line or tell you it couldn't read the file.

While you're here, notice the `{}` after `entries_`. We're compiling this class as C++23, and `external` starts out as a null pointer in every new entry. The `append` we wrote last time only fills in the name and increments the count. It leaves the other members alone. Since we never delete a directory entry here, each new spot is one we've never used, so that initial value is still there. If you implement deletion someday and want to reuse a spot, remember to initialize those members again.

If you'd like to try a few names of your own now, the `valid_name` we've kept accepts only graphic ASCII bytes from `!` to `~`, excluding both the forward slash and the backslash. We have just one flat directory, so you can't pass a path like `dir/note`. The names `.` and `..` on their own are out too, but `note.txt` and `.note` are both fine. Write to `Note` and `note` once each and we'll allocate two rows, because name lookups are case-sensitive too.

## Keeping the Original Programs Accessible

Open `kernel/fs/ramfs.cpp`. We'll keep `valid_name` at the top for checking names, `index_of` for looking them up, and `append` for registering them. Leave `list` at the end as it is too. Replace everything from `bool RamFs::mount` through the line just before `int RamFs::list`. Let's start by revising the two existing functions.

```cpp
bool RamFs::mount(const char* name, Image image) {
    if (!valid_name(name) || image.data == nullptr || image.size == 0 || image.size > INT32_MAX ||
        count_ - used_ == fs::kMounts || index_of(name) != count_) {
        return false;
    }
    auto& entry    = append(name);
    entry.external = image.data;
    entry.size     = image.size;
    return true;
}

Image RamFs::find(const char* name) const {
    const auto kIndex = valid_name(name) ? index_of(name) : count_;
    if (kIndex == count_) {
        return {};
    }
    const auto& entry = entries_[kIndex];
    return {
        .data = entry.external != nullptr ? entry.external : storage_[entry.slot],
        .size = entry.size,
    };
}
```

Suppose we've just registered two programs and written one file. `count_` counts all 3 names, while `used_` counts only that 1 row of writable data. Subtract the number of files you've written from the total and what's left is the number of programs already registered. I want to cap the number of programs at 16, so we need the difference here. If you still use `count_ == fs::kMounts`, once we've written all eight files and registered eight programs, we won't be able to register a ninth program.

Now look at the return value of `index_of`. Give it a name it hasn't seen and it'll go through all the directory entries in use and give us `count_`. When the directory still has room, that number happens to be the index of the next free spot. So `find` has to return immediately when it sees that number. We can't use it as an index to access `entries_[kIndex]`. Once the directory is full, accessing that spot would take us past the end of the array.

We still have to treat the address `find` returns as borrowed. If you hold on to the `Image` you looked up and someone writes to the same filename again a little later, the contents at that address may have changed, but the length you're holding is still the old one. To give callers contents they can keep for themselves, we'll need a separate `read` that copies the contents.

## The First Write and the Second

I'd like to save the caller a bit of work. The first time you write `note`, we'll create the file. Write the same name again and we'll replace the entire contents from the beginning. Since we handle the whole file every time, we don't have to remember where we left off reading, and you don't have to ask us separately whether the name exists. Put this function right after `find`.

```cpp
int RamFs::write(const char* name, const char* data, size_t size) {
    if (!valid_name(name) || size > fs::kFileSize || (size != 0 && data == nullptr)) {
        return -1;
    }
    const auto kIndex = index_of(name);
    if (kIndex == count_) {
        if (used_ == fs::kFiles) {
            return -1;
        }
        append(name).slot = used_++;
    }
    auto& entry = entries_[kIndex];
    if (entry.external != nullptr) {
        return -1;
    }
    for (size_t i = 0; i < size; ++i) {
        storage_[entry.slot][i] = static_cast<unsigned char>(data[i]);
    }
    entry.size = size;
    return static_cast<int>(size);
}
```

Walk through it with `note`. Suppose we've already registered two programs. `index_of` compares both names without finding `note`, so it gives us a 2. We check `used_` to make sure there's still a free row before calling `append`. Once that statement runs, the directory has one more name and `count_` is 3. The 2 we saved in `kIndex` hasn't changed along with it, so it's just right for fetching the record we added.

At this point `used_++` gives `slot` the old value, 0. It's the next slot we'll allocate that gets the 1. When you come back to write `note` a second time, `index_of` finds it at 2, which differs from the current count of 3, so we don't even enter the block that checks for free rows. Even if we've handed out every row, why would we need a free one to change a file we already have?

If you try to write `hello`, we'll find that too, but its directory entry holds the address of a borrowed program image. Notice that when `external` is non-null, we return before writing a single byte. I deliberately put the update to `entry.size` farther down too. Otherwise even if we left the program's contents alone, a failed write would still change its length.

::: warning
We checked for a null pointer here, but that doesn't mean we can read from just any non-null address. This function only takes data the kernel has already prepared. If you pass 3, you have to make sure all 3 bytes starting at `data` are readable. When a user program supplies the address, we'll have to check it separately in the system call.
:::

## Only the Bytes We Actually Read Count

Put the following `read` after `write`, just before the `list` we kept. We're reading a whole file in one go this time. If it won't fit, we'll tell the caller we've failed rather than leave them with half the contents thinking they've read the lot.

```cpp
int RamFs::read(const char* name, char* data, size_t capacity) const {
    const Image kImage = find(name);
    if (kImage.data == nullptr || capacity < kImage.size || (kImage.size != 0 && data == nullptr)) {
        return -1;
    }
    for (size_t i = 0; i < kImage.size; ++i) {
        data[i] = static_cast<char>(kImage.data[i]);
    }
    return static_cast<int>(kImage.size);
}
```

Try changing `abc` to `z`. Our write loop only changed the first byte. The `b` and `c` are still sitting in storage. How do we make sure we don't read those too next time? Look at the loop's upper bound. It's the length we recorded this time, 1. Even if you hand us an array that can hold 512 bytes, we'll put just one `z` in it and return a byte count of 1.

I'd like you to see for yourself exactly which bytes this read wrote. Let's create a separate `owned.cpp` in the lab directory and fill the receiving array with exclamation marks. Even if the contents of storage all happen to be zeros, we'll be able to tell which positions changed during the read.

```bash
cd ~/cppos-lab/lab
```

```cpp
#include <cstdio>

#include "kernel/fs/ramfs.hpp"
#include "test/check.hpp"

int main()
{
    RamFs files;
    char text[] = "abc";
    Check(files.write("note", text, 3) == 3);
    text[0] = 'X';
    char out[] = "!!!";
    Check(files.read("note", out, 3) == 3);
    std::printf("first: %s\n", out);
    Check(files.write("note", "z", 1) == 1);
    out[0] = out[1] = out[2] = '!';
    const int n = files.read("note", out, 3);
    Check(n == 1);
    std::printf("second: %d byte, buffer: %s\n", n, out);
    Check(files.write("note", nullptr, 0) == 0);
    Check(files.read("note", nullptr, 0) == 0);
    Check(files.read("other", nullptr, 0) == -1);
}
```

Notice that `out` in the experiment has four positions in all. We put the zero at the end there ourselves when we initialized it with `"!!!"`. Nothing we do to the first three positions touches it. We can use `%s` here because we made sure the array had a terminator. We won't have that luxury when we write `cat` for real.

```bash
cd ~/cppos-lab/lab
clang++ -std=c++23 -I../mine owned.cpp ../mine/kernel/fs/ramfs.cpp -o owned
./owned
```

Here's what I read back:

```text
first: abc
second: 1 byte, buffer: z!!
```

Last time we changed the original array and read back `Xbc`. This time we got the original `abc`. If you see `zbc` on the second line, check that you filled the receiving array with exclamation marks again before the second read, then check whether you used the wrong upper bound in the loop. There are two places where `bc` could be hanging around now. It's easier to investigate one once we've ruled out the other.

## File Size and Memory Use

There's something else I'd like you to measure. We just turned `note` into an empty file, and if you ask `find` how big it is now, it'll tell you 0. Did we give back that row we set aside in `storage_` too? Make a small change to `owned.cpp` above to see whether the size of the object changes between measurements before and after writing.

Insert the following statement on the line after `RamFs files;`, then put the same statement just before the closing brace at the end of `main`. Don't measure `files.find("note")`. That would give you the size of the returned `Image` object, which contains only an address and a length.

```cpp
    std::printf("directory and storage: %zu bytes\n", sizeof(files));
```

```bash
cd ~/cppos-lab/lab
clang++ -std=c++23 -I../mine owned.cpp ../mine/kernel/fs/ramfs.cpp -o owned
./owned
```

I got 5080 bytes both times. Your compiler or target may differ, so let's not insist that every implementation produce this number. What I'd like you to notice is that the size already included the entire storage area when we'd only just constructed the directory and it didn't have a single name in it. Later we replaced `abc` with `z` and eventually made `note` an empty file. The file length changed, but we were still using the very same object.

Let's do the arithmetic for the 64-bit environment I'm using this time. `storage_` has 8 rows of 512 bytes each, so the data array takes up 4096 bytes. Now look at the two `size_t` members and one pointer in `Entry`. Each takes 8 bytes here. Add the 16 bytes for the name and one record takes 40 bytes. We've set aside 960 bytes for 24 records, and the three counters alongside them use another 24 bytes altogether. Add it all up and it matches our measurement exactly.

Wasn't one page exactly 4096 bytes too when we allocated physical pages earlier? When you see the free page count from `mem` later on, don't subtract one page from the count before writing a file and assume that's the number you'll have afterward. I'm using an array built into the class. You can read `RamFs::write` from top to bottom and you won't see it ask `Pages::take` for anything. Even though the contents happen to take up a whole page's worth of memory, we never requested a separate page from that pool.

This arrangement is pretty wasteful. Write one letter to each of eight files and you've written a grand total of 8 bytes, yet if you come along with another file just as big, we'll have to say we're out of room. We allocate a whole row at a time, so we can't hand the 511 bytes left over at the end of the first file to anyone else. On the other hand, if you want to grow the first file to 512 bytes, we don't have to shuffle the other files around or go hunting for a bigger chunk of space at the last minute.

If you'd like to pack all the contents together, try laying out `abc` and `def` on paper. Now change the first file to `abcdef`. Offset 3 is already home to the `d` of the second file. You'll have to move the second file and update its starting position. If the space after it is already full, we'll also need to know whether we can make room at all before touching the originals. I'll save those problems for another day. Today we'll stick with fixed-size storage and see whether we can still read the original contents after a write fails.

## Putting Every Slot to Use

Let's extend the directory test from the previous station. There's a longer test waiting in the reference project. Use `diff` to see which cases are new. If `diff` returns 1, that just tells us the two files differ. If you added your own cases to the test at the previous station, merge in only the new cases and keep your own.

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch11-files"
diff -u test/ramfs.cpp "$ref/test/ramfs.cpp"
```

If you were using the directory test from Station 10 as it stood, all we need to replace is `test/ramfs.cpp`. Once we've built the Linux test, we'll use `-R` to run just the one whose name matches.

```bash
cp "$ref/test/ramfs.cpp" test/ramfs.cpp
cmake --build build-11 --target host_ramfs
ctest --test-dir build-11 -R '^host\.ramfs$' --output-on-failure
```

You should see `Passed` after `host.ramfs`. If it stops inside `check_capacity`, follow the reported line number. In that test we wrote all eight files, registered sixteen images, then went back and changed the first file once more. If everything else passed and only that last rewrite failed, you probably put the check on `used_` before the name lookup.

Our program on Linux can now call functions directly on `RamFs`. But our own user programs don't even know where `files_` is. Who should they hand their arrays to? In the next article we'll [hook up Save and Load for user programs](./03-transfer.md) and see how programs in different address spaces can read and write the same file.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="CS 537, University of Wisconsin–Madison" title="Directories" url="https://pages.cs.wisc.edu/~bart/537/lecturenotes/s25.html" />
</ReferenceCard>
