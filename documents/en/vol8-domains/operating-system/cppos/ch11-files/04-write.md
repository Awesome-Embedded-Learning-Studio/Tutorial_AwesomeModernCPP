---
title: "The Parent Starts write to Save Its Arguments as a File"
description: "We'll extract the filename from the arguments the child receives, preserve spaces in the text, and have the parent wait for write to exit before listing the directory again."
chapter: 11
order: 4
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch11-files/04-write.md
  source_hash: add812214c5af7b48d539716dd64d98a2089350634f7454d17248260c766e8c2
  translated_at: '2026-12-29T06:08:32+00:00'
  engine: anthropic
  token_count: 2604
---

# The Parent Starts write to Save Its Arguments as a File

We [just called `Save` in our experimental copy](./03-transfer.md) with `note` as the filename and `abc` as the contents. Remember what the entry point we gave our user programs looks like? Look at `int Main(const char* args)`. We've got just one pointer for the arguments. Now I want `write` to save `hello from RAM` in `note`. How do we pass in both the name and the contents?

Back to the terminal. We're going to edit our own project, so don't keep working in the directory where we tried that out-of-bounds address last time. Here's the call I have in mind for `parent`. We'll add it once we've written the child program.

```bash
cd ~/cppos-lab/mine
pwd
```

```cpp
run_child("write", "note hello from RAM")
```

Follow `run_child` at the top of `user/diagnostics/parent.cpp`. The first argument we give `Spawn` is `write`. That's the name of the program the kernel has to find. It's the second argument that gets copied onto the child process's user stack. When `Main` in `write` starts running, the first letter `args` points to is `n`. If you skip the program name again, you'll actually skip the filename.

## Which Spaces to Save

Let's try a slightly trickier input. Write `"  note   a  b  "` on paper. The quotes at either end just mark the boundaries. If you were splitting it up yourself, the filename would obviously be `note`, but what about the text? I want to keep both spaces between `a` and `b`, and both trailing spaces too. If we collect the preceding word every time we encounter a space and put just one space between words when we join them back up, we'll have changed the contents.

Let's try it on the line we just wrote down. Skip the two ordinary spaces at the start. The first word we read, `note`, is the name. The next three ordinary spaces all separate the name from the text, so the text starts at `a`. What about the spaces after `b`? This time we'll keep reading right up to the terminating zero. Count them up. Two letters plus four spaces in the middle and at the end give us 6 bytes to save.

What if you really want the text to start with spaces too? This version of `write` has no way to express that. Put as many extra spaces as you like after `note` and it'll treat them all as separators between the name and the text. Put a pair of quotes in and we won't strip those off for you either. To save content with leading spaces, you can call `Save` directly in a user program of your own. The limitation is in how `write` parses its arguments. File contents can certainly include spaces.

By an ordinary space we mean `' '` in C++. Use a tab instead and `write` won't take it as the end of the name. If a tab makes its way into the filename, it won't get past `valid_name`. We won't write a shell, the command-line interpreter that reads commands and starts programs, until Station 12. For now all we need to do is split up the arguments `parent` hands us correctly.

## Why We Can Write a 512-Byte File but Can't Pass In Even 128 Letters

Open `kernel/process/process_config.h` and look at `kArgumentSize`, the space we set aside for startup arguments. It's 128. The terminating zero has to fit too, so the entire argument string can be at most 127 bytes long. Use `note` as the filename and you've already used 5 positions counting the one separating space after it. Subtract 5 from 127 and you have at most 122 bytes left for the text. There's no way to send a full 512 bytes of text through the second argument to `Spawn` alone.

The 512 we saw in `Save` last time limits how much we can save in one call once the user program has the contents ready. You're perfectly free to have the user program fill all 512 bytes of an array itself and hand the filled array to the kernel. But if the parent tries to squeeze that much text into the startup arguments, the kernel will fail when it fetches the argument string, before `write` even runs its first line.

Let's get these numbers from the existing configuration so we don't have to count all over again in one place when we change another. In `mine`, create `user/runtime/line_config.h` and put the following in it. We're already using the name `shell` here because at the next station we'll use the same code to separate a program name from its arguments.

```cpp
/** @brief Shell input lengths exclude the terminating NUL. */
#pragma once

#include <stddef.h>

#include "kernel/fs/fs_config.h"
#include "kernel/process/process_config.h"

namespace shell {
inline constexpr size_t kNameLimit = fs::kNameSize - 1;
inline constexpr size_t kArgsLimit = process::kArgumentSize - 1;
}
```

