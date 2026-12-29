---
title: "Checking Headers and Segment Bounds Before Loading an ELF File"
description: "We check the file header, each segment's source and destination, and the entry point, then try ParseElf on a truncated file and deliberately malformed program headers."
chapter: 5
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
  source: documents/vol8-domains/operating-system/cppos/ch05-elf/04-validate.md
  source_hash: dfd682ae9a5d6a8e27e352a1832bdab1d9c01a53e11fd22c10c460ba3e7b9d7e
  translated_at: '2026-12-29T06:07:48+00:00'
  engine: anthropic
  token_count: 2343
---

# Checking Headers and Segment Bounds Before Loading an ELF File

Take just the first 231 bytes of our `probe.elf`. We have the entire file header, both records for the loadable segments, and all but the last byte of the third record. [Last time](./03-program-headers.md) we said we didn't need to load that third one. Can the kernel let the missing byte slide?

Let's make a short file in the terminal. Run the command in the project we're writing by hand, `mine`, and put the experimental file in `../lab/elf`, the directory we made in the second article. We got 231 from `64 + 3 × 56 - 1`. If the numbers in your table differ, adjust it to match.

```bash
cd ~/cppos-lab/mine
head -c 231 build-05/kernel-programs/probe.elf > ../lab/elf/short.elf
stat -c %s ../lab/elf/short.elf
```

Even if we can tell the record type from the remaining bytes, the code we're about to write copies a full 56 bytes every time. One byte short and we're reading out of bounds. Besides, we've cut off the code and data further on in the file too. Let's work out whether the whole table fits before reading the first record. Only once we've read the table and found a place for every segment we need to load will we hand the result to the caller. If we spot even one problem along the way, the caller's original `output` should remain untouched.

## Working Out How Much Room Is Left

Append the following to `kernel/process/elf.cpp`. We'll keep using this anonymous namespace, so leave it open until we've finished `add_load`.

```cpp
namespace {
bool valid_header(const Header& header, size_t size) {
    return header.magic == kElfMagic && header.file_class == kElf64 &&
           header.encoding == kLittleEndian && header.ident_version == kCurrentVersion &&
           header.type == kExecutable && header.machine == kRiscV &&
           header.version == kCurrentVersion && header.header_size == sizeof(Header) &&
           header.program_size == sizeof(ProgramHeader) &&
           header.entry % kInstructionAlignment == 0 && header.program_count != kExtendedCount &&
           header.program_offset >= sizeof(Header) && header.program_offset <= size &&
           header.program_count <= (size - header.program_offset) / sizeof(ProgramHeader);
}
```

Follow the last two lines. The program header table must start clear of the file header and no further than the end of the file. Only now can we safely subtract the starting offset from the file size. For our truncated file, `231 - 64` leaves just 167 bytes. Divide by 56 and take the integer part, and we have enough for only two records. The file header says three. We can report an error before reading the first one.

Why not just add the required length to the starting offset? Suppose the offset is the largest value a 64-bit unsigned integer can hold. Add 1 in the same type and we're back to zero. Compare that sum with the file size and it actually passes. We check the offset before subtracting, and we also avoid multiplying by an unchecked entry count. With `&&`, if the earlier condition fails, the subtraction never runs.

We accept only little-endian, statically linked RV64 executables here. Since we enabled compressed instructions at compile time, we only require two-byte alignment for the entry point. You'll see instructions just two bytes apart in the disassembly later. The special count `0xffff` means we need to look elsewhere for the actual count. We haven't implemented that extension, so we reject it too. You can look up the purpose of each file header field in the ELF64 definition. <RefLink :id="1" preview="Machine, entry point, and program header table fields in the file header" />

## The Bytes Must Fit in Both the File and User Memory

Next append `add_load`. It checks one `PT_LOAD` record at a time. Write the next two blocks back to back, starting with the range and alignment checks.

```cpp
bool add_load(Image image, const ProgramHeader& program, Executable& plan) {
    if (program.file_size > program.memory_size) {
        return false;
    }
    if (program.memory_size == 0) {
        return true;
    }
    const auto kAddress = program.address;
    if (plan.count == process::kMaxSegments || program.offset > image.size ||
        program.file_size > image.size - program.offset || kAddress < memory::kImageBegin ||
        kAddress >= memory::kImageEnd || program.memory_size > memory::kImageEnd - kAddress ||
        kAddress % memory::kPageSize != 0) {
        return false;
    }
    const auto kAlign = program.alignment;
    if (kAlign > 1 &&
        (!std::has_single_bit(kAlign) || kAddress % kAlign != program.offset % kAlign)) {
        return false;
    }
```

