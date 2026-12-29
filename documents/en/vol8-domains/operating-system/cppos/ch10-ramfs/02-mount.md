---
title: "Mounting Compiled Programs in the Directory One by One with mount"
description: "We implement name validation, duplicate checks, and registration in RamFs, then test the name length, directory capacity, and contents after a failure on Linux."
chapter: 10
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
  source: documents/vol8-domains/operating-system/cppos/ch10-ramfs/02-mount.md
  source_hash: d7be09c01509f896f94b7a57bbc8b22b58789ca163de29e2ecc83c1a78ea45e1
  translated_at: '2026-12-29T06:18:04+00:00'
  engine: anthropic
  token_count: 2335
---

# Mounting Compiled Programs in the Directory One by One with mount

Let's try a program just three bytes long, with the uppercase letters `E`, `L`, and `F` as its entire contents. Do you think `mount("hello", image)` should succeed?

We went to a lot of trouble to understand the ELF header at Station 5. Three bytes aren't even enough for the magic number at the start! Yet I plan to let this registration succeed. In fact, in a little while we'll use it to see whether we can fill the entire directory.

That's because the question we're asking now is “can we reserve this name for these contents?” We need to check whether the name is valid, whether the address we got is a null pointer, and whether the length falls in the allowed range. Will the contents work as a program? We already have code specifically for checking ELF files. We'll call on it when someone asks to start this program. So you can test the directory to your heart's content on Linux without compiling a RISC-V program for every name you try.

## How much trouble one space can cause

I'm planning to separate names in the directory listing with spaces. If you register `hello ps`, are we printing one program or two? To allow spaces in filenames, we'd need another convention for representing them. You could use quotes as you normally do in a terminal, of course, but then we'd have to decide what to do about a filename that itself contains quotes.

Let's narrow the requirements a little. This time we'll accept only bytes from `!` to `~` in the ASCII table, including the exclamation mark and tilde at the two ends. If you're curious why we start with the exclamation mark, try the following command in the terminal. When `printf` sees an argument starting with a single quote, it uses the numeric value of the character that follows. Here we ask it to print that value in decimal.

```bash
cd ~/cppos-lab/mine
printf '%d\n' "' " "'!" "'~"
```

You'll read `32`, `33`, and `126`. A space comes right before the exclamation mark, so we exclude it along with smaller values such as tabs and newlines. Bytes greater than `126` can't get in either, so you can't give a program a Chinese name just yet. We chose this restriction ourselves. It has nothing to do with which filenames Linux allows. <RefLink :id="1" preview="The ASCII codes for space, exclamation mark, and tilde." />

At the top of a new `kernel/fs/ramfs.cpp`, write the check as follows. Put the next few functions in the same file too, in the order shown.

```cpp
#include "kernel/fs/ramfs.hpp"

#include <stddef.h>
#include <stdint.h>

#include "kernel/fs/fs_config.h"
#include "kernel/process/elf.hpp"

bool RamFs::valid_name(const char* name) {
    if (name == nullptr || name[0] == '\0') {
        return false;
    }
    if (name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'))) {
        return false;
    }
    for (size_t i = 0; name[i] != '\0'; ++i) {
        const auto kByte = static_cast<unsigned char>(name[i]);
        if (i >= fs::kNameSize - 1 || kByte < '!' || kByte > '~' || kByte == '/' || kByte == '\\') {
            return false;
        }
    }
    return true;
}
```

Notice the second `if`. Normally we type `cd .` to stay in the same directory and `cd ..` to go up one level. We don't have a level above this one, so we simply won't let programs claim `.` or `..`, and we won't interpret slashes or backslashes in paths either. What about `.hello`? Its second character is already `h`, so we can register it. You can even try `...`, since we only ruled out exactly one dot and exactly two dots.

Try plugging in the shortest case, `"."`. `name[1]` is already zero. The left operand of the built-in `||` is true, so we don't need to evaluate the right one. If we'd rushed to read `name[2]` right at the start of the function, we'd have read a byte outside the array. The earlier null pointer check relies on this evaluation order too. <RefLink :id="2" preview="Short-circuit evaluation of the built-in logical operators in C++23." />

