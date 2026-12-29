---
title: "From a single file to using a library"
description: "Follow greet as we split declarations and definitions across files and pair a library's headers with its binary, then see what happens when we omit a file or mix versions."

chapter: 7
order: 1
tags:
  - host
  - cpp-modern
  - beginner
  - 入门
  - 工程实践
difficulty: beginner
platform: host
cpp_standard: [20]
reading_time_minutes: 14
prerequisites:
  - "vol1 ch00: Your First C++ Program"
related:
  - "From another machine to delivery"
  - "A C++ Project from Code to Delivery"
  - "What is CMake — the two-stage pipeline of a build system generator"
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol7-engineering/chapter00-engineering-intro/01-from-one-file-to-a-project.md
  source_hash: b2b1d8cb6a431ba033f686e323a514f76bcf0f266a36a05348fc3fd3b6081a47
  translated_at: '2026-12-29T06:42:49+00:00'
  engine: anthropic
  token_count: 4513
---

# From a single file to using a library

“All right! CharlieChen114514!” I'm guessing that by this point some of you are getting impatient and are about to throw tamcpp in the bin. “Stop droning on about your boring theory! What I need is to use it to get work done! Do some work with C++! Finish my masterpiece!”

All right, let's do it! One of our goals in this volume is to learn how to put together a reasonably decent C++ project.

> What counts as “reasonably decent”? I don't think there's one right or wrong way to organise a project. If the layout fits the job, I'd call it a decent project. You could put it this way: “Code that solves the problem is decent code.” So why “reasonably”? Because I've still got a long way to go myself. I'm hardly going to claim that what I write is good. (It might not even come close. QAQ)

Up to now, we've usually put all our logic in one `main.cpp`. We'd type `g++ main.cpp` in the terminal and get an `a.out` in the current directory (unless we felt like picking a name with `-o`). Then we'd type `./a.out`, and off it went.

“Good job!” says the online judge, your teacher, or your best friend.

If you use an IDE (I do too!), you probably just click Run. Now let's take the same greeting program, `greet`, through five steps: add more files, use a library, switch machines, bring in more people, and deliver the program to its users. At each step we'll see one more thing we need to get out of someone's head and write down somewhere else.

> The output in this article came from a Linux x86_64 machine (WSL2), with GCC 16.2.1, Clang 23.1.3, and fmt 12.2.0, a library for formatted output. The numbers on your machine may be different from these; that doesn't affect what we're looking at.

## Starting point: one file, one command

We'll start with the accompanying example at `code/examples/vol7/engineering-intro/01-single-file/`. It holds a single `main.cpp`, 11 lines:

```cpp
#include <iostream>
#include <string>

std::string greet(const std::string& name) {
    return "你好，" + name + "！";
}

int main() {
    std::cout << greet("世界") << '\n';
    return 0;
}
```

Go into that directory, type one command, and run it. The compiled file is called `a.out`, and it's 30760 bytes. You can also use `-o` to give it a name:

```terminal
$ g++ main.cpp
$ ./a.out
你好，世界！

$ g++ main.cpp -o hello
$ ./hello
你好，世界！
```

Both commands produce a program the same size, 30760 bytes; the only difference is the name. If you don't give a name, the compiler calls it `a.out`. Give it `-o hello` and it's called `hello`. There's nothing wrong with this, and I'm not going to call it a bad habit that needs fixing. Still, you're the one keeping track of which files to compile and what to call the output. With just one file, you barely notice you're doing it.

## More files, more things to remember

I don't want the `greet` function crammed into the same file as `main`. Let's move it out: declaration in a header, definition in another source file. The `02-many-files/` example directory has three files; `include/greet.h` looks like this:

```cpp
#pragma once

#include <string>

std::string greet(const std::string& name);
```

Next, `greet.cpp`. The function definition has moved here, and we have it include its own header:

```cpp
#include "greet.h"

std::string greet(const std::string& name) {
    return "你好，" + name + "！";
}
```

Finally, `main.cpp`. We point its `#include` at `greet.h`, and it no longer writes its own declaration for `greet`:

```cpp
#include <iostream>

#include "greet.h"

int main() {
    std::cout << greet("世界") << '\n';
    return 0;
}
```

The command has to change with it. Same old approach: hand both `.cpp` files to the compiler, and name the output with `-o`:

```terminal
$ g++ main.cpp greet.cpp -o hello
main.cpp:3:10: fatal error: greet.h: No such file or directory
    3 | #include "greet.h"
      |          ^~~~~~~~~
compilation terminated.
greet.cpp:1:10: fatal error: greet.h: No such file or directory
    1 | #include "greet.h"
      |          ^~~~~~~~~
compilation terminated.
```

