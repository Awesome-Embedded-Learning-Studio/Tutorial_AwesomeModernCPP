---
title: "Filling Physical Pages by Segment Before Mapping Them for the User"
description: "We use Space::map to load segments a page at a time, read back the data on Linux, try writing to a code page, and take a segment across two page boundaries."
chapter: 5
order: 5
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch05-elf/05-map-segments.md
  source_hash: c5e523e4fb571e888f718454d4f1d7654cb780d601209d47614d3f05da431561
  translated_at: '2026-12-29T06:07:48+00:00'
  engine: anthropic
  token_count: 1794
---

# Filling Physical Pages by Segment Before Mapping Them for the User

We've barely finished deciding that nobody gets to write to a code page, and here we are about to write over a hundred bytes of machine instructions to one. Set up an executable mapping with `space.map` and then try to fill it with `space.write`, and the checks we wrote at Station 3 will have something to say about it.

Open `kernel/memory/space.cpp` in the terminal and read up from the end of `Space::map`. We've actually done half the work already.

```bash
cd ~/cppos-lab/mine
```

```cpp
    auto* entry = walk(address, true);
    if (!entry || *entry != 0) {
        return false;
    }
    CopyBytes(page.get(), bytes, size);
    *entry = encode(page.release()) | kFlags;
    return true;
}
```

Look at the first argument to `CopyBytes`. We're loading the code in `probe.elf` that starts executing at `0x10000`, yet we pass in `page.get()`. The kernel hasn't enabled the user's page table yet, so it can write to the physical page through the pointer the page pool gave us. Only after we've copied those `0x6e` bytes does the next line put the physical page number and permissions into the page table entry for `0x10000`.

Scroll down to `Space::write`. Now the destination it takes is a virtual address in the user program. If we pass `0x10000`, `check` has to look for `kWrite` in the page table entry we just filled in. But `permissions(Access::kExecute)` only added execute permission to a readable user page. Where would write permission come from? We can't change even one byte. The nice thing about this order is that at no point do we need to give the user program a page it can both write to and execute. <RefLink :id="2" preview="R, W, and X in a RISC-V page table entry control reads, writes, and instruction fetches respectively" />

## How Many Calls to map per Segment

[The `Segment` we got last time](./04-validate.md) has two lengths. The data segment has a `bytes.size` of 4, but the program needs a `memory_size` of 8. If we copy eight bytes straight from file offset `0x2000`, guess what ends up in `g_result`? Let's look at the raw file in the terminal again.

```bash
od -Ax -tx1 -j 8192 -N 12 build-05/kernel-programs/probe.elf
```

```text
002000 28 00 00 00 4c 69 6e 6b 65 72 3a 20
00200c
```

The four bytes immediately after 40 are `4c 69 6e 6b`. We're already reading text from `.comment`! ELF requires us to zero the extra four bytes in memory. Look for `page.words.fill(0)` in `kernel/memory/pages.cpp`. The entire page we get from `take()` has already been zeroed. All we have to do here is copy the first four bytes. <RefLink :id="1" preview="ELF requires the part of a loadable segment beyond the file contents to be zero" />

Let's try a bigger segment. Suppose the file gives us 4098 bytes and the program needs 8193. Filling the first page uses 4096 bytes, leaving two for the start of the second page. Do we still need to allocate the third? Count from zero to offset 8192 and the last byte the program needs falls right at the start of the third page.

Create `kernel/process/load.hpp`. Eventually we'll hand the caller a page table and a set of initial register values, so the interface takes references to both `Space` and `Context`. Today we'll write the loop that loads the segments. In the next article you'll be able to pass startup arguments to the program.

```cpp
#pragma once

#include "kernel/device/rv64/trap.hpp"
#include "kernel/memory/space.hpp"
#include "kernel/process/elf.hpp"

[[nodiscard]] bool LoadUser(Space& space, Context& context, Image image, const char* args);
```

Create `kernel/process/load.cpp` too and start with this code. We'll call the functions here from a separate little program, so leave CMake alone for now.

```cpp
#include "kernel/process/load.hpp"

#include <stddef.h>

#include <algorithm>
#include <utility>

#include "kernel/device/rv64/trap.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/space.hpp"
#include "kernel/process/elf.hpp"
#include "kernel/process/process_config.h"

namespace {
bool map_segment(Space& space, const Segment& segment) {
    Access mode = Access::kRead;
    if (segment.executable) {
        mode = Access::kExecute;
    } else if (segment.writable) {
        mode = Access::kWrite;
    }
    for (size_t offset = 0; offset < segment.memory_size; offset += memory::kPageSize) {
        const size_t kLeft = offset < segment.bytes.size ? segment.bytes.size - offset : 0;
        const auto*  data  = kLeft == 0 ? nullptr : segment.bytes.data + offset;
        if (!space.map(segment.address + offset, mode, data, std::min(kLeft, memory::kPageSize))) {
            return false;
        }
    }
    return true;
}
}
```

