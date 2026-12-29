---
title: "Our Directory Holds Programs but Has No Storage for Data Files Yet"
description: "Let's register some mutable content in the directory from Station 10 on Linux, see what the directory copies, and decide where to put our new files."
chapter: 11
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
  source: documents/vol8-domains/operating-system/cppos/ch11-files/01-directory.md
  source_hash: 3519b8dd8d8755a522caf587918ee6e712d72b188285514f9705346bff1a28b3
  translated_at: '2026-12-29T06:08:32+00:00'
  engine: anthropic
  token_count: 2829
---

# Our Directory Holds Programs but Has No Storage for Data Files Yet

I'd like you to add a file called `note` to [the directory we wrote last time](../ch10-ramfs/index.md). We'll write the three letters `abc` to it, and once the function that writes the file returns, you can read it back. I bet you've already thought of a way to do it. Can't we just pass `mount` a name, the address of a chunk of memory, and its length? That's exactly how we registered `hello` last time.

Sure enough, we can register it. Now I'd like to try something else. Suppose we finish writing the file, put the original array to some other use, and change the first letter. Should the contents we get from the directory change too?

## Separating the Writer from the Reader

Let's leave the kernel alone for now. Open a Linux terminal and start with the project you wrote by hand last time. All the paths below are relative to that project, and we'll type the commands at the shell prompt. We'll use a different build directory so you can still look back at the serial logs from the previous station whenever you like.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-11 -G Ninja -DBUILD_TESTING=ON
cmake --build build-11 --target check
```

We haven't written any new code yet. The tests should still include `host.ramfs` from last time, along with `rv64.kernel` and `rv64.kernel_ubsan`, which boot the kernel. If you can't find `host.ramfs`, check whether `ramfs` is missing from the list of tests in `test/CMakeLists.txt`.

Do we really have to boot the entire operating system every time we want to see what `mount` does? Last time we wrote the directory as a C++ class we could compile on its own on Linux, which saves us the trouble. Create a little program in the lab directory below. We'll keep it separate from the kernel code.

```bash
mkdir -p ~/cppos-lab/lab
cd ~/cppos-lab/lab
```

Type in this C++23 code. We'll put the array in `main` and pass it to `remember` when we call it. Once `remember` returns, we can keep using the array. I set it up this way on purpose because we're about to change it.

```cpp
#include <cstdio>

#include "kernel/fs/ramfs.hpp"

bool remember(RamFs& files, char* name, unsigned char* text)
{
    return files.mount(name, {.data = text, .size = 3});
}

