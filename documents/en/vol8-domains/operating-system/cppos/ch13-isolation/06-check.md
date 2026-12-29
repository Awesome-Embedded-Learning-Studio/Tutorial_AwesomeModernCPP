---
title: "Spawning Children in a Row with check, Then Reading and Writing Just Past the Limit"
description: "We extend our user-mode self-test to check the parent's and child's separate variables, the number of process slots, exit statuses we can collect only once, and buffers that cross the upper bound of user space."
chapter: 13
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
  source: documents/vol8-domains/operating-system/cppos/ch13-isolation/06-check.md
  source_hash: a2132b1bef31a2d8d3c5bfdda81205cd12d43ebb7845aaaae2c7db2ec4507887
  translated_at: '2026-12-29T06:24:19+00:00'
  engine: anthropic
  token_count: 2480
---

# Spawning Children in a Row with check, Then Reading and Writing Just Past the Limit

Last time we terminated three faulting processes in a row, and `hello` still greeted us as usual. But do the arithmetic. There are eight slots in the process table. Take away the two occupied by `init` and the shell. Even if we'd forgotten to give one slot back each time, wouldn't we still have room for one more `hello`?

So I'd like to bring back the `check` we wrote in the first article. Last time it created one child and declared success as soon as the child exited. This time we'll have it keep a record of its children's process IDs and wait until the kernel refuses to create any more children before collecting their exit codes one by one. How many IDs do you think it'll get to write down?

Here's what I saw:

```text
cppos> check
child slots: 5
check: ok
```

But the program actually tries to create far more than five children. We want to find out whether we can collect the same child's exit status twice, and we'll use the slot it frees up over and over again to create new processes. As for that `ok` at the very end, we won't print it until we've also tried a few system calls with deliberately bad addresses.

## Mounting a Two-Byte File in the Directory

Open a terminal, go back to the project you've been working on all along, and open `kernel/core/dispatch.cpp`. We'll make changes in two places in the C++23 code this time. We'll add a tiny file to the kernel's directory, then have our user program `check` read it. We won't need to add another program to the build list.

```bash
cd ~/cppos-lab/mine
```

Find `Kernel::mount_programs` and add the last two statements outside the existing `for` loop. Put them inside and we'll register `sample` again every time we register a program, giving us a duplicate name on the second pass.

```cpp
void Kernel::mount_programs() {
    for (const auto* program = kPrograms; program->name; ++program) {
        Require(files_.mount(program->name, program->image), "image directory");
    }
    static constexpr unsigned char kSample[] = {'a', 'b'};
    Require(files_.mount("sample", {.data = kSample, .size = sizeof(kSample)}), "sample");
}
```

Back at Station 10 we tried the three bytes `ELF`. `mount` accepted those bytes, but the loader wouldn't recognize a program that short. Now you'll see `sample` in the directory too. All it contains is `a` and `b`, without so much as a string terminator at the end. I marked the array `static` because `RamFs` borrows the bytes in the original array, and `check` still has to read them long after `mount_programs` returns. <RefLink :id="1" preview="A local variable with static storage duration in C++ retains its storage after the function returns." />

Why not wait until we boot and type `write sample ab` ourselves? Look at the second half of last time's serial script. We deliberately filled every slot for writable files. When we use `mount`, `sample` counts against the read-only quota and takes up none of the eight writable file slots. Even if we can't write a single new file to the directory, we still have two known bytes to read. Better yet, `RamFs::write` won't let us change borrowed contents, so we needn't worry that the previous test might have swapped out our sample.

## Can We Free a Child's Slot Before the Parent Gets the Result

Open `user/diagnostics/check.cpp`. Keep the headers at the top and `g_probe`, `kParentValue`, and `kChildStatus` in the anonymous namespace. Write the next few blocks after `kChildStatus`, before the closing brace of the anonymous namespace. Once we're done, we'll go outside it and replace `Main`.

```cpp
class ChildBatch {
public:
    [[nodiscard]] bool run();

private:
    static constexpr size_t kLiveProcesses = 3;
    static constexpr size_t kMaxChildren   = process::kProcessCount - kLiveProcesses;
    static_assert(kMaxChildren > 0 && kMaxChildren <= '9' - '0');
    long   children_[kMaxChildren]{};
    size_t count_ = 0;
};
```

Right after boot, the only processes in the table are `init` and the shell. Why are we subtracting three slots right off the bat? Don't forget `check` itself, the very program doing the checking for us. It takes a slot too, so a small array with room for five process IDs is all we need. I'm planning to display the count with a single character later, so I'm also asking the compiler to check that the largest possible count fits in one decimal digit. If you ever enlarge the process table, you'll have to revisit the code that prints the count too.

