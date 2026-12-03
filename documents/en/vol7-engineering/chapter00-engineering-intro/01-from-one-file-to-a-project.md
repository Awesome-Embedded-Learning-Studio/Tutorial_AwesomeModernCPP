---
title: "From one file to a project"
description: "Follow the same greeting program greet through five steps and see what a C++ project has to remember besides source code: builds, dependencies, platforms, collaboration, delivery"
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
reading_time_minutes: 30
prerequisites:
  - "vol1 ch00: Your First C++ Program"
related:
  - "A C++ Project from Code to Delivery"
  - "What is CMake — the two-stage pipeline of a build system generator"
translation:
  source: documents/vol7-engineering/chapter00-engineering-intro/01-from-one-file-to-a-project.md
  source_hash: 2547845c414ae24e9dad72eccedb36b123a96a948377ae6acfc9f0e934bb7df0
  translated_at: '2026-12-03T16:12:43+00:00'
  engine: deepseek-flash
  token_count: 10559
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# From one file to a project

“All right! CharlieChen114514!” I'm guessing that by this point some of you are getting impatient and are about to throw tamcpp in the bin. “Stop droning on about your boring theory! What I need is to use it to get work done! Do some work with C++! Finish my masterpiece!”

Fine, then, you'll have it! One of this volume's journeys is learning how to write a reasonably decent C++ project!

> Hm? What counts as reasonably decent? The answer, I think, is that a project has no right or wrong, only fit. I like to call a project organization that fits its scenario a decent project. You can read it as “project code that solves the problem is decent code”. So why add “reasonably”? Because I think this road is long and I'm still climbing it myself, so naturally I don't dare claim that what I write is good (it may not even deserve the word good, QAQ).

In the old days, one `main.cpp` usually handled all our logic for us. We typed `g++ main.cpp` in the terminal, an `a.out` appeared in the directory (oh, maybe you have opinions and want to point `-o` at an output file), and then we typed `./a.out` and the program ran.

Good job! Your judge program, or your teacher, or your best friend let out a sigh of admiration like this.

