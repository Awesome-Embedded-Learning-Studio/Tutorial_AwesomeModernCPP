---
title: "How the Program Header Table Gives Each Segment Its Virtual Address"
description: "We compare the section header table, program header table, and raw bytes, then define an ELF64 program header and the kernel's load plan."
chapter: 5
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
  source: documents/vol8-domains/operating-system/cppos/ch05-elf/03-program-headers.md
  source_hash: 0d9f9d4df1ac0ee7b83db91f70ab1d7139eb1db19e0a6559b41b6b711eb7d87e
  translated_at: '2026-12-29T06:04:45+00:00'
  engine: anthropic
  token_count: 1598
---

# How the Program Header Table Gives Each Segment Its Virtual Address

We only put two `PT_LOAD` entries in `user.ld`. How did [our last program](./02-file-header.md) get `count=3`? Check the section header table too and, at least here, we get a whopping seven records. How many times should our loader loop?

## Finding Two Segments in Three Records

Return to the project we're writing by hand in the terminal. Give `llvm-readelf` an uppercase `-S` for the section header table, then a lowercase `-l` for the program header table. Both commands read the same `probe.elf`.

```bash
cd ~/cppos-lab/mine
llvm-readelf -S build-05/kernel-programs/probe.elf
llvm-readelf -l build-05/kernel-programs/probe.elf
```

We've picked out a few sections we often see when writing linker scripts. Look at `Off` in the last two lines. Why do both say `002004`?

```text
  [Nr] Name              Type            Address          Off    Size   ES Flg Lk Inf Al
  [ 1] .text             PROGBITS        0000000000010000 001000 00006e 00  AX  0   0  2
  [ 2] .data             PROGBITS        0000000000011000 002000 000004 00  WA  0   0  4
  [ 3] .bss              NOBITS          0000000000011004 002004 000004 00  WA  0   0  4
  [ 4] .comment          PROGBITS        0000000000000000 002004 000029 01  MS  0   0  1
```

Follow `.data` across the row. `Address` gives `0x11000`, where the program reads the integer at runtime. `Off` sends us to file offset `0x2000` for its initial value. Use `od` to skip the first 8192 bytes, then read the four bytes of the integer and eight more to see whether the next value is zero.

```bash
od -Ax -tx1 -j 8192 -N 12 build-05/kernel-programs/probe.elf
```

```text
002000 28 00 00 00 4c 69 6e 6b 65 72 3a 20
00200c
```

Read the first four bytes as little-endian and we get `0x28`, the 40 we put in `g_seed`. And next? We actually got `Linker:` and a space (`20`). That's text from `.comment`! Look back at `.bss`. Its type is `NOBITS`. We reserved four bytes in memory for `g_result` without storing four corresponding zeros in the file. That's how `.comment` can start at the same offset.

Switch to the output of `llvm-readelf -l` and we'll see how the kernel avoids those letters. Read all the way down to the list of section names.

```text
Program Headers:
  Type           Offset   VirtAddr           PhysAddr           FileSiz  MemSiz   Flg Align
  LOAD           0x001000 0x0000000000010000 0x0000000000010000 0x00006e 0x00006e R E 0x1000
  LOAD           0x002000 0x0000000000011000 0x0000000000011000 0x000004 0x000008 RW  0x1000
  ATTRIBUTES     0x00202d 0x0000000000000000 0x0000000000000000 0x000063 0x000063 R   0x1

 Section to Segment mapping:
  Segment Sections...
   00     .text
   01     .data .bss
   02     .riscv.attributes
   None   .comment .shstrtab
```

Work up from `Section to Segment mapping` at the bottom. Segment 00 holds only `.text`, while segment 01 holds both `.data` and `.bss`. Program header 02 describes RISC-V attributes. We need to visit all three program headers, but only the two segments marked `LOAD` go into user memory.

The writable segment's `FileSiz` is 4, so we can take just 4 bytes from the file. But `MemSiz` is 8. What happens to the other 4 bytes? ELF requires them to read as zero in memory. We can zero `g_result` without the kernel ever looking up the name `.bss`. <RefLink :id="1" preview="The two PT_LOAD sizes and the zero-fill requirement" />

Let's find the entry point `0x10000` from last time. It's right at the start of the first segment, so the instructions start at `0x1000` in the file. What if we wanted the byte at virtual address `0x10002`? Subtract `0x10002 - 0x10000` to get an offset of 2 within the segment. Since 2 is less than this segment's `FileSiz`, we can add the file offset `0x1000` and read at `0x1002` in the file. Try the same calculation for `0x11004` in the second segment and the offset of 4 exactly equals its `FileSiz`. We can no longer read from the file.