Write `run` right after this class. What we just calculated was the maximum number of IDs we can store. We'll let `count_` keep track of how many children we actually create this time.

```cpp
bool ChildBatch::run() {
    while (count_ < kMaxChildren) {
        const long kPid = Spawn("check", "child");
        if (kPid < 0) {
            break;
        }
        children_[count_++] = kPid;
    }
    if (count_ == 0) {
        return false;
    }
    const long kExtra = Spawn("check", "child");
    bool       passed = kExtra == -1;
    if (kExtra >= 0) {
        Wait(kExtra);
    }
    for (size_t i = 0; i < count_; ++i) {
        const long kStatus = Wait(children_[i]);
        const long kRepeat = Wait(children_[i]);
        if (kStatus != kChildStatus || kRepeat != -1) {
            passed = false;
        }
    }
    if (!passed || g_probe != kParentValue) {
        return false;
    }
    const char kCount[] = {static_cast<char>('0' + count_), '\n', '\0'};
    Print("child slots: ");
    Print(kCount);
    return true;
}
```

Can you find a `Wait` anywhere in the first loop? If we waited for each child as soon as we created it, all we'd need would be one spare slot in the process table. We could use it over and over and still make it through five rounds. How would we ever measure how many children we could fit at once? Now we just store the IDs and don't collect a single child's result until the loop is over.

What if our time slice runs out halfway through and a child gets to run and exit on its own? Was all that work for nothing? Think back to `kZombie` at Station 8. The child's pages can indeed go back to the pool, but its parent is still around and hasn't come to collect the exit code. The kernel has to keep the child's record in the table. Until we call `Wait`, somebody else can use the freed pages, but not the process table slot.

If we couldn't create a single child, there's no way to run the remaining checks. As long as we saved an ID, though, we'll try once more, whether we filled the array or `Spawn` failed early. This time I want `kExtra` to be exactly `-1`. If the extra child does get created unexpectedly, I'd rather not just walk away from it and return failure, so we still have to call `Wait(kExtra)`. Look at the `for` below that. Even if one of the children gives us the wrong exit code along the way, we just set `passed` to `false` and wait for every child in the array before reporting the error.

We wait twice for each ID. The first time we get the 37 the child returned. The second time we should get `-1`, because once the parent has the child's result, the corresponding record should be free. But don't decide from `passed` alone whether we really filled all eight slots. Running short of pages in the pool can make `Spawn` fail too, and `run` doesn't insist on five children. When we know we have just one shell, we still need to check from outside the program that it prints 5. I'll put that requirement into the serial test in a moment.

## Giving the Slots Back and Borrowing Them 32 More Times

Put the following `check_reuse` after `ChildBatch::run`. See how this time I do wait for each child as soon as I create it?

```cpp
bool check_reuse() {
    constexpr unsigned kReuseRounds = 32;
    for (unsigned i = 0; i < kReuseRounds; ++i) {
        const long kPid = Spawn("check", "child");
        if (kPid < 0 || Wait(kPid) != kChildStatus || g_probe != kParentValue) {
            return false;
        }
    }
    return true;
}
```

We only have eight slots in all. If we can create a new process 32 times in a row, some slot must have seen more than one use. Remember the check we had the child make as soon as it entered `Main` in the first article? It won't go any farther unless it reads an initial value of zero. Then it has to write 37 and give the parent the number it reads back. Each time the parent finishes waiting for a child, it has to read 73 from its own `g_probe` again. Even if none of the children that originally filled the process table happened to turn up a problem, can we still start at zero next time when we get a page somebody else has used? That's why I'm happy to run a few extra rounds.

Of course, we didn't keep track of which page we got each time. Don't take 32 successes to mean we've checked the whole pool page by page. Look back at [the page pool test we ran on Linux at Station 2](../ch02-frames/06-host-tests.md). In `host.pages`, we emptied the pool and wrote 99 at the end of each page. Once we'd returned every page, how many did that `take()` outside the loop borrow again? Just one. We asked ASan whether we could access the start of that page again. Look at the `page->words.back()` right after it. All we checked there was whether the 99 at the end of that one page had gone back to zero.

## Passing Two Bytes Where There's Room for One

Write one more function before the end of the anonymous namespace. Earlier we had `fault` execute memory access instructions directly in user mode. This time, see if you can spot a single line that actually dereferences `kLastByte`.

```cpp
bool check_buffers() {
    constexpr char      kFile[]   = "sample";
    constexpr size_t    kSize     = sizeof("ab") - 1;
    constexpr uintptr_t kLastByte = memory::kUserTop - 1;
    char                data[kSize];
    if (Load(kFile, data) != static_cast<long>(kSize) || data[0] != 'a' || data[1] != 'b') {
        return false;
    }
    return WriteAddress(kLastByte, kSize) == -1 && LoadAddress(kFile, kLastByte, kSize) == -1 &&
           LoadAddress(kFile, memory::kImageBegin, kSize) == -1;
}
```