Well. For IDE people (I mean friends who develop projects in an IDE, it's fine, me too, haha!), it's usually just clicking a Run button. What I want to do is take the same greeting program `greet` forward five steps: more files, using a library, a different computer, more people, handing it to users. At each step we'll see one more thing that has to move out of someone's head and be written down somewhere else.

> The output in this article came from a Linux x86_64 machine (WSL2), with GCC 16.2.1, Clang 23.1.3, Make 4.4.1, and fmt 12.2.0, a library for formatted output. The numbers on your machine may be different from these; that doesn't affect what we're looking at.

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

Both commands produce a program the same size, 30760 bytes; the only difference is the name. If you don't give a name, the compiler calls it `a.out`. Give it `-o hello` and it's called `hello`. There's nothing wrong with this, and I'm not going to call it a bad habit that needs fixing. Still, two things are now on your own memory: which files to compile, and what the product is called. With only one file, both of those are too small to bother remembering.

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

Both errors say the same thing: neither file can find `greet.h`. The reason is direct. `greet.h` lives in the `include/` directory, while a quoted `#include` by default looks in the directory of the current file, and if it doesn't find it there, in a set of system directories. `include/` is not among them. You have to tell it to look in `include/`, and that's what the `-I` option does.

We'll add `-Iinclude` but deliberately give it only `main.cpp`, leaving `greet.cpp` outside:

```terminal
$ g++ -Iinclude main.cpp -o hello
/usr/bin/ld: /tmp/ccCMhnAh.o: in function `main':
main.cpp:(.text+0x4b): undefined reference to `greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)'
collect2: error: ld returned 1 exit status
```

The second error doesn't look like the first, so let's get clear on how each one opens. The first starts with `main.cpp:3:10:` and says `fatal error`: that's the compiler reporting while it reads `main.cpp`. The second starts with `/usr/bin/ld`, which is the linker. What you type as `g++` is actually GCC's driver program; it calls the programs that do the real work in sequence. The compiler compiles, and then through `collect2` it calls the linker. So errors from the linking step start with `/usr/bin/ld` and end with `collect2`. For convenience in this article, I'll call the stretch from source to object file compiling, and the stretch from object file to executable linking. When the linker starts talking, it means the compiling part is done and the linking part got stuck.

It's complaining about an `undefined reference`, meaning it can't find the definition. `main.cpp` has only the call to `greet`, plus one declaration from the header. The body of `greet` is in `greet.cpp`, and `greet.cpp` was never handed to the compiler. The linker takes `main.cpp`'s object file and looks for a definition of `greet`; it's nowhere, so it has to error out. Hand over `greet.cpp` too and it goes through.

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

The first two commands compile separately. `main.cpp` becomes `main.o`, 22160 bytes; `greet.cpp` becomes `greet.o`, 30352 bytes. `ls -l` prints a lot of columns, and the `awk '{print $5, $9}'` appended to the command is there to keep just the size and the filename. While compiling, the two files know nothing about each other, and we can see that with `nm` looking at the symbols in `main.o`:

```terminal
$ g++ -Iinclude -c main.cpp -o main.o && nm -C main.o | grep greet
                 U greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)
```

`greet` has a `U` in front of it, meaning that symbol isn't defined in `main.o`. Let's look at the last command on its own: it has no `-c`, touches no `.cpp`, and only stitches the two object files into `hello`. That's the linking. So one line of `g++ -Iinclude main.cpp greet.cpp -o hello` is, underneath, two trips from source to object file and one linking at the end. The more files there are, the more times the first stretch runs.

Separating them brings a new trouble, and we'll create it right here. I change the `"你好，"` in `greet.cpp` to `"您好，"` — just one word in line 4 of the `greet.cpp` block above. Then I link without recompiling `greet.cpp`:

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

## Using a library, and a library is two separate halves

`greet` now has its own header and source file, so another program that wants to use it doesn't have to copy `greet.cpp` over and compile it alongside. We can compile `greet` on its own, pack it up, and that package is a library. The `03-using-a-library/` example directory has three spots: `greet/` is the library-making side, `app/` is the library-using side, and `fmt_demo/` holds a small program that uses someone else's library. You've already seen `greet.h` and `greet.cpp` in `greet/`; nothing has changed in them, except that the `#include` in `greet.cpp` went from quotes to angle brackets. In `greet/` we compile `greet.cpp` into an object file, then pack it up with `ar` under the name `libgreet.a`; the `awk` after `ls -l` still keeps only two columns. Then we look inside the package with `nm`:

```terminal
$ cd greet
$ g++ -Iinclude -c src/greet.cpp -o greet.o
$ ar rcs libgreet.a greet.o
$ ls -l libgreet.a greet.o | awk '{print $5, $9}'
30352 greet.o
34058 libgreet.a
$ file libgreet.a
libgreet.a: current ar archive
$ nm -C libgreet.a | grep greet
greet.o:
0000000000000000 T greet(std::__cxx11::basic_string<char, std::char_traits<char>, std::allocator<char> > const&)
```

`file` tells you it's an `ar` archive. `nm` lists the symbols in the object file; the letter in front of a symbol is its type, `U` means the symbol isn't defined in that file, `T` means it's defined in the code section, and `-C` turns the names the C++ compiler mangled back into something people can read. You can see that `libgreet.a` contains `greet.o`, and `greet.o` has a `greet` function with a `T` in front. Let's look at the library as two halves. One half is the header `greet.h`, which tells the compiler there's a function called `greet`, what it takes, what it returns. With it, the line `greet("世界")` passes the check when compiling a program that uses the library. The other half is `libgreet.a`, which holds compiled machine code; the linker needs it to match up that `U` in `main.o`. The compiler only reads the header, the linker only reads the binary, and the two halves go to two different tools.

The library-making side is done, so let's switch to the library-using side. `app/main.cpp` differs from the previous section's `main.cpp` by one line: `#include "greet.h"` became `#include <greet.h>`. Someone using the library has three things to tell `g++`; we'll add them one at a time and see what each error looks like before the next one goes in:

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

Four runs, and I'll go through them one by one. Where the header is, that's `-I`. The first run gave nothing, so we got the same `No such file or directory` as the previous section, and we know it's from the compiling stretch. The library name is `-l`; what follows `-l` is a name, not a filename. We write `-lgreet`, meaning look for a library called `libgreet`; you don't write the `lib` prefix or the `.a`/`.so` suffix. The second run gave `-I` but no library name; compiling passed and linking reported the familiar `undefined reference`. The third run gave `-lgreet`; the linker now knows to look for `libgreet`, but not where. Where the library is, that's `-L`. The fourth run gives all three and it goes through.

Three things each own a stretch, and that brings a new way to get it wrong: the header and the library aren't the same version. Let's create it. I copy `greet/` to `greet-new/`, add a line to its header declaring a two-parameter `greet`, and carry the library `libgreet.a` over as-is without rebuilding it. `greet-new/include/greet.h` becomes:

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

Let's put this `undefined reference` next to the one from the previous section where `greet.cpp` was missing. They look the same, both start with `/usr/bin/ld`, but the cause is completely different. Last time the compiler had never seen a definition of `greet`. This time the definition was seen and compiled, it's just that what got compiled was the old `greet.cpp`, which has no two-parameter version. I use `nm` to look at the library in `greet-new/`, and what it lists is still only the `greet` that takes one parameter.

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

Who installed this fmt, and which version they installed, is something we never thought about while writing `fmt_demo`. On another machine it may not be installed at all, or a different version may be. Installing a library onto a machine, where it comes from, where it goes, what version it is, is itself a thing that has to be managed. It belongs to chapter 2, dependencies and package management. This is the first time chapter numbers come up in this article, so let me spell it out: this volume's chapters count from 0, and chapter 0 is the two introductory articles you're reading. From there, chapter 1 covers builds and CMake, chapter 2 covers dependencies and package management, and so on. The chapters after the introduction cover methods, and once the methods are done, the practical topics put a real library to use; the articles on configuration files and logs live there, without a chapter number.

## A different computer exposes the assumptions in the command

Let's make `greet.cpp` slightly more complex. If a name ends with a period, I treat it as an abbreviation and don't add an exclamation mark at the end. In the `04-another-machine/` example, `greet.cpp` looks like this, `main.cpp` prints one more line, `greet("Dr.")`, and `greet.h` is unchanged:

```cpp
#include "greet.h"

std::string greet(const std::string& name) {
    const std::string hello = "你好，";
    // 名字以句点结尾的当作缩写，句尾不加感叹号。ends_with 是 C++20 才有的。
    if (name.ends_with('.')) {
        return hello + name;
    }
    return hello + name + "！";
}
```

On the same machine, we try both compilers, changing only the first word of the command:

```terminal
$ g++ main.cpp greet.cpp -Iinclude -o hello_gcc
$ ./hello_gcc
你好，世界！
你好，Dr.
$ clang++ main.cpp greet.cpp -Iinclude -o hello_clang
greet.cpp:6:14: error: no member named 'ends_with' in 'std::basic_string<char>'
    6 |     if (name.ends_with('.')) {
      |         ~~~~ ^
1 error generated.
```

Same command, `g++` passes, `clang++` says `std::string` has no member named `ends_with`. Look back at the comment in `greet.cpp`: it actually says `ends_with` is C++20 only. The difference between the two compilers is in their default standard. GCC 16's release notes include a line saying it changed the default language version for C++ compilation from `-std=gnu++17` to `-std=gnu++20`. Clang 23 still defaults to C++17.

You can see both defaults on your machine without looking up any documentation. `__cplusplus` is a macro built into the compiler, and its value marks which C++ standard you're currently compiling under. Have the compiler list all its built-in macros and there they are: `202002L` is C++20, `201703L` is C++17:

```terminal
$ echo | g++ -x c++ -dM -E - | grep -F '__cplusplus '
#define __cplusplus 202002L
$ echo | clang++ -x c++ -dM -E - | grep -F '__cplusplus '
#define __cplusplus 201703L
```

Not one character of the source changed; only the compiler changed, and the result is different. This time we changed it on the same machine. On another machine, it could be a different compiler, or a different version of it. Give Clang `-std=c++20` and it passes too, with output the same as `g++`'s:

```terminal
$ clang++ -std=c++20 main.cpp greet.cpp -Iinclude -o hello_clang
$ ./hello_clang
你好，世界！
你好，Dr.
```

So which C++ standard we use has to be written in the command; we can't count on the compiler's default.

Warning options also travel with the person. I casually wrote a two-line `warn.cpp` where the second parameter of the `scale` function goes unused; the file is just these two lines, `int scale(int value, int factor) { return value * 2; }` and `int main() { return scale(1, 2); }`:

```terminal
$ g++ -c warn.cpp -o warn.o
$ g++ -Wall -Wextra -c warn.cpp -o warn.o
warn.cpp: In function ‘int scale(int, int)’:
warn.cpp:1:26: warning: unused parameter ‘factor’ [-Wunused-parameter]
    1 | int scale(int value, int factor) { return value * 2; }
      |                      ~~~~^~~~~~
```

The first command says nothing. The second adds `-Wall -Wextra`, and only then does the compiler mention that the parameter `factor` is unused. The unused-parameter warning isn't on by default; it comes with `-Wall -Wextra`, which are switches for a batch of warning options. The compiler does report other things by default, for example a function that should return a value but doesn't. I tried a two-line `w1.cpp`, and it reports without any options:

```terminal
$ printf '%s\n' 'int f() {}' 'int main() { return f(); }' > w1.cpp && g++ -c w1.cpp -o w1.o
w1.cpp: In function ‘int f()’:
w1.cpp:1:10: warning: no return statement in function returning non-void [-Wreturn-type]
    1 | int f() {}
      |          ^
```

Which warnings are on is decided by the person typing the command, so when two people work together, the ones you turn on and the ones your colleague turns on may differ.

Paths travel with the person too. I write the header directory as an absolute path on my machine, print the command as-is, and then compile following it:

```terminal
$ echo g++ -I$PWD/include main.cpp greet.cpp -o hello
g++ -I/tmp/intro.Zldbpz/src/04-another-machine/include main.cpp greet.cpp -o hello
$ g++ -I$PWD/include main.cpp greet.cpp -o hello_abs && ./hello_abs && rm -f hello_abs
你好，世界！
你好，Dr.
```

Copy that to your computer and `/tmp/intro.Zldbpz` doesn't exist, so it won't run. Which files to compile, which standard, whether warnings are on, where the headers are: all four things are now packed into one command, remembered by a person and typed by a person. Let's write them into a file:

```make
CXX      := g++
CXXFLAGS := -std=c++20 -Wall -Wextra -Iinclude

hello: main.cpp greet.cpp include/greet.h
	$(CXX) $(CXXFLAGS) main.cpp greet.cpp -o $@

.PHONY: clean
clean:
	rm -f hello
```

This file is called `Makefile` and it's for Make to read. Make was written by Stuart Feldman at Bell Labs; an early version existed in April 1976, and he published a paper in 1979 whose title translates to “Make: A Program for Maintaining Computer Programs”. I'm only pasting this file here, not explaining its syntax; all you need to see is that the compile command lives in the file as-is. Go into this directory, type `make`, type it again, then I change a few characters in that comment in `greet.cpp` and type it a third time:

```terminal
$ make
g++ -std=c++20 -Wall -Wextra -Iinclude main.cpp greet.cpp -o hello
$ ./hello
你好，世界！
你好，Dr.
$ make
make: 'hello' is up to date.
$ make
g++ -std=c++20 -Wall -Wextra -Iinclude main.cpp greet.cpp -o hello
```

Each of the three outputs means something different. No matter who builds, the command is in the file, not in anyone's head. When a file changes, it knows: after `hello` in the `Makefile` are the three files it depends on, and `greet.cpp` is one of them. Make sees that this file is newer than `hello`, so it runs the build again. The trouble from earlier, where a changed `greet.cpp` didn't get recompiled, is something Make remembers for us here.

The `Makefile` carries its own assumptions too; let's start from the first line. It hardcodes `g++`, so on a machine with only `clang++` installed, that line has to change. The warning options, the C++ standard, the paths, all live in this file as well, and any change of environment means editing it. There are dedicated tools for describing a project across platforms like this. CMake was made in 2000 by Kitware for the ITK project at the US National Library of Medicine, out of a need for a cross-platform build environment. What it is and why it appeared is covered in more detail in the first article of chapter 1, builds and CMake: [What is CMake][what-is-cmake]. That chapter is currently titled CMake fundamentals in the site's table of contents; it's the same chapter. How to use it also belongs there.

## More than one person, and both format and behavior need an owner

The program can now be built repeatedly on one machine; let's add one more person. The other person is editing these files too, and new trouble arrives one after another. The first is formatting. The `05-more-people/` example adds a `test_greet.cpp`, a 14-line check program that calls `greet` once and sees whether the result is right. I did one thing with it: ran clang-format over it in three different styles, one following this repository's `.clang-format` file, one the Google style, one the GNU style, and saved the three results as `f_file.cpp`, `f_google.cpp`, and `f_gnu.cpp`:

```terminal
$ clang-format --style=file:/home/charliechen/Tutorial_AwesomeModernCPP/.clang-format test_greet.cpp > f_file.cpp
$ clang-format --style=Google test_greet.cpp > f_google.cpp
$ clang-format --style=GNU test_greet.cpp > f_gnu.cpp
```

The path to `.clang-format` in the first command is from my machine; swap in the location of the file in your own repository. Then compare the `f_file.cpp` produced by this repository's format against the other two, and against the original file, counting how many lines differ:

```terminal
$ diff f_file.cpp test_greet.cpp | grep -c '^[<>]'
0
$ diff f_file.cpp f_google.cpp | grep -c '^[<>]'
17
$ diff f_file.cpp f_gnu.cpp | grep -c '^[<>]'
20
```

Against this repository's format, 0 lines differ, so the file was already formatted the way the repository wants. Against Google's format, 17 lines. Against GNU's format, 20 lines. The file is only 14 lines, yet the count goes past 14, because diff counts the differing lines on both sides: for the same change, one line on the left and one on the right. GNU style splits `int main() {` into three lines, which is exactly that kind of difference. Put the three formatted files side by side and nobody has changed the program's logic; formatting alone makes the same file look like three files. Each of the three formats does its own thing.

When formats aren't unified, looking at the difference between two versions before and after a change is painful. The tool that records versions is Git, and here I'll only use it to compare before and after. Change just the `greet: ok` output in `test_greet.cpp` to `ok: greet`; the statistics Git gives are the first line of the block. Restore the file, reformat it in the Google style, make the same change, and the statistics are the second line:

```text
 1 file changed, 1 insertion(+), 1 deletion(-)
 1 file changed, 9 insertions(+), 8 deletions(-)
```

The first line is one line added and one removed, and we spot the real change at a glance. The second is 9 added, 8 removed; the change is still that one line, and the extra 15 lines of difference are all formatting. A reviewer has to find that one real change among 17 lines of difference, and the longer the file, the harder it gets.

If an interface changes and another spot doesn't keep up, the compiler can catch it. We add a parameter `mark` to `greet` in the header, leave `greet.cpp` and `main.cpp` untouched, and compile only `main.cpp`:

```terminal
$ g++ -std=c++20 -Iinclude -c main.cpp -o main.o
main.cpp: In function ‘int main()’:
main.cpp:6:23: error: too few arguments to function ‘std::string greet(const std::string&, const std::string&)’
    6 |     std::cout << greet("世界") << '\n';
      |                  ~~~~~^~~~~~~~
In file included from main.cpp:3:
include/greet.h:5:13: note: declared here
    5 | std::string greet(const std::string& name, const std::string& mark);
      |             ^~~~~
```

The compiler tells us that line 6 of `main.cpp` calls `greet` with one argument too few, and it points out the new declaration on line 5 of `greet.h`. A change like that can't get past compilation, as long as everyone compiles before committing.

If behavior changes and another spot doesn't keep up, the compiler can't catch it. We change the `"你好，"` in `greet.cpp` to `"你好 "` — the full-width comma becomes a space. The header doesn't move, the interface doesn't change, and compilation knows nothing:

```terminal
$ g++ -std=c++20 -Wall -Wextra -Iinclude main.cpp greet.cpp -o hello
$ ./hello
你好 世界！
```

Not even one warning, with `-Wall -Wextra` fully on. The program's behavior changed, and we have to find out by some other means. The means is a check program, the same `test_greet.cpp` we just formatted. Let's read it line by line:

```cpp
#include <iostream>

#include "greet.h"

int main() {
    const std::string want = "你好，世界！";
    const std::string got = greet("世界");
    if (got != want) {
        std::cerr << "greet(\"世界\") 得到 \"" << got << "\"，期望 \"" << want << "\"\n";
        return 1;
    }
    std::cout << "greet: ok\n";
    return 0;
}
```

What it does is plain, so let's walk through it. Call `greet("世界")` once, compare the result `got` against the expected `want`; if they differ, print both values and exit with 1. If they match, print one line `greet: ok` and exit with 0. Compile it together with `greet.cpp`, run it against the broken version, then restore `greet.cpp`, recompile, and run again:

```terminal
$ g++ -std=c++20 -Wall -Wextra -Iinclude test_greet.cpp greet.cpp -o test_greet
$ ./test_greet
greet("世界") 得到 "你好 世界！"，期望 "你好，世界！"

$ g++ -std=c++20 -Wall -Wextra -Iinclude test_greet.cpp greet.cpp -o test_greet
$ ./test_greet
greet: ok
```

When it's broken, both the expected and actual values are right there, and the exit code is 1. After restoring, it's one line `greet: ok` and exit code 0. The compiler manages whether the interface is right; the check program manages whether the behavior is right, and we've now seen both kinds of checking. This check program is handwritten, and one program checks one call to one function. How to turn that into a suite belongs to chapter 4, testing. Formatting works the same way: everyone formatting to their own taste is worse than handing it to one tool to format uniformly, and that belongs to chapter 5, code quality. One more thing, and I'll say only one sentence. When several people edit the same source, there has to be one place holding the same copy; everyone uses Git, and the built `.o` files and executables don't go into the version repository.

## Handing it to users means handing over a set of files

The last step: the program has to leave our computer. The `06-delivery/` example holds the three source files restored to their original form, 18 lines in all, 13 without blank lines. We build a `hello` and get ready to copy it to the user. Before copying, let's see what it's carrying; `ldd` lists the shared libraries this executable loads at runtime:

```terminal
$ g++ -std=c++20 -Wall -Wextra -Iinclude main.cpp greet.cpp -o hello
$ ./hello
你好，世界！
$ ldd hello
	linux-vdso.so.1 (0x00007bd87e6da000)
	libstdc++.so.6 => /usr/lib/libstdc++.so.6 (0x00007bd87e200000)
	libm.so.6 => /usr/lib/libm.so.6 (0x00007bd87e577000)
	libgcc_s.so.1 => /usr/lib/libgcc_s.so.1 (0x00007bd87e54a000)
	libc.so.6 => /usr/lib/libc.so.6 (0x00007bd87de00000)
	/lib64/ld-linux-x86-64.so.2 => /usr/lib64/ld-linux-x86-64.so.2 (0x00007bd87e6dc000)
```

`hello` is 18 lines of code we wrote ourselves, and at runtime it goes looking for four libraries: `libstdc++`, `libm`, `libgcc_s`, `libc` (in order, the C++ standard library, the math library, GCC's runtime library, the C standard library). Those libraries aren't on it; they're on the machine it expects to run on. We use `readelf` to look at the list it records for itself:

```terminal
$ readelf -d hello | grep NEEDED
 0x0000000000000001 (NEEDED)             Shared library: [libstdc++.so.6]
 0x0000000000000001 (NEEDED)             Shared library: [libm.so.6]
 0x0000000000000001 (NEEDED)             Shared library: [libgcc_s.so.1]
 0x0000000000000001 (NEEDED)             Shared library: [libc.so.6]
```

`NEEDED` means “I need it”. Four lines, four libraries. By the time linking finishes, the list is already inside `hello`, and when the program starts, the loader follows it to find the libraries. What happens if one is missing? Let's try with a library we made ourselves, so the missing file is ours and easy to find. `-shared` has `g++` build `greet.cpp` into a shared library `libgreet.so`, which is not the same kind of thing as the `libgreet.a` packed with `ar`. `-fPIC` has the compiler generate position-independent code, suitable for putting into a shared library; here just type it as shown. Then we build a program that links `libgreet.so`, called `app_dyn`, copy it alone into an empty directory without the library, and run it again:

```terminal
$ g++ -std=c++20 -Iinclude -fPIC -shared greet.cpp -o libgreet.so
$ g++ -std=c++20 -Iinclude main.cpp -L. -lgreet -o app_dyn
$ LD_LIBRARY_PATH=. ./app_dyn
你好，世界！

$ ./app_dyn
./app_dyn: error while loading shared libraries: libgreet.so: cannot open shared object file: No such file or directory

$ LD_LIBRARY_PATH=. ./app_dyn
你好，世界！
```

The first time, with the library beside it, it runs. We use `readelf` to look at `app_dyn`'s list, and it has one more line at the top than `hello`: `libgreet.so`:

```terminal
$ readelf -d app_dyn | grep NEEDED
 0x0000000000000001 (NEEDED)             Shared library: [libgreet.so]
 0x0000000000000001 (NEEDED)             Shared library: [libstdc++.so.6]
 0x0000000000000001 (NEEDED)             Shared library: [libm.so.6]
 0x0000000000000001 (NEEDED)             Shared library: [libgcc_s.so.1]
 0x0000000000000001 (NEEDED)             Shared library: [libc.so.6]
```

`LD_LIBRARY_PATH=.` tells the loader to look for libraries in the current directory too; it's only good for experiments. The second time only the main program was copied. The program itself is right there, not one byte short, and the reason it won't start is that the first item on the list can't be found. The exit code is 127, and not one line of the program's own code ran. I tried this separately with a `probe` that writes a line to standard error on the first line of `main`, and when only the main program was copied without the library, that line never appeared. The third time `libgreet.so` was copied over too, and `app_dyn` runs again.

The other path is stuffing the runtime libraries into the executable. Let's try two levels, one with only the C++ runtime stuffed in, one with everything:

```terminal
$ g++ -std=c++20 -Iinclude -static-libstdc++ -static-libgcc main.cpp greet.cpp -o hello_semi
$ readelf -d hello_semi | grep NEEDED
 0x0000000000000001 (NEEDED)             Shared library: [libm.so.6]
 0x0000000000000001 (NEEDED)             Shared library: [libc.so.6]
 0x0000000000000001 (NEEDED)             Shared library: [ld-linux-x86-64.so.2]
$ g++ -std=c++20 -Iinclude -static main.cpp greet.cpp -o hello_static
$ readelf -d hello_static | grep -c NEEDED
0
$ ldd hello_static
	not a dynamic executable
$ ./hello_static
你好，世界！
```

`hello_semi`, with only the C++ runtime stuffed in, goes from four items to three, leaving `libm`, `libc`, and the loader itself; `libstdc++` and `libgcc_s` are gone, which are exactly the two libraries we stuffed in. `hello_static`, with everything stuffed in, has an empty list, `ldd` says it's not a dynamic executable, and it still runs. The size of the three artifacts, with `awk` again keeping only two columns:

```terminal
$ ls -l hello hello_semi hello_static | awk '{print $5, $9}'
30792 hello
1560272 hello_semi
2524984 hello_static
$ strip hello_static -o hello_static_stripped && ls -l hello_static_stripped | awk '{print $5, $9}'
2042592 hello_static_stripped
```

`hello` is 30792 bytes, `hello_semi` is 1560272 bytes, fifty times bigger. `hello_static` is 2524984 bytes, and after `strip` removes the symbol information, 2042592 bytes. The semi-static `hello_semi` no longer depends on whether the other machine has `libstdc++` and `libgcc_s`; what you pay for stuffing them in is size. Which to choose is not something I'll get into here; I'll just put the numbers out.

If we don't stuff them in, we have to face versions. The list on `hello` says `libstdc++.so.6`, with no version number, but the program internally records which versions of that library it uses. Use `objdump` to see which versions are recorded in `hello`'s symbol table, then use `strings` to list the version numbers from this machine's `libstdc++.so.6` and take the highest one:

```terminal
$ objdump -T hello | grep -o 'GLIBCXX_[0-9.]*' | sort -u
GLIBCXX_3.4
GLIBCXX_3.4.21
GLIBCXX_3.4.32
$ strings /usr/lib/libstdc++.so.6 | grep -o '^GLIBCXX_3\.4\.[0-9]*' | sort -V | tail -1
GLIBCXX_3.4.36
```

A name like `GLIBCXX_3.4.32` is a symbol version. The functions in the library carry version tags, and the program records which ones it uses in its own symbol table. `hello` uses three `libstdc++` symbol versions, the highest being 3.4.32. This machine's `/usr/lib/libstdc++.so.6` provides up to 3.4.36, higher than what the program asks for, so it runs. Move to an older machine, and if its `libstdc++` only provides up to 3.4.30, the loader compares and finds it can't supply the version the program wants, so it refuses to load the program. I didn't reproduce the loader's refusal error on this machine, so I won't paste its text.

::: warning Compile on a new system, run on an old one
Within the same series, `libstdc++` keeps the old symbols in the new library, so a program linked against the old library still runs on the new one; the reverse doesn't hold. A program built on a new system may not start on an old one. The `hello` in this article asks for `GLIBCXX_3.4.32`, so the other side's `libstdc++` has to provide at least that version.
:::

Let's gather up what gets handed to the user. What gets handed to the user is these things: `hello`, plus every library on the list, plus the version requirements of those libraries, plus the process of re-verifying all of that after every change. This belongs to chapter 6, continuous integration and release.

## So what is a project

From the previous six sections, I'll sum it up into one statement. A project, besides source code, has a description of the build, meaning which files get compiled, which standard is used, how warnings are turned on. It has dependencies, and each dependency's header and binary have to match. It has checks, with format handed to a tool to unify and behavior handed to a check program to verify. It also has a delivery process: which files go out together, and who verifies them before they go out. All of this has to be written down, not left in someone's head.

There's one more thing that appeared step by step as we walked the five steps. By the time we reached more than one person, how format is laid out and how checks are written stopped being a matter between one person and the files; everyone has to agree on one way of doing it, anyone who joins follows that way, and it has to be repeatable across many machines and a long stretch of time. I call such an agreement a convention. Miss any one of these, and the program still runs on the computer of the person who wrote it, but maybe not for someone else or on another machine.

How much of a real repository is source code? I counted one we've already used, the fmt repository. On November 27, 2026, its default branch had 148 files in all, 3257782 bytes, with file sizes counted by the size of the blob in git; a blob is the object git uses to store file contents. The ones that are really C++ source are the two directories `include/` and `src/`, 20 files together, 710197 bytes, about twenty-two percent. `test/` alone is 69 files, 1981278 bytes, about sixty-one percent. The remaining ten-odd percent is in `doc/`, `support/`, `.github/`, and the root directory.

The root directory has 9 files, which we'll split into two piles by who reads them. The 5 for tools, and I'll go through what each one manages. `.clang-format` is the config file for clang-format, which formats code according to it. `.clang-tidy` is the config file for clang-tidy, which reads code looking for style problems and suspicious constructs. `.cmake-format` is the config file for cmake-format, which lays out the formatting of CMake input files. `.gitignore` tells Git which files are intentionally untracked. `CMakeLists.txt` is CMake's input file, and the project's build description is written in it.

The 4 for people, and you'll see a similar set in any open-source repository you open. `README.md` is the project description, where visitors start. `LICENSE` is the project's open-source license. `CONTRIBUTING.md` tells people who want to contribute how to contribute. `ChangeLog.md` is the change log. Not one of these 9 files is C++ source.

The term “software engineering” has a history. The term appeared sporadically by the mid-1960s. In October 1968, the NATO Science Committee held a conference in Garmisch, West Germany, and the conference itself was called software engineering, after which the term became widespread. The report was edited by two people, Peter Naur and Brian Randell. Who first proposed the term is disputed, so I won't go into it here. As I see it, this history lines up with our five steps: once a program grows past the point where one person can remember everything, it needs a whole set of methods to manage.

Earlier I said that missing any one of these means it may not run for someone else on another machine. For “still runs on another machine” there's a higher requirement called reproducible builds. The definition given by reproducible-builds.org is this: given the same source code, build environment, and build instructions, any party can rebuild a bit-for-bit identical copy of all specified artifacts. The `Makefile` we saw earlier achieves this much: no matter who builds, the same command runs. Getting to bit-for-bit identical files on any machine still falls short by the build environment layer.

## Trouble doesn't go away, it only gets managed

Let's arrange the trouble that each of the five steps brings into a table, with the chapter in this volume that manages it on the right.

| The trouble that shows up                                              | Which chapter manages it                  |
| -------------------------------------------------- | ---------------------------- |
| More files: someone has to remember which to compile, what the product is, which one is stale | Chapter 1, builds and CMake        |
| Using a library: headers and binary must match, and where the library comes from and what version it is | Chapter 2, dependencies and package management        |
| A different machine: the C++ standard, warning options, and paths all travel with the person | Chapter 1, builds and CMake        |
| One more person: format has to be unified, behavior needs a check | Chapter 4, testing; chapter 5, code quality |
| Handing it to users: a set of files and their versions have to be verified together | Chapter 6, continuous integration and release      |

Look at every row in the table: each one takes something that used to be remembered by a person and hands it to a tool or a process to manage. The road ahead is chapter 1 builds and CMake, chapter 2 dependencies and package management, chapter 3 debugging, chapter 4 testing, chapter 5 code quality, chapter 6 continuous integration and release; once the methods are done, the practical topics put a real library to use. [A C++ Project from Code to Delivery][to-delivery] unfolds that right-hand column, laying out a line from build to release.

## The accompanying examples

The accompanying examples are under `code/examples/vol7/engineering-intro/`; let's go through the directories. Each directory is what `greet` looks like at one step. `01-single-file/` has only `main.cpp`. `02-many-files/` has `main.cpp`, `greet.cpp`, and `include/greet.h`. `03-using-a-library/` has three spots: `greet/` holds `include/greet.h` and `src/greet.cpp`, `app/` holds the library-using `main.cpp`, and `fmt_demo/` holds the `main.cpp` that uses fmt. `04-another-machine/` has three source files and a `Makefile`. `05-more-people/` adds a `test_greet.cpp`. `06-delivery/` has three source files. How to build each directory is written in `code/examples/vol7/engineering-intro/README.md`. Go into the matching directory, type the commands from this article, and you'll see the same phenomena. Temporary filenames in error messages, addresses listed by `ldd`, differ from run to run and will differ from yours. A few steps I didn't list commands for: the Git comparisons, and the step where `greet.cpp` gets broken. Please don't commit the built `.o`, `.a`, `.so`, or executables.

## References

- [GCC 16 release notes][gcc16-changes], the C++ section has the original sentence about the default standard changing to `-std=gnu++20`.
- [GCC CPP manual, Search Path][cpp-search-path], where a quoted `#include` looks by default.
- [GCC manual, Warning Options][gcc-warnings], `-Wall -Wextra` are switches for a batch of warning options.
- [GCC manual, Code Gen Options][gcc-codegen], the entry for `-fPIC`.
- [GNU ld manual, Options][ld-options], what follows `-l` is a name.
- [GNU binutils manual, nm][binutils-nm], `nm` lists the symbols in an object file.
- [GNU libstdc++ manual, ABI][libstdcxx-abi], within the same series, the new library keeps the old symbols.
- [Make (software), Wikipedia][make-wiki], records that Stuart Feldman wrote Make at Bell Labs, with an early version finished in April 1976.
- [GNU Make manual][make-manual], Make decides which files need updating from their last modification times; that's the mechanism behind the `make` rebuild above.
- [CMake official history page][cmake-history], CMake was made for the ITK project in 2000.
- [Software engineering, Wikipedia][se-wiki], the 1968 NATO conference. The conference report was edited by Peter Naur and Brian Randell, see the [report PDF][nato-report].
- [reproducible-builds.org, the definition of reproducible builds][repro-def].
- Sources for those 9 files in fmt's root directory: [.gitignore][git-ignore], [CONTRIBUTING.md][contributing-file], [CMakeLists.txt][cmake-language], [.clang-format][clang-format-doc], [.clang-tidy][clang-tidy-doc], [.cmake-format][cmake-format-doc], [ChangeLog.md][keep-a-changelog]. I didn't get original sentences for `README.md` and `LICENSE`, so I used the plainest wording.

[what-is-cmake]: ../chapter01-cmake-fundamentals/01-what-is-cmake.md
[to-delivery]: 02-from-code-to-delivery.md
[gcc16-changes]: https://gcc.gnu.org/gcc-16/changes.html
[cpp-search-path]: https://gcc.gnu.org/onlinedocs/cpp/Search-Path.html
[gcc-warnings]: https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html
[gcc-codegen]: https://gcc.gnu.org/onlinedocs/gcc/Code-Gen-Options.html
[ld-options]: https://sourceware.org/binutils/docs/ld/Options.html
[binutils-nm]: https://sourceware.org/binutils/docs/binutils/nm.html
[libstdcxx-abi]: https://gcc.gnu.org/onlinedocs/libstdc++/manual/abi.html
[make-wiki]: https://en.wikipedia.org/wiki/Make_(software)
[make-manual]: https://www.gnu.org/software/make/manual/make.html
[cmake-history]: https://cmake.org/history/
[se-wiki]: https://en.wikipedia.org/wiki/Software_engineering
[nato-report]: http://homepages.cs.ncl.ac.uk/brian.randell/NATO/nato1968.PDF
[repro-def]: https://reproducible-builds.org/docs/definition/
[git-ignore]: https://git-scm.com/docs/gitignore
[contributing-file]: https://docs.github.com/en/communities/setting-up-your-project-for-healthy-contributions/creating-a-default-community-health-file
[cmake-language]: https://cmake.org/cmake/help/latest/manual/cmake-language.7.html
[clang-format-doc]: https://clang.llvm.org/docs/ClangFormat.html
[clang-tidy-doc]: https://clang.llvm.org/extra/clang-tidy/
[cmake-format-doc]: https://cmake-format.readthedocs.io/
[keep-a-changelog]: https://keepachangelog.com/en/1.1.0/