Now let's count how many letters we have to see before we return `false`. Array indices start at zero, so when we read the fifteenth letter, `i` is only 14, one short of the 15 in the check. Try putting `\0` at index 15 next. The loop ends right there. What if we put another letter there instead? We enter the loop once more, and this time `i >= 15` is true. Only now does the function reject the overlong name. Don't quietly change the sixteenth letter to zero to save trouble. Two long names that differ only in that last letter would become the same name.

::: warning
What we accept here is a string the kernel can read. Look at the loop condition. We've already read `name[i]` before we compare `i`. The opening `if` can reject a null pointer, but is every non-null pointer readable? When a user program passes an address through `Spawn`, we still have to fetch the bytes one at a time through its page tables. We can't give the number the user supplied straight to `valid_name`.
:::

## Finding hell isn't the same as finding hello

Let's borrow a little code from the `find_image` we wrote at Station 9. If you just want to know whether a name is taken, you can stop as soon as you find it. What if you want to read the file too? I'll have the lookup function return the index of the directory entry so we can use it to find the corresponding contents. Write `index_of` next:

```cpp
size_t RamFs::index_of(const char* name) const {
    for (size_t i = 0; i < count_; ++i) {
        const char* stored = entries_[i].name;
        size_t      j      = 0;
        while (stored[j] != '\0' && stored[j] == name[j]) {
            ++j;
        }
        if (stored[j] == name[j]) {
            return i;
        }
    }
    return count_;
}
```

Suppose we've registered only `hell`, and now you look up `hello`. The first four letters match, but at `j == 4` the stored name already has a zero and the new one still has an `o`. The `if` below won't pass. Now try it the other way around, looking up `hell` with `hello` in the directory. This time `stored[j]` still reads a letter while `name[j]` is already zero. We only return the position of this entry if the letters in both strings match and the strings end in the same place.

Why not return `-1` when we don't find a match? Look at the return type, `size_t`. We happen to have a number that can never be a valid index. If we've registered two entries, the only valid indices are 0 and 1, so returning 2 is enough. What if we haven't registered anything? We return 0 without even entering the loop, and an empty directory has no entry at index 0 either. All we need to do later is compare the result with `count_` at the time.

## When we can increment the count

Suppose we've checked the name and there's a free slot in the directory. How do we add an entry? The following function is for use inside the class only. Don't move it to `public`. It relies on its caller having already checked the name and made sure there's room.

```cpp
RamFs::Entry& RamFs::append(const char* name) {
    auto&  entry = entries_[count_++];
    size_t i     = 0;
    while (name[i] != '\0') {
        entry.name[i] = name[i];
        ++i;
    }
    entry.name[i] = '\0';
    listing_size_ += i + (count_ > 1 ? 1 : 0);
    return entry;
}
```

If `count_++` looks a bit tricky here, let's write the first line of the function body as two lines:

```cpp
auto& entry = entries_[count_];
++count_;
```

We use the original count to pick a slot. By the time we calculate `listing_size_`, we're using the incremented count. The first name doesn't need a space before it, so the first time we add only the length of the name. Each subsequent name adds a separator too. We have to count that space.

I've deliberately kept a reference here. If you wrote `auto entry`, we'd be filling in a local copy next. Return a reference to that copy to the caller and once the function returns, the caller can't even use the copy anymore. What we return now is the actual entry in the directory array. We can keep filling in its `image` after we leave the function.

```cpp
bool RamFs::mount(const char* name, Image image) {
    if (!valid_name(name) || image.data == nullptr || image.size == 0 || image.size > INT32_MAX ||
        count_ == fs::kMounts || index_of(name) != count_) {
        return false;
    }
    append(name).image = image;
    return true;
}

Image RamFs::find(const char* name) const {
    const auto kIndex = valid_name(name) ? index_of(name) : count_;
    return kIndex == count_ ? Image{} : entries_[kIndex].image;
}
```

Now we finally see when `append` gets called. If the name fails the check we just wrote or we get a null pointer, we return `false` immediately. Look at the lower and upper limits on `image.size` too. We only accept contents from 1 to `INT32_MAX` bytes long. Don't use this to work out how much memory QEMU gave us. The 2147483647 bytes are just the upper limit on the length `mount` accepts. The caller still has to make sure it actually has that many bytes, and mustn't change or release them while the directory borrows them.

