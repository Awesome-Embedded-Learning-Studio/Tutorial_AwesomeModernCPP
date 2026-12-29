---
title: "Giving unique_ptr a Deleter That Returns a Page"
description: "We put a local object in charge of returning a page frame, watch the page count inside and outside its scope on Linux, then bring the deleter and error checks into the kernel."
chapter: 2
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
  source: documents/vol8-domains/operating-system/cppos/ch02-frames/05-owner.md
  source_hash: a1c23ff96bd8bd75ee57549b460c3cbbae99b2bea45957eb1e13e98cdc654a34
  translated_at: '2026-12-29T06:07:30+00:00'
  engine: anthropic
  token_count: 1594
---

# Giving unique_ptr a Deleter That Returns a Page

Near the end of [our last experiment](./04-reuse.md), we wrote `return pool.release(next) ? 0 : 4;`. What if we find a nonzero number in the loop and want to `return 5;` right away? We’d have to remember to return the page before that `return` too. Add another early exit and there’s one more place to remember it.

But when you define a local variable, when do you ever worry about where the function will return so you can destroy the variable there? As long as we leave the enclosing braces normally, the destructor runs when it should. Let’s arrange to return the page there too.

## Why we can’t delete this page

As usual, we’ll try this on Linux. Go back to your own project and open the experiment file outside it.

```bash
cd ~/cppos-lab/mine
```

If you’ve used `std::unique_ptr<int>`, you probably know this smart pointer can take sole responsibility for cleaning up an object. How does it normally clean up an `int`? The default deleter applies `delete` to the pointer. But the address we got from `take` points to an array element inside `g_pages`. We never allocated this `Page` separately with `new`, so applying `delete` to it would be undefined behavior. <RefLink :id="1" preview="How unique_ptr uses a deleter to clean up the object it owns, and how a custom deleter differs from the default." />

Fortunately, there’s room for one more type inside the angle brackets after `unique_ptr`. We’ll use it to specify who to call for cleanup. Put the following at the start of `owner.cpp`.

```cpp
#include "kernel/memory/pages.hpp"

#include <cstdio>
#include <cstdlib>
#include <memory>

void Require(bool ok, const char* message) {
    if (!ok) {
        std::puts(message);
        std::abort();
    }
}

namespace {
struct ReleasePage {
    void operator()(Page* page) const noexcept {
        Require(Pages::self().release(page), "invalid page release");
    }
};
using OwnedPage = std::unique_ptr<Page, ReleasePage>;
}
```

`Require` is a check we’ve added to this little program. Look at the first argument we pass it: the return value of `release`. If the page pool refuses to take the page back, we call `std::puts` to print the reason and then `std::abort` to terminate the program. If we let that error slide and wait until the next time we can’t borrow a page to investigate, how will we ever find out which return went wrong?

If the `operator()` inside `ReleasePage` is unfamiliar, try reading it as two statements on paper. First you define an object with `ReleasePage give_back;`. Then you can use that object like a function, writing `give_back(page);`. That calls `give_back`’s `operator()`, which still does the same `release` we wrote last time. The trailing `const` means we don’t need to modify the deleter itself, and `noexcept` means no exception will escape the function.

With that `using` declaration, `OwnedPage` now stands for the whole type. As long as it still holds a non-null pointer, its destructor passes that pointer to the deleter we just wrote. If `take()` returned a null pointer, destruction won’t call the deleter. <RefLink :id="2" preview="When the unique_ptr destructor calls get_deleter()(get())." />

## How many pages a pair of braces can change

Add `main` at the end of `owner.cpp`. For now we won’t put anything in the page. We just want to see when the free page count changes.

```cpp
int main() {
    auto& pool = Pages::self();
    {
        OwnedPage page(pool.take());
        Require(page != nullptr, "allocation");
        std::printf("inside: %zu\n", pool.available());
    }
    std::printf("outside: %zu\n", pool.available());
}
```

We put `pool` outside the inner braces because we’ll need to ask the same pool again once we’re past them. Find where we define `page` and where it goes out of scope. There isn’t a single `release` in `main`. What number do you think the second line will print?

```bash
cd ~/cppos-lab/mine
clang++ -std=c++23 -I. ../lab/owner.cpp kernel/memory/pages.cpp kernel/memory/page_access.cpp \
    -o ../lab/owner && ../lab/owner
```

Here’s what we got:

```text
inside: 255
outside: 256
```

Remove just the inner pair of braces, keeping the three lines inside, then recompile and run again. This time we saw 255 on the second line too. Just removing a pair of braces extended the scope of `page` all the way to the end of `main`. Now `page` won’t be destroyed until after we print the second line. Don’t go adding another `release` before `printf`! Put the braces back when you’re done.