Last time we rejected segments that don't allow reads and ruled out requests for both write and execute access. Look back at `kLeaf` in `permissions`. Its definition already includes `kRead`. So we start `mode` at `kRead` and switch to `kExecute` only for an executable segment. For a data segment, choosing `kWrite` gives us both reads and writes.

Write out the two additions from the second iteration on paper. We already calculated `image.data + program.offset` in `add_load` last time, so `segment.bytes.data` points to the segment's first byte in the file. Suppose this large segment also has a file offset of `0x2000`. This time we want two bytes at `0x2000 + 0x1000`. What about the destination? If the segment's virtual address starts at `0x11000`, we send those bytes to `0x12000` and `0x12001`. On both sides we're adding `offset`, the offset within the segment. Don't add the file offset `0x2000` a second time.

On the third iteration, try subtracting 8192 from 4098. We're using unsigned numbers here. Subtract directly and we get a huge length. Even `std::min` would agree to copy another whole page. So we subtract only when `offset` is less than the length of the file contents. Once we run out of file bytes, we set `kLeft` to zero and avoid pointer arithmetic beyond the file too. Look at `size != 0 && !bytes` at the start of `Space::map`. With a length of zero even a null pointer passes the check, and `CopyBytes` won't need to read from the source address.

::: warning The unused tail of a page is mapped too
We count the length of a segment in the file, but the processor checks permissions a whole page at a time. Try finding where the page table entry records that the data segment is only eight bytes long. The ninth byte is still on the same writable page. So we have to zero even the unused part of the last page, or the next program could read what the previous one left behind.
:::

## Reading 40 Without Switching Page Tables

Write the following experiment in `../lab/elf/map.cpp`. As before, we'll read the real `probe.elf` from the terminal. To call `map_segment` in the anonymous namespace on its own, we'll temporarily include the unfinished `load.cpp`. We let `Space::read` walk the new page table in software. That way we can read the contents at a user address right in the terminal without having the processor execute the RISC-V instructions there.

```cpp
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include "kernel/process/load.cpp"

int main() {
    std::ifstream file("build-05/kernel-programs/probe.elf", std::ios::binary);
    std::vector<unsigned char> bytes(std::istreambuf_iterator<char>{file}, {});
    Executable plan{};
    assert(ParseElf({bytes.data(), bytes.size()}, plan) && plan.count == 2);
    Space space;
    assert(space.create());
    for (size_t i = 0; i < plan.count; ++i) {
        assert(map_segment(space, plan.segments[i]));
    }
    int values[2]{};
    assert(space.read(values, plan.segments[1].address, sizeof(values)));
    unsigned char byte = 7;
    bool wrote = space.write(plan.entry, &byte, 1);
    std::printf("data=%d bss=%d code_write=%d\n", values[0], values[1], wrote);
```

Next we'll check the third page from our hypothetical example too. Append the following inside `main`. We've created a separate `Space` so we don't compete with the program we just loaded for the same addresses.

```cpp
    Space other;
    assert(other.create());
    std::vector<unsigned char> content(4098, 7);
    Segment sample{memory::kImageBegin, 8193, {content.data(), content.size()}, true, false};
    assert(map_segment(other, sample));
    for (size_t offset : {4095, 4096, 4097, 4098, 8192}) {
        assert(other.read(&byte, sample.address + offset, 1));
        std::printf("%zu: %u\n", offset, unsigned(byte));
    }
}
```

Compile from `mine` as before, using the local Clang and the Linux standard library. The existing `test/poison.cpp` provides `Require` and page access checks for the test, so we enable AddressSanitizer too. Don't add `-DNDEBUG` or we'll lose even the calls inside `assert`.

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. -fsanitize=address,undefined ../lab/elf/map.cpp \
    kernel/process/elf.cpp kernel/memory/pages.cpp kernel/memory/space.cpp \
    test/poison.cpp -o ../lab/elf/map
../lab/elf/map
```

```text
data=40 bss=0 code_write=0
4095: 7
4096: 7
4097: 7
4098: 0
8192: 0
```

At 4097 we still get the 7 supplied by the file, and at the next byte we get zero. If the last `read` doesn't get the byte at offset 8192, check whether you used `segment.bytes.size` as the loop bound. The `code_write=0` on the first line means our software page table walk rejected the write. We haven't let the processor execute any user code yet.

But we filled all of `content` with 7. Could we tell from these lines if the second page got another copy of `content[0]` and `content[1]`? Add `content[4096] = 9;` just after constructing `content`, then recompile and run with the same commands. When we tried this cross-page code on its own, only the reading at offset 4096 changed to 9. If you still get 7, check the source pointer passed to `space.map` on the second iteration.

We can read data at user addresses now, but we still have nowhere to put the string `UserStart` wants. Next we'll [prepare its stack and argument](./06-stack-argument.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="Xinuos" title="ELF Object File Format: Program Loading" url="https://gabi.xinuos.com/v42/elf/08-pheader.html" />
  <ReferenceItem :id="2" author="RISC-V International" title="Supervisor-Level ISA: Page-Based Virtual-Memory Systems" url="https://docs.riscv.org/reference/isa/v20260120/priv/supervisor.html" />
</ReferenceCard>
