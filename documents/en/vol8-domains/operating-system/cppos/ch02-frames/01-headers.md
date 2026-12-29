---
title: "Which C++ Headers Can We Still Use in an RV64 Kernel"
description: "We compile a C++23 snippet that uses array and memory with Clang for both Linux and RV64, then set up two header search paths for the bare-metal target."
chapter: 2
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
  source: documents/vol8-domains/operating-system/cppos/ch02-frames/01-headers.md
  source_hash: 645c5bcce3250e36b2bc81ea7d69f91abb62acf95b980786a1541699aacadd7b
  translated_at: '2026-12-29T06:04:15+00:00'
  engine: anthropic
  token_count: 1584
---

# Which C++ Headers Can We Still Use in an RV64 Kernel

[Last time, we got the kernel to shut down the machine on its own](../ch01-boot/05-shutdown.md). Before shutting down, though, we’d like somewhere to store 512 64-bit integers. We’ll be using that block of memory over and over, which brings to mind an old standby from everyday C++: `std::array`. Next time we need it, we can just call `fill` to set the whole thing to the same value.

Well, Clang didn’t even get as far as the array definition. It said it couldn’t find `array`. But didn’t we just use `<stdint.h>` last time?

## Same clang++, different target, missing header

Let’s stay in the Linux terminal. Keep [the project that could shut itself down from the fifth article in Station 1](../ch01-boot/05-shutdown.md) in `~/cppos-lab/mine`. You can leave its `build` directory alone, too. If you also tried [the zeroing experiment in the sixth article](../ch01-boot/06-boot-lab.md), we won’t be using the modified kernel from that experiment here. For now, we’ll try a little C++23 code outside the project.

```bash
mkdir -p ~/cppos-lab/lab
cd ~/cppos-lab/lab
```

Type in the following lines. Along with `<array>`, we’ve thrown in `<memory>`. Its `std::unique_ptr` will come in handy when we get to returning memory automatically. Right now we just want to see whether the compiler can make sense of the header.

```cpp
#include <array>
#include <memory>

using Words = std::array<unsigned long, 512>;
static_assert(sizeof(Words) == 4096);
extern "C" unsigned long first(const Words& words) {
    return words.front();
}
```

We’re running this experiment on 64-bit Linux and with the RV64 calling convention we’ll select below. An `unsigned long` takes up 8 bytes in both cases. `Words` is an alias for the array type. We use `static_assert` to have the compiler check how many bytes the whole array takes up. The job of `first` is simpler still: it returns the first number in the array. Save the file.

Let’s try a native Linux compile first to see whether the compiler recognizes both headers.

```bash
cd ~/cppos-lab/lab
command -v clang++ ld.lld llvm-nm
clang++ --version
clang++ -std=c++23 -fsyntax-only headers.cpp
```