An error already! If you're used to an IDE, you might be thinking, “Click here, check that box, and there we go, the header's in.” Let's see what that means when we're putting the build command together ourselves:

1. Both source files report the same problem: they can't find `greet.h` (`No such file or directory`).
2. The compiler doesn't know to search `include/` on its own. We have to tell it to look there.
3. Why? By default, a quoted `#include` searches the directory containing the current file, then a set of system directories. `include/` isn't among them.
4. We need to add `include/` to the search path. That's what `-I` does.

We'll add `-Iinclude` but deliberately give it only `main.cpp`, leaving `greet.cpp` outside:

```terminal
$ g++ -Iinclude main.cpp -o hello
/usr/bin/ld: /tmp/ccCMhnAh.o: in function `main':
main.cpp:(.text+0x4b): undefined reference to `greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)'
collect2: error: ld returned 1 exit status
```

Oh, for crying out loud! What's going on now?

Let's take a breath, have a sip of water, and look at how the two messages start. The first starts with `main.cpp:3:10:` and says `fatal error`. That's the compiler reporting a problem while reading `main.cpp`. The second starts with `/usr/bin/ld`, the linker. The `g++` we type is actually GCC's driver. It runs several programs in sequence, calling the linker via `collect2` once the compiler has finished. That's why linker errors start with `/usr/bin/ld` and end with `collect2`. For convenience, we'll call the steps from source to object file *compilation* and the step from object files to executable *linking*. If the linker is complaining, compilation has already succeeded. It's the link that failed.

It's complaining about an `undefined reference`, meaning it can't find the definition. `main.cpp` has only the call to `greet`, plus one declaration from the header. The body of `greet` is in `greet.cpp`, and `greet.cpp` was never handed to the compiler. The linker takes `main.cpp`'s object file and looks for a definition of `greet`; it's nowhere, so it has to error out. Hand over `greet.cpp` too and it goes through.

> Still a bit fuzzy? You might want to visit the volume on [Compilation and Linking in Depth](/compilation/). Start with the first article, [The Four Stages from .cpp to Executable](/compilation/01-compilation-pipeline).

In the first-program article of volume one, we looked at compilation split into four steps, and we saw the `.o` file in the middle. Of the four steps, the one that produces an object file is assembly; the compiling I'm talking about here lumps together the first three steps, everything up to the object file. Here I'm putting the two stretches most relevant to projects side by side, because a lot of the trouble later comes from the boundary between them. That one `g++` command actually does two kinds of work in a row; `-c` makes it stop after the first:

```terminal
$ g++ -Iinclude -c main.cpp
$ g++ -Iinclude -c greet.cpp
$ ls -l main.o greet.o | awk '{print $5, $9}'
30352 greet.o
22160 main.o
$ g++ main.o greet.o -o hello
$ ./hello
你好，世界！
```

The first two commands compile the files separately: `main.cpp` becomes `main.o` and `greet.cpp` becomes `greet.o`. `ls -l` prints a lot of columns, so we pipe it through `awk '{print $5, $9}'` to keep just the size and filename. Neither source file needs to know about the other during compilation. Now look at the last `g++` command. It has no `-c` and doesn't touch a single `.cpp` file. It just combines the two object files into `hello`. That's linking. So the one line `g++ -Iinclude main.cpp greet.cpp -o hello` compiles two source files into object files, then links once. The more source files we add, the more times that first step runs. The [volume on compilation and linking](/compilation/) explains how the linker recognises names in object files. Here we'll stick to what we can observe.

Now that we've separated the steps, there's a new way to go wrong. Let's try it. I change `"你好，"` in `greet.cpp` to `"您好，"`, just one word on line 4 of the `greet.cpp` example above. Then I link without recompiling `greet.cpp`:

```terminal
$ g++ main.o greet.o -o hello
$ ./hello
你好，世界！
$ g++ -Iinclude -c greet.cpp
$ g++ main.o greet.o -o hello
$ ./hello
您好，世界！
```

The source file clearly changed, but the program still prints `"你好，"`. The reason is in the command: what we handed to the linker is the `greet.o` left over from the previous step, compiled from the old `greet.cpp`, and the source change never went in. Compile `greet.cpp` once more, then link, and the output becomes `"您好，"`. From now on, when you see a change that doesn't take effect, check whether some step used an old object file.

By this point we have more to remember than with one file. Three files, one header directory, which `.o` came from which `.cpp`, which `.o` is stale. All of that is still in our heads, and with a few more files our heads won't be enough.

> For instance, the project I work on has grown to nearly ten million lines of code across tens of thousands of files. If we tried to manage all that by hand, well…

## Using a library: the two halves that have to match