We subtract 1 in both constants to get the number of bytes you can actually fill in. For instance, if your filename has 15 letters, they'll use indices 0 through 14. We still need to put a zero at index 15. If you let a 16th letter in, the name itself will just fill the array and leave nowhere for the terminating zero.

## Copying the Name and Reading the Text in Place

Create `user/runtime/line.hpp` and put the whole little class below in it. I kept it out of `runtime.cpp` because we'll want to try it out on its own on Linux in a moment. There's no need to compile a RISC-V `ecall` just to split up a few letters.

```cpp
/** @file line.hpp
 *  @brief Command argument splitting, independent of system calls. */
#pragma once

#include <stddef.h>

#include "kernel/fs/fs_config.h"
#include "user/runtime/line_config.h"

/** @brief The argument tail borrows storage from the input line. */
class Command {
public:
    /** @brief Preserve internal spaces and reject oversized fields instead of truncating. */
    [[nodiscard]] bool parse(const char* text) {
        while (*text == ' ') {
            ++text;
        }
        size_t size = 0;
        while (*text != '\0' && *text != ' ') {
            if (size == shell::kNameLimit) {
                return false;
            }
            name_[size++] = *text++;
        }
        name_[size] = '\0';
        while (*text == ' ') {
            ++text;
        }
        args_ = text;
        for (args_size_ = 0; args_size_ <= shell::kArgsLimit; ++args_size_) {
            if (text[args_size_] == '\0') {
                return true;
            }
        }
        return false;
    }

    [[nodiscard]] bool matches(const char* word) const {
        size_t index = 0;
        while (name_[index] != '\0' && name_[index] == word[index]) {
            ++index;
        }
        return name_[index] == word[index];
    }

    [[nodiscard]] const char* name() const { return name_; }
    [[nodiscard]] bool        empty() const { return name_[0] == '\0'; }
    [[nodiscard]] const char* args() const { return args_; }
    [[nodiscard]] size_t      args_size() const { return args_size_; }

private:
    char        name_[fs::kNameSize]{};
    const char* args_      = "";
    size_t      args_size_ = 0;
};
```

Put your cursor on `name_[size++] = *text++;`. Take `note hello from RAM` as the input. The first time through, we put `n` in `name_[0]`. By the next iteration, `size` is already 1 and `text` has moved on to `o`. When we reach the space after `e`, we leave the loop and add a zero after the four letters we've written to `name_`.

Couldn't we hand `Save` the address of the `n` directly? Look back at where `TransferFile` fetches the name. The kernel won't stop until it reads a zero. How would it know you wanted to stop at the space? In the original arguments, `note` is immediately followed by a space and the text. The zero we're after doesn't come until after `RAM`. And we have a `const char*` in hand, so I just made a separate copy of the name.

Getting the text is actually simpler. Look at `args_ = text;`. We only save the starting address of the text. Count from there to the terminating zero and we've got the length too. Including the two spaces in the middle, `hello from RAM` comes to exactly 14 bytes. We didn't count the terminating zero. A string literal in C++23 also has an implicit terminator, so if you compare that with `sizeof("hello from RAM")`, you'll get 15. <RefLink :id="1" preview="The array for an ordinary string literal includes a trailing null character." />

Look again at the `<=` where we count the length. We allow the text to be exactly `kArgsLimit` bytes long, so we need to let the loop peek at the position whose index equals the limit. Read a zero here and the text is just the right length. Only if we read another letter do we report failure. Don't swap this check with the one we used before copying the name. There we were about to write a letter into an array. Here we just want to see whether the input ends at this point.

::: warning
We have to give `parse` a string of characters we can read all the way to the terminator, so we can't pass a null pointer. After a successful parse, `args()` still points into the original input. You can't put the original array to some other use and then come back for the text. And if `parse` returns `false`, let's not try to save a file under a half-filled name.
:::

## Trying the Parser on Linux

I've prepared a test just for this class. Go back to the project you wrote by hand, copy over the new test, then open `test/CMakeLists.txt`, the build file for the test directory. If you've already written a file with the same name, answer `n` when `cp -i` asks. Just compare it with the reference file and add the missing cases.

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch11-files"
cp -i "$ref/test/line.cpp" test/line.cpp
```

Replace the line that used to end in `ramfs)` with the following. Leave everything else in the loop alone. We'll configure again so CMake adds the new `host_line` target.

```cmake
    foreach(suite IN ITEMS pages space elf process ramfs line)