I deliberately used an ordinary local array for the first `Load`. `sizeof("ab")` counts the terminating zero too, so we subtract one to get the two bytes in the file. We require `Load` to return 2, and the bytes in the array really do have to be `a` and `b`. Think about what would happen if we never mounted `sample` in the first place. The `LoadAddress` calls below could still return `-1`, and from that number alone we might think we'd written the kernel's address checks correctly.

Now write down the value of `kUserTop`, `0x800000`, on paper. The last byte we've reserved for the user stack is at `0x7fffff`. One byte starting there is still in range, but the second byte is already at the upper bound, `0x800000`. The name `WriteAddress` tells us we're going to write to the terminal, but on the kernel side that means reading from user memory. Once `space.read` in `WriteConsole` finds that the range as a whole is invalid, we should get `-1` before we even reach the `Put` that would send out the first character.

The `LoadAddress` calls that follow go the other way. We want to write the two bytes from the file back to user space. Once `TransferFile` has read the contents into the kernel's own array, it still has to ask `caller.space.write` to check the destination. The first time, the range we supply crosses the upper bound. The second time, `0x10000` is in range, but we tried that address last time. It's the user program's own code page, and the page table doesn't give it write permission. So both requests have to be rejected.

::: warning
Keep `WriteAddress` and `LoadAddress` here, because both take addresses as integers. What we're testing is whether the kernel can safely return `-1` when it receives an invalid range. There's no need for the user program to pretend in C++ that it has an array with two accessible bytes, and we certainly shouldn't treat a number the user gives the kernel as a kernel pointer and read or write through it directly. If you see an extra `fault: pid` while `check` is running, find out where we've gone around the existing `Space::check`.
:::

## Back to Main from the First Article

Make sure the `}` that closes the anonymous namespace is still there after `check_buffers`, then replace the entire `Main` outside it with the following code. The check for a child is still there at the start. Leave it out and every child will go on to create children of its own.

```cpp
int Main(const char* args) {
    if (g_probe != 0) {
        Print("check: nonzero bss\n");
        return 1;
    }
    if (args[0] != '\0') {
        g_probe = kChildStatus;
        return static_cast<int>(g_probe);
    }
    g_probe = kParentValue;
    if (Wait(process::kInitPid) != -1 || Wait(GetPid()) != -1) {
        Print("check: waited for a non-child\n");
    } else if (!ChildBatch{}.run()) {
        Print("check: slots or isolation failed\n");
    } else if (!check_reuse()) {
        Print("check: reuse failed\n");
    } else if (!check_buffers()) {
        Print("check: buffer validation failed\n");
    } else {
        Print("check: ok\n");
        return 0;
    }
    return 1;
}
```

Look at the two `Wait` calls below `g_probe = kParentValue;`. We haven't even created a child yet. Why are we trying to wait for `init` and ourselves? We can find the process IDs of both `init` and `check` in the table, but neither is a child of `check`. Remember the test for the parent-child relationship we wrote at Station 8? Thanks to that check, both `Wait` calls should give us `-1` immediately. Otherwise, once `check` puts itself into the waiting state, it might never even get a chance to print the error message below.

Go back to `test/boot.cmake` and find the line where writing the ninth file, `ninth`, failed last time. Add a `step(check ...)` line just below it, keeping the line that reads `probe`. Check the order of those three lines:

```cmake
step("write ninth x" "write: save failed")
step(check "child slots: 5" "check: ok")
step("cat probe" "keep\n")
```

```bash
cd ~/cppos-lab/mine
cmake --build build-13 --target check
grep -a -m1 -A4 '^cppos> check' build-13/kernel.elf.serial.log
```

```text
cppos> check
child slots: 5
check: ok
cppos> cat probe
keep
```

Keep the two uses of `check` straight. The one you type at your shell prompt is a build target. It asks CTest to run the host tests and the boot tests for both kernels. The one you type at `cppos>` is the program we just finished writing. If you're still getting `check: private pages ok` over the serial port, make sure the `Main` you edited was the one in `mine`. If you got as far as printing 5 but then saw `check: buffer validation failed`, go back and check where we mounted `sample` at the start and which way the reads and writes go.

Now suppose you start another `shell` at `cppos>`. What number should `check` print inside it? My 5 turned into a 4, but I still got `check: ok` underneath. Next time we'll [go inside and see who's taking up the extra slot](./07-exit.md), then find out who exits each time we type `exit`.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="cppreference" title="Storage duration and linkage: static block variables" url="https://en.cppreference.com/w/cpp/language/storage_duration.html" />
</ReferenceCard>