Only at the last condition do we check for a free slot and a program with the same name. If any check fails, we return straight from `mount`. There's no need to undo changes to the original names, images, or either counter. What if you moved the duplicate check after `append`? Even the very first time we registered `hello`, `index_of` would find the name we'd just written.

Look at `find` at the end too. We use `Image{}` to mean no match, giving us a null pointer and a length of zero. Since `mount` rejected empty contents, when we get a result like this we don't have to guess whether the name is missing or there's a valid empty program. If we want to allow empty data files later, we'll need to think about how to express that separately.

## Try squeezing in a seventeenth entry

I'd like you to see the directory for yourself before and after a failure. We'll write a small C++23 program that runs only on Linux. Put the file here:

```text
~/cppos-lab/lab/mount.cpp
```

We haven't written the directory's `list` yet, so we'll use `find` to recheck the original name and the last one we added.

```cpp
#include <cassert>
#include <cstdio>
#include <string>
#include "kernel/fs/ramfs.hpp"

int main() {
    static constexpr unsigned char kBytes[] = {'E', 'L', 'F'};
    static constexpr unsigned char kOther[] = {'?'};
    const Image image{kBytes, sizeof(kBytes)};
    RamFs files;
    char name[] = "hello";
    assert(files.mount(name, image));
    name[0] = 'H';
    assert(files.find("hello").data == kBytes);
    assert(!files.find(name).data);
    assert(!files.mount("hello", {kOther, sizeof(kOther)}));
    assert(files.find("hello").data == kBytes);
    assert(!files.mount(nullptr, image));
    for (auto bad : {"", ".", "..", "a b", "a/b", "a\\b", "0123456789abcdef"}) {
        assert(!files.mount(bad, image));
    }
    assert(!files.mount("bad", {nullptr, 1}));
    assert(!files.mount("bad", {kBytes, 0}));
    assert(files.mount("hell", image));
    assert(files.mount("0123456789abcde", image));
    for (size_t i = 3; i < fs::kMounts; ++i) {
        const auto key = std::to_string(i);
        assert(files.mount(key.c_str(), image));
    }
    assert(!files.mount("extra", image));
    assert(files.find("15").data == kBytes);
    assert(files.find("hello").data == kBytes);
    assert(!files.find("extra").data);
    std::puts("16 names, original image intact");
}
```

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -UNDEBUG -fsanitize=address,undefined \
    ../lab/mount.cpp kernel/fs/ramfs.cpp -o ../lab/mount && ../lab/mount
```

I made it all the way to the final line:

```text
16 names, original image intact
```

Take a look at `key` in the loop. We're done with that string at the end of each iteration, yet we can still look up `15` outside the loop. If all we'd saved was the address from `key.c_str()`, that string would have been gone long before the lookup. Now look at the array holding the three bytes. I deliberately gave it static storage duration, so the directory can keep borrowing it.

Look again at the second attempt to register `hello`. If `mount` returned `true`, the assertion checking `!files.mount(...)` would fail on the spot. Only when `mount` returns `false` do we go on to look up `hello` with `find`. If the address in the directory now points to that question mark, we won't find out until we compare the address with `kBytes` on the next line.

If an assertion fails before the last few registrations, check the name used on the line in the error message. If the directory is full before you've had sixteen successes, go back to `count_++` and see whether we've taken a slot before checking for duplicates. If the address checker reports a read from a local object that's no longer valid, check whether `Entry` holds a character array or the pointer returned by `key.c_str()`. Recompile after fixing it. Don't just run the old `mount`.

We haven't touched the old `find_image`, so if you start QEMU now, the kernel still searches the old table. In the next article we'll [have the kernel look in the directory for the program to start](./03-spawn.md). Then you'll see exactly where those three bytes fail a check.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="Linux man-pages" title="ascii(7) — ASCII character set" url="https://man7.org/linux/man-pages/man7/ascii.7.html" />
<ReferenceItem :id="2" author="cppreference" title="Logical operators" url="https://en.cppreference.com/w/cpp/language/operator_logical.html" />
</ReferenceCard>