The technique we just used is called RAII, short for Resource Acquisition Is Initialization. As soon as we get a page, we use it to initialize a local object. Even if you put a `return` halfway through the braces later, leaving the scope normally will still call the object’s destructor. We particularly like to keep that scope small. By the time the next block of code needs to borrow a page, the previous block has already returned its own.

::: warning Choose who returns the page just once
When you use `page.get()` to get temporary access to the raw pointer, `page` is still responsible for returning the page. If we also give the pointer to another `OwnedPage` or use it to return the page manually, `page` will try to return it again at destruction.

There’s one more name worth a closer look. `page.release()` hands over the raw pointer and leaves the smart pointer empty, but it hasn’t run our deleter. Ask `pool.available()` now and you’ll still get 255. We have to pass the pointer to `pool.release(...)` to actually return the page. <RefLink :id="3" preview="unique_ptr::release hands over the original pointer and leaves the smart pointer empty." />
:::

## Sending failed checks to the serial port

Both `std::puts` and `std::abort` relied on the runtime environment of our Linux program. Back in the kernel we already have what we need: `Print` for reporting errors and `Shutdown` for shutting down. Go back to the console header from Station 1.

```bash
cd ~/cppos-lab/mine
```

Add the check function’s declaration between the existing `Print` and `Shutdown`, leaving the original `[[noreturn]]` on `Shutdown`.

```cpp
void Require(bool condition, const char* message);
```

Save the header and open `kernel/drivers/console.cpp`. Add `Require` before the definition of `void Shutdown()`.

```cpp
void Require(bool condition, const char* message) {
    if (!condition) {
        Print("panic: ");
        Print(message);
        Print("\n");
        Shutdown();
    }
}
```

Remember [the script we used to check shutdown in Station 1](../ch01-boot/05-shutdown.md)? We’ll now report errors with the `panic:` prefix it expects. Even if QEMU exits normally, our boot test will fail if the script finds that prefix in the output.

Don’t mistake `Shutdown()` for a `return`, though. Shutting down won’t make the calling functions return one by one, so local objects that haven’t reached the ends of their scopes won’t get that destructor call. If we put `Shutdown()` inside the braces enclosing `page` above, who would return the page before shutdown? That’s why we’ll leave the braces before checking the page count, and call `Shutdown()` only after the check.

## Bringing the deleter into the kernel

Open `boot/kernel.cpp`. Replace the `#include "kernel/drivers/console.hpp"` at the top with the following, leaving `extern "C" void KernelMain()` and its body below it alone for now. This time we want just the deleter we wrote, not the `Require` from our Linux experiment.

```cpp
#include <memory>

#include "kernel/drivers/console.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"

namespace {
struct ReleasePage {
    void operator()(Page* page) const noexcept {
        Require(Pages::self().release(page), "invalid page release");
    }
};
using OwnedPage = std::unique_ptr<Page, ReleasePage>;
}
```

Wrapping `ReleasePage` in an unnamed `namespace` keeps that name local to `boot/kernel.cpp`. Now try compiling the source files we just edited with [the header directories we found in the first article](./01-headers.md). We’re still just checking syntax, so we won’t use the CMake configuration from Station 1 yet.

```bash
cd ~/cppos-lab/mine
headers=/usr/riscv64-elf/include/c++/16.2.0
clang++ --target=riscv64-unknown-elf -march=rv64imac_zicsr_zifencei -mabi=lp64 \
    -std=c++23 -ffreestanding -fno-exceptions -fno-rtti -I. \
    -isystem "$headers" \
    -isystem "$headers/riscv64-elf/rv64imac/lp64" \
    -fsyntax-only boot/kernel.cpp kernel/drivers/console.cpp
```

If the compiler can’t find `Require`, check whether you defined it in the `.cpp` file but left its declaration out of the header. Once the compiler can read both files, we still have something to try that `unique_ptr` can’t control. Suppose someone saves the address they got from `get()` and reads from it after returning the page. [Next time we’ll have Linux find the very line that reads it](./06-host-tests.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="cppreference" title="std::unique_ptr" url="https://en.cppreference.com/w/cpp/memory/unique_ptr.html" />
  <ReferenceItem :id="2" author="cppreference" title="std::unique_ptr::~unique_ptr" url="https://en.cppreference.com/w/cpp/memory/unique_ptr/~unique_ptr.html" />
  <ReferenceItem :id="3" author="cppreference" title="std::unique_ptr::release" url="https://en.cppreference.com/w/cpp/memory/unique_ptr/release.html" />
</ReferenceCard>