With `-fsyntax-only`, the compiler stops once it’s checked the source. We didn’t ask it to link anything, so of course we don’t need a `main`. If you already get an error about a missing `array` here, you’re still missing a local C++ compiler. Check [the list of tools on the home page](../index.md#动手之前要备好的工具). Once you can compile natively on Linux, let’s try targeting RV64 instead.

```bash
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -ffreestanding -fno-exceptions -fno-rtti -std=c++23 -O2 \
    -fsyntax-only headers.cpp
```

We used Clang 23.1.7 for this experiment. Here’s the part after the filename in the first line of the diagnostic, along with the offending line.

```text
headers.cpp:1:10: fatal error: 'array' file not found
    1 | #include <array>
      |          ^~~~~~~
1 error generated.
```

If you’ve already installed a RISC-V bare-metal toolchain, even this compile might have worked. Try adding `-v` before `-fsyntax-only` and looking at the directories after `#include <...> search starts here:`. That tells us where Clang looked this time.

In Station 1, specifying `--target=riscv64-unknown-elf` told Clang which processor to generate instructions for. Clang ships with a few headers of its own, which let us use `<stdint.h>` here. That doesn’t mean it also ships with a C++ standard library for this target. In Clang’s cross-compilation guide, selecting a target and locating the headers it needs are separate topics. <RefLink :id="1" preview="Where Clang looks for headers and libraries once we’ve selected a target." />

## Where to get the two headers

In Station 1, we had Git check out just `ch01-boot`. In that same repository, expand the checkout to cover the entire `cppos` directory. We’ll be back to compare code in the next few stations.

```bash
cd ~/cppos-lab/source
git sparse-checkout add code/volumn_codes/vol8-labs/cppos
```

If you downloaded the full repository, skip those two lines. If you already have the repository in `~/cppos-lab/source`, you can skip the commands below to create a link, too.

If your full repository is somewhere else, open a terminal at **the root of the full repository**. Check that `~/cppos-lab/source` doesn’t exist yet, then enter the next two lines. From now on, going into `source` will take you to your original repository.

```bash
mkdir -p ~/cppos-lab
ln -sT "$PWD" "$HOME/cppos-lab/source"
```

Follow [the list of tools on the home page](../index.md#动手之前要备好的工具) to install a bare-metal RV64 GCC with a multilib variant for `rv64imac` paired with `lp64`. What we want is the set of C++ standard library headers it ships with, the ones GCC’s libstdc++ supplies for bare metal. We’ll still compile with the same Clang as before. You won’t have to type a single GCC command.

Once GCC is installed, look under its `include/c++/<version>` directory for the headers. We’re using GCC 16.2.0, which put them in `/usr/riscv64-elf/include/c++/16.2.0` on our machine. That’s what we’ve used in the commands below. Substitute the path for your installation.

```bash
headers=/usr/riscv64-elf/include/c++/16.2.0
ls "$headers/array" "$headers/memory"
ls "$headers/riscv64-elf/rv64imac/lp64/bits/c++config.h"
```

`headers` is just a Bash variable to save us some typing in the next few commands. You’ll need to set it again if you open a new terminal. Once both `ls` commands list a file, let’s look a little deeper.

## Why we have to dig so deep when the headers are right there

Compare the paths in those two `ls` commands. We found `array` right in the version directory, but it indirectly includes `bits/c++config.h`, and we have to pick a copy of that file to match our instruction set and calling convention. We chose `lp64` under `rv64imac`, corresponding to `-march` and `-mabi` in the earlier command. The directory we pass to `-isystem` needs to have `bits` under it, so we stop at `lp64`.

```bash
cd ~/cppos-lab/lab
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -ffreestanding -fno-exceptions -fno-rtti -std=c++23 -O2 \
    -isystem "$headers" \
    -isystem "$headers/riscv64-elf/rv64imac/lp64" \
    -c headers.cpp -o headers.o
llvm-nm headers.o
```

This time we got an object file. Since we gave the function `extern "C"` linkage, we can look up its name directly in the symbol table.

```text
0000000000000000 T first
```

Notice the `-c` this time. Before, we just checked syntax. Now we have an object file, but we haven’t linked it into a kernel yet. For example, if we zero a big chunk of memory, Clang might emit a call to `memset`. Even if it finds every header, the linker will still have to find an implementation of that function. <RefLink :id="2" preview="Byte manipulation functions Clang may still call in a freestanding environment." />

::: warning Don’t add these two paths to every C++ build
If you put them in a global `CPLUS_INCLUDE_PATH`, even the Linux program we started with might pick up the bare-metal configuration. We’ll add the two `-isystem` options only when compiling C++ for RV64.
:::

Now that `array` compiles, can we be sure the compiler and headers are a good match? We tried Clang 18.1.3 with those same GCC 16.2.0 bare-metal headers. When we got to the code that uses `std::span` in Station 3, we saw this error in `bits/stl_iterator.h`:

```text
error: member access into incomplete type 'const __normal_iterator<unsigned char *, __iter_tag>'
```

If you get the same error, there’s no point adding more directories to `-isystem`. The compiler is already reading the code in the header. We need to check which version we’re actually running. We kept the same bare-metal headers and got the code to compile by switching to Clang and LLD 20.1.2. Follow [the list of tools on the home page](../index.md#动手之前要备好的工具) to switch to version 20 or later, then try both the Linux and RV64 compile commands again. You don’t need to edit the standard library.

Once we hook up the Linux tests, CMake will ask the bare-metal GCC for this directory itself, saving us the typing. So far we haven’t touched the project in `mine`. Keep the little program you just wrote. [Next time, we’ll put those 512 integers in a single kernel page](./02-page.md) and see what else we need besides 4096 bytes.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="LLVM" title="Cross-compilation using Clang" url="https://clang.llvm.org/docs/CrossCompilation.html" />
  <ReferenceItem :id="2" author="LLVM" title="Clang Compiler User’s Manual: Freestanding Builds" url="https://clang.llvm.org/docs/UsersManual.html#freestanding-builds" />
</ReferenceCard>
