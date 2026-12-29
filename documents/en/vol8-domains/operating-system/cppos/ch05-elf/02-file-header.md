---
title: "Opening an ELF File and Reading Its Header"
description: "We compare what od and llvm-readelf show for the same user ELF file, then copy its header byte by byte in C++23 to locate the entry point and program header table."
chapter: 5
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
  source: documents/vol8-domains/operating-system/cppos/ch05-elf/02-file-header.md
  source_hash: a20a9331b610b7096e083f666ffd7afe32a42e8f44ccb2e914d3b4419ff714d5
  translated_at: '2026-12-29T06:04:45+00:00'
  engine: anthropic
  token_count: 1666
---

# Opening an ELF File and Reading Its Header

[We just had the kernel report the size of the user program file](./01-two-images.md). Ours came to 8840 bytes. But `llvm-readelf` clearly gives the entry point as `0x10000`, or 65536 in decimal. The file isn't nearly that big!

## Starting at Byte Zero

Open a Linux terminal. We can read the file directly without starting QEMU. `od` displays the bytes in a format you choose. Here `-Ax` prints the positions on the left in hexadecimal, and `-tx1` displays the data on the right one byte at a time. With `-N 64` we get just the first 64 bytes.

```bash
cd ~/cppos-lab/mine
od -Ax -tx1 -N 64 build-05/kernel-programs/probe.elf
llvm-readelf -h build-05/kernel-programs/probe.elf
```

Here's what we got from `od`. Notice the final `000040`. It marks the position we reached after reading, so there's no data to its right.

```text
000000 7f 45 4c 46 02 01 01 00 00 00 00 00 00 00 00 00
000010 02 00 f3 00 01 00 00 00 00 00 01 00 00 00 00 00
000020 40 00 00 00 00 00 00 00 c8 20 00 00 00 00 00 00
000030 01 00 00 00 40 00 38 00 03 00 40 00 07 00 06 00
000040
```

If you're looking for RISC-V instructions in the first line, you're looking in the wrong place. The opening `7f 45 4c 46` is called the magic number. The last three bytes encode the uppercase letters E, L, and F. We identify the format by the first four bytes, so renaming some other file with an `.elf` extension won't fool us. The `02` that follows means ELF64, and the next `01` tells us it's little-endian. In a multibyte integer the least significant byte comes first. <RefLink :id="1" preview="Reading the first 16 bytes of the file header" />

Let's try the second line. The initial `02 00` gives us 2, meaning a linked executable. Right after it, `f3 00` is `0x00f3`, which gives us machine number 243. Here are a few lines from `llvm-readelf`. Look at the names it gives the type and machine number:

```text
  Type:                              EXEC (Executable file)
  Machine:                           RISC-V
  Version:                           0x1
  Entry point address:               0x10000
  Start of program headers:          64 (bytes into file)
  Start of section headers:          8392 (bytes into file)
```

On that second line, skip the four-byte version number to reach offset `0x18`. Count eight bytes from here and we get `00 00 01 00 00 00 00 00`. There are already two less significant bytes before the `01`, so it represents `1 × 256 × 256`, exactly the entry point `0x10000` in the file header.

We counted 24 bytes from the start of the file to read the number 65536. The first number tells us where the entry point is recorded in the file. The second is what we'll put in `Context::pc` from the last station. The processor will use it to look up the user program's page table, so it's a user virtual address. The file doesn't need to be 65536 bytes long at all.

What about the `40 00 00 00 00 00 00 00` at the start of the third line? Notice the explicit `bytes into file` after the value in the output. This time we count 64 bytes from the start of the file to find a table called the program header table. We'll use it to find where the file stores the instructions around the entry point. The next eight bytes give us `0x20c8`, the offset of the section header table. We'll use a tool to list the sections shortly.

## Where the File Starts in the Kernel

When we opened the file in the terminal, we found the magic number at offset zero. But the kernel gets `kPrograms[0].image.data`. Can we use the address it points to directly as the address of a 64-bit integer? Still in `mine`, check the kernel we just built that only reports the file size.

```bash
llvm-nm -n build-05/kernel.elf | grep -E 'name_probe|data_probe|end_probe|kPrograms'
```

```text
0000000080200148 r name_probe
000000008020014e r data_probe
00000000802023d6 r end_probe
00000000802023d8 R kPrograms
```

Our `data_probe` address ends in `4e`, leaving a remainder of 6 when divided by 8. Look at the `images.S` we generated last time. `"probe"` and its terminating zero take exactly 6 bytes, immediately followed by the embedded file. Only after the end of the file does the assembler use `.balign 8` to align the directory. The directory is aligned, but there's no such guarantee for the file address it holds.

::: warning Don't cast this address to a file header pointer and read its members
What we have is a range of bytes that may not meet the structure's alignment requirements. Even if the linker happens to give you an address divisible by 8, don't count on that for every input. Once we've checked that we have enough bytes, we'll use `CopyBytes` to copy them into a local object.
:::