Now that `greet` has its own header and source file, other programs can use it without copying `greet.cpp` into their source tree and compiling it alongside their own code.

You might be wondering what I'm getting at. If you've written much C++, you've probably noticed that we separate declarations from implementations. The header usually holds the declarations, telling other programs what the interface offers. The implementation makes good on those promises.

We can compile `greet` separately and package it up as a library. The `03-using-a-library/` example has three directories: we build the library in `greet/`, use it in `app/`, and try someone else's library in a small program in `fmt_demo/`. You've already seen `greet.h` and `greet.cpp` in `greet/`. The only change is that the `#include` in `greet.cpp` now uses angle brackets instead of quotes. In `greet/`, we compile `greet.cpp` into an object file and use `ar` to package it as `libgreet.a`. As before, the `awk` after `ls -l` keeps just two columns:

```terminal
$ cd greet
$ g++ -Iinclude -c src/greet.cpp -o greet.o
$ ar rcs libgreet.a greet.o
$ ls -l libgreet.a greet.o | awk '{print $5, $9}'
30352 greet.o
34058 libgreet.a
```

Think of the library as two halves. The header, `greet.h`, tells the compiler there's a function called `greet`, what arguments it takes, and what it returns. That's how the compiler can check `greet("世界")` when we compile a program that uses the library. The other half, `libgreet.a`, contains compiled machine code. The linker looks there for the definition of `greet`. The compiler only looks at the header and the linker only looks at the binary, so each half goes to a different tool.

We've built the library. Now let's use it. `app/main.cpp` differs from the previous section's `main.cpp` by one line: `#include "greet.h"` became `#include <greet.h>`. We need to tell `g++` three things. Let's add them one at a time and see which error we get at each step:

```terminal
$ cd ../app
$ g++ main.cpp -o app
main.cpp:3:10: fatal error: greet.h: No such file or directory
    3 | #include <greet.h>
      |          ^~~~~~~~~
compilation terminated.

$ g++ -I../greet/include main.cpp -o app
/usr/bin/ld: /tmp/ccl0TKK4.o: in function `main':
main.cpp:(.text+0x4b): undefined reference to `greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)'
collect2: error: ld returned 1 exit status

$ g++ -I../greet/include main.cpp -lgreet -o app
/usr/bin/ld: cannot find -lgreet: No such file or directory
collect2: error: ld returned 1 exit status

$ g++ -I../greet/include main.cpp -L../greet -lgreet -o app
$ ./app
你好，世界！
```

Let's go through those four runs. `-I` tells the compiler where to find the header. We gave it nothing on the first run and got the same `No such file or directory` as before. We know that's a compiler error. `-l` specifies the library name, not the filename. With `-lgreet` we're asking for a library called `libgreet` (at least, that's how it works with glibc). We leave off the `lib` prefix and the `.a` or `.so` suffix. On the second run we supplied `-I` but no library name. Compilation succeeded, then the linker reported the familiar `undefined reference`. On the third run we added `-lgreet`. Now the linker knew to look for `libgreet`, but not where to find it. That's what `-L` tells it. On the fourth run we supplied all three, and it worked.

Specifying these three things separately gives us another way to get it wrong: the header and the library aren't the same version. Let's create it. I copy `greet/` to `greet-new/`, add a line to its header declaring a two-parameter `greet`, and carry the library `libgreet.a` over as-is without rebuilding it. `greet-new/include/greet.h` becomes:

```cpp
#pragma once

#include <string>

std::string greet(const std::string& name);
std::string greet(const std::string& name, const std::string& mark);
```

Then I write a `main2.cpp` that only changes that call to the two-parameter `greet("世界", "！")`. Compiling is fine, because the header has the declaration. Linking runs into trouble:

```terminal
$ g++ -I../greet-new/include -c main2.cpp -o main2.o
$ g++ main2.o -L../greet-new -lgreet -o app2
/usr/bin/ld: main2.o: in function `main':
main2.cpp:(.text+0x88): undefined reference to `greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&, std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)'
collect2: error: ld returned 1 exit status
```

Compare this `undefined reference` with the one we got when we left out `greet.cpp`. Both messages start with `/usr/bin/ld` and look alike, but the causes are quite different. Last time, the compiler never saw a definition of `greet`. This time it saw one and compiled it, but it compiled the old `greet.cpp`, which has no two-parameter overload.

::: warning Headers and libraries must match
The compiler only reads the header, the linker only reads the binary. With a new header and an old library, compiling passes and only linking reports the `undefined reference`. When using someone else's library, I'd suggest treating the header and the library as one thing, installed and upgraded together, not swapped separately.
:::