Try reading the first two `if` statements in reverse order. If the file has four bytes to copy but there's no room for even one byte in memory, wouldn't we let it through as soon as we saw a `memory_size` of zero? That's why we compare the lengths first. Only when both sizes are zero do we skip the segment without even using an array slot. If the file size is zero but the memory size is a full page, we really do have to allocate a page full of zeros.

We just checked the program header table. Why check `image.size` again? Being able to read a whole record only tells us that the bytes holding the number `0x2000` are there. Whether we have four bytes of initial data starting at `0x2000` is a separate calculation. Try thinking about the short file again with a length of 232. The table fits, but we can't even reach the first segment's starting offset, `0x1000`.

On the user address space side, we still need to subtract the starting address from `kImageEnd` to see if there's room for the entire segment. We've set aside `[0x10000, 0x400000)` for the program. The parenthesis on the right means `0x400000` itself is excluded.

Now look at `kAlign`. ELF allows 0 or 1 to mean no extra alignment requirement. For a value greater than 1 we use `std::has_single_bit` to check for a power of 2, then check whether dividing the file offset and virtual address by it gives the same remainder. We've added a restriction of our own: the virtual start address must fall on a page boundary. That saves our loader from handling data that starts partway through the first page. <RefLink :id="2" preview="Alignment, file size, and memory size in the program header" />

Finish `add_load` and close the anonymous namespace at the end.

```cpp
    const bool kWritable   = (program.flags & kWrite) != 0;
    const bool kCanExecute = (program.flags & kExecute) != 0;
    if ((program.flags & kRead) == 0 || (kWritable && kCanExecute)) {
        return false;
    }
    for (size_t i = 0; i < plan.count; ++i) {
        const auto& previous = plan.segments[i];
        if (kAddress < previous.address + previous.memory_size &&
            previous.address < kAddress + program.memory_size) {
            return false;
        }
    }
    plan.segments[plan.count++] = {
        .address     = kAddress,
        .memory_size = program.memory_size,
        .bytes       = {.data = image.data + program.offset, .size = program.file_size},
        .writable    = kWritable,
        .executable  = kCanExecute,
    };
    return true;
}

}  // namespace
```

Our `Space::map` only supports read-only, read/write, and read/execute mappings. We turn down segments that don't allow reads and segments that request both write and execute access.

Sketch two adjacent ranges on paper. The first starts at `0x10000` and takes up `0x1000` bytes, so the last address it uses is `0x10fff`. The second starts right at `0x11000`. There's no overlap. What if we extend the first segment by one byte? Now it's taken the very first byte of the second segment.

Read the condition in the loop like this: A starts before B ends, and B starts before A ends. By the end we mean the address just past the last byte used. Since we've checked both lengths, we can safely calculate the ends now. And since every segment has to start at a page boundary, even if one segment uses just one extra byte on the next page, another segment can't start on that page.

## Who Decides Whether the Entry Point Is Valid

Append the public `ParseElf` function to the end of the file. Once we've written the next block we'll be able to read the entire program header table.

```cpp
bool ParseElf(Image image, Executable& output) {
    if (image.data == nullptr || image.size < sizeof(Header)) {
        return false;
    }
    Header header{};
    CopyBytes(&header, image.data, sizeof(header));
    if (!valid_header(header, image.size)) {
        return false;
    }
    Executable plan{};
    plan.entry        = header.entry;
    const auto* table = image.data + header.program_offset;
    for (size_t i = 0; i < header.program_count; ++i) {
        ProgramHeader program{};
        CopyBytes(&program, table + (i * sizeof(program)), sizeof(program));
        if (program.type == kDynamic || program.type == kInterpreter) {
            return false;
        }
        if (program.type == kLoad && !add_load(image, program, plan)) {
            return false;
        }
    }
```

Even `header` itself has to wait for the length check before we read it. After that, we copy each record into the local `program` before accessing its fields. If we see `PT_INTERP` or `PT_DYNAMIC`, the program may need an interpreter or dynamic linking support. We can't provide that yet, so we return failure right away. For a record like our attributes record, we just read it and move on.

We still haven't touched `output`. Suppose the entry point happens to point into the zero-filled part of an executable segment. The page table would allow instruction fetches, but where are the corresponding instructions in the file? So when we finish the function, we'll use `segment.bytes.size` to bound the entry point.