::: warning The user program doesn't get to pick the kernel's physical pages
`PhysAddr` in the program header table happens to match `VirtAddr`. We take the latter as a user virtual address and let `Pages::take` allocate the physical pages that actually hold the data. Writing directly to `0x11000` from the file as a physical address would bypass our own page pool entirely.
:::

## Reading One Record

We know where the program header table begins and how long each record is. Pass the two decimal numbers from last time to `od`. Use `-j` to skip the first 64 bytes and `-N` to limit the read to 56 bytes.

```bash
od -Ax -tx1 -j 64 -N 56 build-05/kernel-programs/probe.elf
```

```text
000040 01 00 00 00 05 00 00 00 00 10 00 00 00 00 00 00
000050 00 00 01 00 00 00 00 00 00 00 01 00 00 00 00 00
000060 6e 00 00 00 00 00 00 00 6e 00 00 00 00 00 00 00
000070 00 10 00 00 00 00 00 00
000078
```

Divide the first eight bytes of the first line into two groups. Type 1 is `PT_LOAD`, and the permissions right next to it, 5, mean readable and executable. The tool printed `Flg` near the end, yet in the file it comes before the offset. Our structure has to follow the order in the ELF64 file. Append the following after the last `}` in `kernel/process/elf.cpp`, reopening the anonymous namespace we used earlier.

```cpp
namespace {
constexpr uint32_t kLoad        = 1;
constexpr uint32_t kDynamic     = 2;
constexpr uint32_t kInterpreter = 3;
constexpr uint32_t kExecute     = 1;
constexpr uint32_t kWrite       = 2;
constexpr uint32_t kRead        = 4;

struct ProgramHeader {
    uint32_t type;
    uint32_t flags;
    uint64_t offset;
    uint64_t address;
    uint64_t physical_address;
    uint64_t file_size;
    uint64_t memory_size;
    uint64_t alignment;
};

static_assert(sizeof(ProgramHeader) == 56 && offsetof(ProgramHeader, address) == 16 &&
              offsetof(ProgramHeader, alignment) == 48);
}
```

Count 16 bytes from `0x40` and the virtual address starts at `0x50`. Now look at `0x70`, exactly 48 bytes from the start of the record. It holds the alignment requirement, `0x1000`. Where does the second record start? Add the record size, 56, to the table's starting offset, 64, and we get 120. Change the command to `-j 120 -N 56` and see if the file and memory sizes are the 4 and 8 we just saw.

## Which Numbers the Page Table Code Needs

Once we've checked the file and we're ready to call `Space::map`, does it need to know how we found `0x2000` in the program header table? For the copy, all we need to tell it is where to copy from and how many bytes to copy. So we'll store the checked results separately in a structure called `Executable`. Create `kernel/process/process_config.h` and set a capacity for the array of segments. Include the number of bytes we'll reserve for startup arguments later too.

```cpp
#pragma once

#include <stddef.h>

namespace process {
inline constexpr size_t kMaxSegments  = 8;
inline constexpr size_t kArgumentSize = 128;
}
```

Go back to `kernel/process/elf.hpp`. Add the header we just wrote after the existing `stdint.h`. The first few lines should now look like this:

```cpp
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "kernel/process/process_config.h"
```

We'll still need the `Image` below that, so don't replace it. Find the `};` that ends the definition of `Image` and add the following after it:

```cpp
struct Segment {
    uintptr_t address;
    size_t    memory_size;
    Image     bytes;
    bool      writable;
    bool      executable;
};

struct Executable {
    uintptr_t entry;
    Segment   segments[process::kMaxSegments];
    size_t    count;
};

[[nodiscard]] bool ParseElf(Image image, Executable& output);
```

Let's fill in the second `LOAD`. The user needs 8 bytes of memory starting at `0x11000`, so `address` gets `0x11000` and `memory_size` gets 8. Where should the kernel look for the initial value? Add the offset to the start of the file and put the resulting `image.data + 0x2000` in `bytes.data`. Only 4 goes in `bytes.size`.

Now the same `Image` type can describe a whole file or a small part of it. The latter just borrows the original bytes. Don't modify or free the file before the copy is done.

You can also check the new structure definitions with [the little file header reader from the second article](./02-file-header.md). Recompiling it will also check the assertions in `elf.cpp`. If the offset of `address` is wrong, see if you put `flags` at the end.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ../lab/elf/header.cpp -o ../lab/elf/header
../lab/elf/header
```

We left eight slots in `segments`, and today's file only needs two. What if a file insists it has nine segments to load? [Next we'll write `ParseElf`](./04-validate.md). We won't hand over the load plan until we've checked the entire table.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="Xinuos" title="ELF Object File Format: Program Loading" url="https://gabi.xinuos.com/v42/elf/08-pheader.html" />
</ReferenceCard>