With a library we made, both halves are in our hands. What does a real library from someone else look like? There's one installed on this machine, fmt, a library for formatted output, and we'll try it. It's in `fmt_demo/` under the `03-using-a-library/` example. `fmt_demo/main.cpp` has its output line changed to `fmt::format("你好，{}！", name)`, plus two more `#include`s, `fmt/format.h` and `string`; the second is for the `name` variable, and it no longer includes `greet.h`. We give only the source file, no library name. Below is the error text verbatim, three lines, the first two very long, with nothing cut:

```terminal
$ g++ main.cpp -o fmt_demo
/usr/bin/ld: /tmp/ccEz2hD4.o: in function `std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > fmt::v12::format<std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&>(fmt::v12::fstring<std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&>::t, std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)':
main.cpp:(.text._ZN3fmt3v126formatIJRKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEEEES7_NS0_7fstringIJDpT_EE1tEDpOSB_[_ZN3fmt3v126formatIJRKNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEEEES7_NS0_7fstringIJDpT_EE1tEDpOSB_]+0x77): undefined reference to `fmt::v12::vformat[abi:cxx11](fmt::v12::basic_string_view<char>, fmt::v12::basic_format_args<fmt::v12::context>)'
collect2: error: ld returned 1 exit status
```

The error is long, so we'll only read the opening `/usr/bin/ld`, the `undefined reference to` in the middle, and the closing `collect2`. The `fmt::v12::vformat` after `undefined reference to` is a function in fmt. The error never mentions that `fmt/format.h` couldn't be found, which means the header was found and compiling passed; what's missing is the library half. We add `-lfmt`:

```terminal
$ g++ main.cpp -lfmt -o fmt_demo
$ ./fmt_demo
你好，世界！
```

We wrote neither `-I` nor `-L`, because both halves of this library are installed in directories the compiler looks in by default. The headers are in `/usr/include/fmt`, 15 files in all, and the library is in `/usr/lib`:

```terminal
$ ls -l /usr/lib/libfmt.so*
lrwxrwxrwx 1 nobody nobody     12 Jun 18 23:51 /usr/lib/libfmt.so -> libfmt.so.12
lrwxrwxrwx 1 nobody nobody     16 Jun 18 23:51 /usr/lib/libfmt.so.12 -> libfmt.so.12.2.0
-rwxr-xr-x 1 nobody nobody 170024 Jun 18 23:51 /usr/lib/libfmt.so.12.2.0
```

`libfmt.so` is a symbolic link pointing to `libfmt.so.12`, which is also a symbolic link pointing to the real file `libfmt.so.12.2.0`, 170024 bytes. The usernames and group names in the third and fourth columns on your machine may not be `nobody` like here. The value of `FMT_VERSION` in the header is 120200, which is 12.2.0, matching the library filename. This is the version installed here.

When we wrote `fmt_demo`, we never stopped to ask who installed fmt or which version we had. Another machine might have a different version, or none at all. Getting a library onto a machine means keeping track of where it comes from, where it goes, and which version to install. That's the subject of chapter 2, Dependencies and Package Management. Since this is the first time I've mentioned chapter numbers, here's how they work in this volume. We start at 0 with the three introductory articles you're reading now. Chapter 1 covers builds and CMake, chapter 2 covers dependencies and package management, and so on. After the numbered chapters cover the techniques, we'll try them out with real libraries in two hands-on sections on configuration files and logging.

We've taken `greet` through its first two steps: adding files and using a library. In the next article, “From another machine to delivery”, we'll take the remaining three: switching machines, working with more people, and getting the program to its users.

## The accompanying examples

The examples are under `code/examples/vol7/engineering-intro/`. We've used the first three directories here. `01-single-file/` contains only `main.cpp`. `02-many-files/` has `main.cpp`, `greet.cpp`, and `include/greet.h`. There are three parts to `03-using-a-library/`: `greet/` contains `include/greet.h` and `src/greet.cpp`, `app/` contains the `main.cpp` that uses our library, and `fmt_demo/` contains the `main.cpp` that uses fmt. We'll use the last three directories in the next article. You'll find build instructions for each directory in `code/examples/vol7/engineering-intro/README.md`. Run the commands in this article from the corresponding directories and you should see the same results. The temporary filenames in error messages change on every run, so yours will differ from mine. Please don't commit the generated `.o` files, `.a` files, or executables.

## References

- [GCC CPP manual, Search Path][cpp-search-path], where a quoted `#include` looks by default.
- [GNU ld manual, Options][ld-options], what follows `-l` is a name.

[cpp-search-path]: https://gcc.gnu.org/onlinedocs/cpp/Search-Path.html
[ld-options]: https://sourceware.org/binutils/docs/ld/Options.html