## Giving the Bytes Names in C++

Back in the project we're writing by hand, create `kernel/process/elf.cpp`. Add just the following part for now. Leave the top-level build file alone.

```cpp
#include "kernel/process/elf.hpp"

#include <stddef.h>
#include <stdint.h>

#include <bit>

#include "base/bytes.hpp"
#include "kernel/memory/page_config.h"

namespace {
constexpr uint32_t kElfMagic             = 0x464c457f;
constexpr uint8_t  kElf64                = 2;
constexpr uint8_t  kLittleEndian         = 1;
constexpr uint8_t  kCurrentVersion       = 1;
constexpr uint16_t kExecutable           = 2;
constexpr uint16_t kRiscV                = 243;
constexpr uint16_t kExtendedCount        = UINT16_MAX;
constexpr size_t   kInstructionAlignment = 2;

struct Header {
    uint32_t magic;
    uint8_t  file_class;
    uint8_t  encoding;
    uint8_t  ident_version;
    uint8_t  os_abi;
    uint8_t  abi_version;
    uint8_t  padding[7];
    uint16_t type;
    uint16_t machine;
    uint32_t version;
    uint64_t entry;
    uint64_t program_offset;
    uint64_t section_offset;
    uint32_t flags;
    uint16_t header_size;
    uint16_t program_size;
    uint16_t program_count;
    uint16_t section_size;
    uint16_t section_count;
    uint16_t string_index;
};

static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(Header) == 64 && offsetof(Header, entry) == 24 &&
              offsetof(Header, program_count) == 56);
}
```

We don't need `section_offset` yet. Could we just leave it out? Remember, we're copying the whole block with everything in its original position. Take eight bytes out of the middle and all the following members move up. Use `offsetof` to ask the compiler how far each member starts from the beginning of the object. We've made a point of checking that `entry` is at offset 24 and `program_count` at offset 56, and that the whole object takes exactly 64 bytes. We're using C++23 here. `std::endian::native` checks the byte order of the machine we're compiling for. We'll check the file's own byte order separately later.

Now look at `kElfMagic`. How did it become `0x464c457f`? Read the first four bytes of the first line as a little-endian integer and the low eight bits are `7f`. Next, look for `38 00` and `03 00` on the last line. `program_size` gives the size of each record, 56 bytes, and `program_count` tells us there are three records in all. Don't mistake 56 for the length of the whole table.

## Trying Out Our Own Structure

Create a separate directory for our experiments. We'll use it a few more times. If `mkdir` says `elf` already exists, pick a new directory name for this experiment and change the references to `../lab/elf` below accordingly. The following `header.cpp` runs only on Linux. We won't add it to the kernel project.

```bash
cd ~/cppos-lab/mine
mkdir -p ../lab
mkdir ../lab/elf
```

We'll temporarily include the implementation file in this little program to get access to `Header` in the anonymous namespace in the same translation unit. The kernel doesn't have an interface for opening files yet, so we'll borrow C++ file streams on Linux for the experiment and deliberately start reading into the second byte of the array.

```cpp
#include <cstdio>
#include <fstream>
#include "kernel/process/elf.cpp"

int main() {
    std::ifstream file("build-05/kernel-programs/probe.elf", std::ios::binary);
    alignas(Header) unsigned char bytes[sizeof(Header) + 1]{};
    if (!file.read(reinterpret_cast<char*>(bytes + 1), sizeof(Header))) {
        std::puts("cannot read 64 bytes");
        return 1;
    }
    Header header{};
    CopyBytes(&header, bytes + 1, sizeof(header));
    std::printf("entry=%#llx table=%llu count=%u stride=%u\n",
                static_cast<unsigned long long>(header.entry),
                static_cast<unsigned long long>(header.program_offset),
                unsigned(header.program_count), unsigned(header.program_size));
}
```

Build and run from `mine` as before. `-I.` tells the compiler to look in the current directory for the project files. Since the experiment already includes `elf.cpp`, don't pass it to the compiler again as a second source file.

```bash
clang++ -std=c++23 -I. ../lab/elf/header.cpp -o ../lab/elf/header
../lab/elf/header
```

```text
entry=0x10000 table=64 count=3 stride=56
```

If you see `cannot read 64 bytes`, use `pwd` to make sure you launched the program from `mine`, then check that `kernel_app_probe` from the first article built successfully. So far we've only checked that the file header is long enough. We haven't worked out whether the remaining bytes can hold three records yet.

Keep `../lab/elf/header.cpp` around. We'll recompile this little program next time. Keep the `build-05/kernel-programs/probe.elf` it reads too. We'll use it to [pick up at offset 64](./03-program-headers.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="Xinuos" title="ELF Object File Format: ELF Header" url="https://gabi.xinuos.com/v42/elf/02-eheader.html" />
</ReferenceCard>