int main()
{
    RamFs files;
    char name[] = "note";
    unsigned char text[] = {'a', 'b', 'c'};
    if (!remember(files, name, text)) {
        return 1;
    }
    name[0] = 'v';
    text[0] = 'X';
    const auto image = files.find("note");
    if (!image.data || image.size != 3) {
        return 2;
    }
    std::printf("same address: %d\n", image.data == text);
    std::printf("note: %c%c%c\n", image.data[0], image.data[1], image.data[2]);
    std::printf("vote found: %d\n", files.find("vote").data != nullptr);
}
```

Let's use the native compiler to build this little program together with the directory implementation. The path after `-I` tells the compiler to look for headers starting at our project root. Leave off the `--target` we use to compile RISC-V programs, or Linux won't be able to run it directly in a moment.

```bash
cd ~/cppos-lab/lab
clang++ -std=c++23 -I../mine borrow.cpp ../mine/kernel/fs/ramfs.cpp -o borrow
./borrow
```

Here's what I got:

```text
same address: 1
note: Xbc
vote found: 0
```

We tampered with the first letter in both arrays, yet the filename is still `note` and the `a` inside has turned into an `X`. If your program exited without printing anything, type `echo $?` immediately afterward. We return 1 if `remember` fails and 2 if we can't find the original name or the length is wrong. Check whether you changed `find("note")` to `find(name)` out of habit. By this point `name` says `vote`.

## What the Directory Actually Keeps

Back in `~/cppos-lab/mine`, open `kernel/fs/ramfs.cpp` and find the `RamFs::append` we wrote last time. Every time we registered a name, we had to find a new spot in `entries_`. We call the record at that spot a directory entry. Look at the loop below. By the time it finishes, the directory entry has its own copy of the name.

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

What about the contents? Look a little farther down at `append(name).image = image;` in the `mount` we wrote at Station 10. Open up `Image` in `kernel/process/elf.hpp` for comparison. Its only members are an address and a length. Where's the array that holds `abc`? We copied the address, so of course both sides have the same address. That `1` on the first line of output came from comparing `image.data` with `text`.

I cheated a little with this example. Our original deal with `mount` was that whatever we handed it would stay valid and its contents wouldn't change. This time we deliberately changed one byte through the original array so you could see which copy the directory was still using. `Image` gives us a pointer to read-only bytes, so we can't change the bytes through that pointer. But the original `text` is an ordinary array, and we're still free to change it in `main`.

Try commenting out `text[0] = 'X';` and compiling again. This time we should read back `abc`, yet the two addresses are still the same. Reading back the original text alone really doesn't tell us whether the directory saved a copy for us.

::: warning
Don't take the experiment a step further by moving `text` into the body of `remember` and having `main` read from that spot afterward. The lifetime of that ordinary local array ends when the function returns. Whatever we get by reading bytes at the old address tells us nothing about whether the directory saved them correctly.
:::

At the very least, what we normally call a directory has to help us find a file by name. If you've looked at a Unix directory, you've probably seen a number next to each name. We use that number to find the structure that records the length and other information. That's the familiar inode. We've only got a few dozen names here, so I put the length and the information we need to find the contents right in the directory entry. You don't need a separate table of inodes or, for that matter, a disk driver for this example. <RefLink :id="1" preview="How a directory maps a filename to a file's record." />

## Giving One File Two Names on Linux

I'd like to take a short detour here. Since we're already sitting at a computer that can read and write files perfectly well, let's see how Linux handles names and contents. I just said we could put the length right in our directory entry. Why would anyone go to the trouble of putting it somewhere else?

In your terminal, go into `lab` and create a separate empty directory. I'm using `mktemp -d` to have the system pick a name that isn't in use. The `>` a little later will create a file in that directory. Before writing anything there, check that the path `pwd` prints ends in `names.` followed by a short string of random characters.

```bash
cd ~/cppos-lab/lab
names=$(mktemp -d "$PWD/names.XXXXXXXX") && cd "$names"
pwd
```

```bash
printf 'abc' > note
cp note copy
ln note other
ls -li note copy other
```

You're probably used to `cp` by now. We've used it to make a copy of `note`. But look at the `ln` that follows. There's no `-s`. All we've done is give the existing file another name, `other`. That's what we call a hard link. In the output of `ls`, the number on the far left is the inode number we just mentioned. You'll be working in your own directory and I'll be working in mine, so our numbers may well differ. Just compare the numbers in the few lines in front of you. <RefLink :id="2" preview="Two hard links to the same file in one file system refer to the same inode." />

You should now see that `other` and `note` share a number, while `copy` has a number of its own. Move one column to the right of the permissions and you'll see a link count of 2 for each of the first two names. Look only at file length, though, and you'll see a 3 next to all three names. Reading the contents alone wouldn't tell us the difference between `other` and `copy` at this point either. <RefLink :id="3" preview="The -i option to ls shows inode numbers, and -l shows link counts, lengths, and other details." />

Write one letter to `other`, then read through the names we left alone. Let's skip the editor for this step. Some editors save by writing a separate temporary file and then replacing the name you opened with it. I'll just use redirection in the terminal to truncate the original file to zero bytes before writing.

```bash
printf 'Z' > other
ls -li note copy other
od -An -tc note
od -An -tc copy
```

This time you should read `Z` from `note` and still get `a b c` from `copy`. Here `od` spaces out the characters so you can see each one clearly. We didn't write any spaces to the file. Check the lengths in `ls` again. Both `note` and `other` are down to 1, while `copy` is still 3.

Suppose we kept a separate length next to each name. When we wrote one letter to `other`, we'd have to do more than change the 3 next to it to a 1. We'd also have to find the other name for the same file, `note`. What if you put `note` in a different directory? Surely we can't go through every directory just to change one letter. If the length lives in the record both names lead to, we only have to change it once.

Now look back at our experiment in `borrow.cpp`. Suppose we pass `mount` two different names in separate calls and have them point to the beginning of the same array. Change the original array and the contents we look up under both names will change together. Does that give us hard links? Try passing a different length the second time you register the array and you'll see. Our directory stores a separate length for each name. It has no idea the two names are related.

I have no intention of making you add `ln` to the kernel just yet. For now we'll allow only one name per writable file, so when we change the file, there's only one length to update. If you want to support multiple names later, today's little experiment tells us why the length has to go with the file rather than live separately with each name. We can just leave this practice directory now. The `hello` we're going to look at next is still in the project you wrote by hand.

## Why It Worked So Well Last Time

In the terminal, open the assembly file we just built and see what comes after `data_hello`. If you're using `less`, press `/`, type the text to search for, and press Enter to jump to it. Press `q` when you're done to return to the terminal.

```bash
cd ~/cppos-lab/mine
less build-11/kernel-programs/images.S
```

The `.incbin` after `data_hello:` points to the `hello.elf` we built, and `end_hello:` comes right after the end of the file. The assembler included the contents verbatim, so we have the start and end addresses of those bytes. Look farther down for `kPrograms:` and you'll see that we calculated the program's length from the difference between those addresses. The full path on your machine will differ from mine. Just look for the program name at the end.

Now find `mount_programs` in `kernel/core/dispatch.cpp`. At boot we walk through `kPrograms`, giving `files_.mount` a ready-made name and image each time. No matter how many times we run `hello` afterward, even if we reclaim the process's pages every time, the `hello.elf` we bundled into the kernel is still there. The next time we start `hello`, the loader can read it at the same address as before. Why would I make the directory keep a second copy of an ELF file that big?

With `write`, the user program we're about to write, the situation is just the opposite. We give it `note hello from RAM`, and when we load the program, those arguments go on the process's user stack. Remember what we have to do once the child exits? We have to give its pages back. The next time `cat` starts, it might get those very pages, only now they'll be full of `cat`'s own stuff.

Even if we hold off on reclaiming those pages, I still can't put the number supplied by the user program straight into `Image::data`. Last time we used the same virtual address in two processes, and each could see different things there. When it's `cat`'s turn to read, whose page table should the kernel look up `write`'s address in? We have to fetch the contents through the writer's page table while that process is still around.

## How Long the Text Sticks Around

I'd like to change that `main` one more time. Suppose we make a separate temporary array inside `remember` and hand `mount` a copy of `abc`. Does that solve our problem? The original owner really can't change the copy now, but the copy disappears when `remember` returns. We need an object that lives at least until `cat` comes along to read the file.

Open `kernel/core/dispatch.hpp` and you'll find the `RamFs files_` the kernel has been using all along. It's where we register programs at boot and where `ls` goes to list the names. Let's give that `RamFs` object an array of its own. We'll copy into it when we write a file and fetch from it when we read one. Even if we wait until `write` exits to start `cat`, the latter can use the same name to read what the former wrote.

What happens when we shut down? If you start QEMU twice from the terminal, how come we can find `hello` the second time? Because every time we boot, we load the kernel containing the `hello` image all over again. But `note` only went into the array during the last run. We didn't write the contents of the array back to `kernel.elf` or save a copy on disk. Shut down the emulator and start it again, and you'll have to write the file again. You can't expect ordinary volatile memory on a board to keep that data for you once the power goes off either.

> If you've worked with `tmpfs` on Linux, you've probably seen files disappear when you unmount it. Have a look at the kernel documentation to see how Linux limits memory usage and when it allows pages to be swapped out. We're setting aside a small, fixed amount of space for each file here, so we don't have to write any swapping code. <RefLink :id="4" preview="Linux tmpfs loses its contents on unmount and can also use swap space." />

There's another easy mistake to make here. Once we've finished this station, you'll see `hello from RAM` on the serial port every time you boot. That doesn't prove the file survived from the previous run. I've arranged for `parent` to write it all over again at every boot. To see whether it survived, we'll have to read it before `parent` makes its first write. Once we have `cat`, we'll be able to try that experiment for real.

Now let's go back to `~/cppos-lab/mine` and keep the old `mount` for programs that are already prepared. In the next article we'll [set aside storage next to the directory](./02-storage.md) and try again with that array whose first letter we changed.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="CS 537, University of Wisconsin–Madison" title="Directories" url="https://pages.cs.wisc.edu/~bart/537/lecturenotes/s25.html" />
<ReferenceItem :id="2" author="Linux man-pages" title="link(2)" url="https://man7.org/linux/man-pages/man2/linkat.2.html" />
<ReferenceItem :id="3" author="GNU Coreutils" title="What information is listed" url="https://www.gnu.org/software/coreutils/manual/html_node/What-information-is-listed.html" />
<ReferenceItem :id="4" author="Linux Kernel Documentation" title="Tmpfs" url="https://docs.kernel.org/filesystems/tmpfs.html" />
</ReferenceCard>