```cpp
    for (size_t i = 0; i < plan.count; ++i) {
        const auto& segment = plan.segments[i];
        if (segment.executable && plan.entry >= segment.address &&
            plan.entry - segment.address < segment.bytes.size) {
            output = plan;
            return true;
        }
    }
    return false;
}
```

::: warning We're checking what this load will use
Don't take `true` as a guarantee that the whole program will run safely to completion. We haven't decoded each instruction or read the section header table. We don't even require the segments in the file to be sorted by address. What we guarantee is that reading program headers and getting segment contents stay within the given bounds, and that the entry point falls in the file-backed part of an executable segment. The caller still has to make sure the supplied `Image` really has that many readable bytes.
:::

## A Real ELF File and Some Deliberately Bad Records

Create this little Linux program in `../lab/elf/parse.cpp`. We deliberately set `entry` to 99 so we can tell if anyone touched it on failure. This time we include only the header and pass `elf.cpp` to the compiler separately.

```cpp
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include "kernel/process/elf.hpp"

int main(int argc, char** argv) {
    if (argc != 2) return 1;
    std::ifstream file(argv[1], std::ios::binary);
    if (!file) return 1;
    std::vector<unsigned char> bytes(std::istreambuf_iterator<char>{file}, {});
    Executable result{};
    result.entry = 99;
    bool ok = ParseElf({bytes.data(), bytes.size()}, result);
    std::printf("ok=%d entry=%llu count=%zu\n", ok,
                static_cast<unsigned long long>(result.entry), result.count);
}
```

Let's give it another file with just the magic number changed. Make sure `of=` points to the experimental copy. `conv=notrunc` tells `dd` to preserve the bytes we haven't changed.

```bash
cd ~/cppos-lab/mine
cp build-05/kernel-programs/probe.elf ../lab/elf/magic.elf
printf '\0' | dd of=../lab/elf/magic.elf conv=notrunc status=none
clang++ -std=c++23 -I. ../lab/elf/parse.cpp kernel/process/elf.cpp -o ../lab/elf/parse
../lab/elf/parse build-05/kernel-programs/probe.elf
../lab/elf/parse ../lab/elf/short.elf
../lab/elf/parse ../lab/elf/magic.elf
```

```text
ok=1 entry=65536 count=2
ok=0 entry=99 count=0
ok=0 entry=99 count=0
```

If you get 99 on the first line too, run `llvm-readelf -h -l` on the original file, check the conditions in `valid_header`, then look at the permissions on both `LOAD` entries. Even if we reject both of the last two files, that doesn't mean we got that long list of checks right. Let's use the test we fetched at Station 2. It builds records using Linux's `<elf.h>` so it can corrupt one field at a time and pass the record to our code.

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch05-elf"
cp "$ref/test/elf.cpp" test/elf.cpp
```

Replace only the top-level `set(PORTABLE_SOURCES ...)` with the block below. Putting `elf.cpp` here lets both the kernel and the Linux tests use the `ParseElf` we just wrote.

```cmake
set(PORTABLE_SOURCES
    kernel/memory/pages.cpp
    kernel/memory/space.cpp
    kernel/process/elf.cpp)
```

Save and close the file, then open `test/CMakeLists.txt`. Find the `foreach` line and add `elf` after `space`. Leave the loop body alone.

```cmake
foreach(suite IN ITEMS pages space elf)
```

```bash
cmake -S . -B build-05 -G Ninja
cmake --build build-05 --target host_elf
ctest --test-dir build-05 -R '^host\.elf$' --output-on-failure
```

Make sure `host.elf` has `Passed` next to it. If you don't even see the test name, check whether `BUILD_TESTING` is enabled. If the test fails, open `test/elf.cpp` and see whether we still detect the overlap when `check_overlap` reverses the segment order.

Last time we asked what to do with a ninth segment. Look at `check_segment_limit`. If all nine need memory, our `plan.count` check rejects the ninth. But if we set the last segment's memory size to zero too, we read nine records and use only eight slots. The array is big enough after all. We've found the entry point and the contents of both segments. Let's [load them into user pages](./05-map-segments.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="Xinuos" title="ELF Object File Format: ELF Header" url="https://gabi.xinuos.com/v42/elf/02-eheader.html" />
  <ReferenceItem :id="2" author="Xinuos" title="ELF Object File Format: Program Loading" url="https://gabi.xinuos.com/v42/elf/08-pheader.html" />
</ReferenceCard>