```

```bash
cmake -S . -B build-11 -G Ninja -DBUILD_TESTING=ON
cmake --build build-11 --target host_line
ctest --test-dir build-11 -R '^host\.line$' --output-on-failure
```

Open `test/line.cpp`. How come the very first example even includes the program name `write`? Because we're trying out a whole command line of the kind we'll type at the next station. Naturally, the first name we get is `write`. What's left, `"note a  b  "`, is the argument string. Only when `write` calls `parse` again for itself do we get the filename `note`. If you see `check failed` here, check whether you skipped the two spaces at the end of the text too.

We followed that up with an input consisting entirely of spaces on the very same object. You'll see that `parse` succeeds and, surprisingly enough, `empty()` returns `true` too. We can tell that you didn't write anything on this line. Whether you're allowed to leave it blank is up to the program using it. Farther down, `matches` also compares the characters where the two sides stopped so you can't get `writ` to match `write`.

## Passing the Text to Save

Now create `write.cpp` under `user/commands`. If saving fails, did we fail to separate the filename from the text in the first place, or did we hand both to the kernel but fail to save them? We'll have `write` print different messages for the two cases.

```cpp
/** @brief Store the argument tail as file data without its terminator. */
#include "user/runtime/line.hpp"
#include "user/runtime/runtime.hpp"

int Main(const char* args) {
    Command file{};
    if (!file.parse(args) || file.empty() || file.args_size() == 0) {
        Print("usage: write NAME TEXT\n");
        return 1;
    }
    if (Save(file.name(), file.args(), file.args_size()) != static_cast<long>(file.args_size())) {
        Print("write: save failed\n");
        return 1;
    }
    return 0;
}
```

If all you give it is `note`, with or without a string of ordinary spaces after it, we'll see `usage: write NAME TEXT`. But didn't we manage to write an empty file on Linux earlier? We did. I deliberately put this restriction on `write` so forgetting the text and pressing Enter wouldn't wipe out the old contents. You can still write an empty file directly with `Save`.

We compare the result of `Save` with the length we're about to hand over. Don't just check whether it's 0. A successful write of `hello from RAM` should give you 14. Only when `Main` itself returns do we use 0 to tell the parent we've saved the file. Keep the return value of `Save` distinct from the child's exit status.

## Having the Parent Call ls Again

Open `cmake/rv64.cmake` and find the `foreach` in `cppos_image` that lists the user programs. Replace the old last line, `user/diagnostics/worker.cpp)`, with the following two lines. We'll move the closing parenthesis down one line too.

```cmake
            user/diagnostics/worker.cpp
            user/commands/write.cpp)
```

Open `user/diagnostics/parent.cpp` and find `Print("directory ok\n");`, which prints the result of the directory check. For now add this code below it, keeping the original `return 0;` at the end. I haven't had `write` print anything on success, so we'll call on `ls` one more time to see whether the new name made it into the directory.

```cpp
    if (!run_child("write", "note hello from RAM") || !run_child("ls")) {
        return 1;
    }
```

Let's use `run` to watch the serial output. The boot test is still looking for the complete sequence of program names from last time, and we'll be slipping a `cat` into the middle in the next article. Let's wait until we have all the names before changing the boot test.

```bash
cd ~/cppos-lab/mine
cmake --build build-11 --target run
```

Here's the second directory listing I saw after `directory ok`:

```text
busy hello ls mark mem parent ps test worker write note
```

Scroll up and you should see `write` at the end of the first listing. The new `note` comes after `write` the second time. We didn't re-sort the directory. Look at the `||` in the parent again. The `run_child` on the left waits for `write` to exit before returning, yet the `ls` on the right can still find the filename it just wrote.

If `write` is missing from the first listing, look for `write.elf` in `build-11/kernel-programs`, then check whether `images.S` contains the generated `data_write`. If the directory lists `write` but there's no usage message after `directory ok` and all you get in the end is `panic: initial process failed`, take another look at the arguments to `run_child`. Only the name `write` belongs in the first argument. Put the whole `note hello from RAM` in there and sixteen bytes won't be enough when we copy the name. We won't even get `write` started, let alone see a usage message. A shorter name with spaces in it might get through the copy, but no program in the directory has a name like that, so we still won't get a usage message. Only if you actually see `usage: write NAME TEXT` should we go back to the second argument and see whether it's empty or you supplied the filename but left out the text.

We have a name, but `ls` hasn't told us what we actually saved under it. In the next article, [replace that extra call to `ls` with a `cat` of your own](./05-cat.md) and let another process read back the text we just saved.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="cppreference" title="String literal" url="https://en.cppreference.com/w/cpp/language/string_literal.html" />
</ReferenceCard>
