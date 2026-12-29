---
title: "From another machine to delivery"
description: "The last three steps for greet: another computer exposes the assumptions in the command, one more person means format and behavior need an owner, and handing it to users means handing over a set of files. Gathered up: what a project is, and which chapter manages each trouble"
chapter: 7
order: 2
tags:
  - host
  - cpp-modern
  - beginner
  - 入门
  - 工程实践
difficulty: beginner
platform: host
cpp_standard: [20]
reading_time_minutes: 15
prerequisites:
  - "vol7 ch00 01: From a single file to using a library"
related:
  - "From a single file to using a library"
  - "A C++ Project from Code to Delivery"
  - "What is CMake — the two-stage pipeline of a build system generator"
translation:
  source: documents/vol7-engineering/chapter00-engineering-intro/02-from-another-machine-to-delivery.md
  source_hash: ba0da2cece2b83e628bc581fedf58724e4ec6630c69fb4d99cc489ce6778ffce
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 6304
---

# From another machine to delivery

In the previous article, [From a single file to using a library](01-from-one-file-to-a-project.md), `greet` walked the first two steps: more files, using a library, and a header and a binary that match each other. This article continues with the last three: another computer, more people, handing it to users. Each step follows the same line: something a person used to remember gets moved out and written down somewhere else.

## Another computer exposes the assumptions in the command

Let's make `greet.cpp` slightly more complex. If a name ends with a period, I treat it as an abbreviation and don't add an exclamation mark at the end. In the accompanying example `04-another-machine/`, `greet.cpp` looks like this, `main.cpp` prints one more line, `greet("Dr.")`, and `greet.h` is unchanged:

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

Copy that to your computer and `/tmp/intro.Zldbpz` doesn't exist, so it won't run. Which files to compile, which standard, whether warnings are on, where the headers are: all four things are now packed into one command, remembered by a person and typed by a person. We have to move those four things out of someone's head and into a file that travels with the project, so whoever builds follows the file. How building gets managed will be looked at layer by layer in the next article; the methods start at chapter 1, where the tool to learn is CMake, made in 2000 by Kitware for the ITK project at the US National Library of Medicine, out of a need for a cross-platform build environment. What it is and why it appeared is covered in more detail in chapter 1's first article, [What is CMake][what-is-cmake]. How to use it also belongs to that chapter. That chapter is called CMake Fundamentals in the site's table of contents; it's the same chapter.

## More than one person, and both format and behavior need an owner

The program can be built now; let's add one more person. The other person is editing these files too, and new trouble arrives one after another. The first is formatting. The `05-more-people/` example adds a `test_greet.cpp`, a 14-line check program that calls `greet` once and sees whether the result is right. I did one thing with it: ran clang-format over it in three different styles, one following this repository's `.clang-format` file, one the Google style, one the GNU style, and saved the three results as `f_file.cpp`, `f_google.cpp`, and `f_gnu.cpp`:

```terminal
$ clang-format --style=file:/home/charliechen/Tutorial_AwesomeModernCPP/code/.clang-format test_greet.cpp > f_file.cpp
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
Within the same series, `libstdc++` keeps the old symbols in the new library, so a program linked against the old library still runs on the new one; the reverse doesn't hold. A program built on a new system may not start on an old one. The `hello` in this article asks for `GLIBCXX_3.4.32`, so the other side's `libstdc++` has to provide a version at least that high.
:::

Let's gather up what gets handed to the user. What gets handed to the user is these things: `hello`, plus every library on the list, plus the version requirements of those libraries, plus the process of re-verifying all of that after every change. This belongs to chapter 6, continuous integration and release.

## So what is a project

Walking this whole road, I sum it up into one statement. **A project, besides source code, has a visual and readable description of its build and its contents — meaning which files get compiled, which standard is used, how warnings are turned on, what is inside, and what each piece does.** It has dependencies, and each dependency's header and binary have to match. It has checks, with format handed to a tool to unify and behavior handed to a check program to verify.

How much of a real repository is source code? I counted one we've already used, the fmt repository. On November 27, 2026, its default branch had 148 files in all, and the root directory had 9 files, which we'll split into two piles by who reads them. The 5 for tools, and I'll go through what each one manages. `.clang-format` is the config file for clang-format, which formats code according to it. `.clang-tidy` is the config file for clang-tidy, which reads code looking for style problems and suspicious constructs. `.cmake-format` is the config file for cmake-format, which lays out the formatting of CMake input files. `.gitignore` tells Git which files are intentionally untracked. `CMakeLists.txt` is CMake's input file, and the project's build description is written in it.

## The accompanying examples

The accompanying examples are under `code/examples/vol7/engineering-intro/`; this article uses the last three directories. `04-another-machine/` has three source files plus a `Makefile`, which the build article [A C++ Project from Code to Delivery][to-delivery] uses for its demo. `05-more-people/` adds a `test_greet.cpp`. `06-delivery/` has three source files. The first three directories belong to the previous article. How to build each directory is written in `code/examples/vol7/engineering-intro/README.md`. Go into the matching directory, type the commands from this article, and you'll see the same phenomena. Temporary filenames in error messages and the addresses listed by `ldd` differ from run to run and will differ from yours. A few steps I didn't list commands for: the Git comparisons of versions, and the step where `greet.cpp` gets broken. Please don't commit the built `.o`, `.a`, `.so`, or executables.

## References

- [GCC 16 release notes][gcc16-changes], the C++ section has the original sentence about the default standard changing to `-std=gnu++20`.
- [GCC manual, Warning Options][gcc-warnings], `-Wall -Wextra` are switches for a batch of warning options.
- [GCC manual, Code Gen Options][gcc-codegen], the entry for `-fPIC`.
- [GNU libstdc++ manual, ABI][libstdcxx-abi], within the same series, the new library keeps the old symbols.
- [CMake official history page][cmake-history], CMake was made for the ITK project in 2000.
- [Software engineering, Wikipedia][se-wiki], the 1968 NATO conference. The conference report was edited by Peter Naur and Brian Randell, see the [report PDF][nato-report].
- [reproducible-builds.org, the definition of reproducible builds][repro-def].
- Sources for those 9 files in fmt's root directory: [.gitignore][git-ignore], [CONTRIBUTING.md][contributing-file], [CMakeLists.txt][cmake-language], [.clang-format][clang-format-doc], [.clang-tidy][clang-tidy-doc], [.cmake-format][cmake-format-doc], [ChangeLog.md][keep-a-changelog]. I didn't get original sentences for `README.md` and `LICENSE`, so I used the plainest wording.

[what-is-cmake]: ../chapter01-cmake-fundamentals/01-what-is-cmake.md
[to-delivery]: 03-from-code-to-delivery.md
[gcc16-changes]: https://gcc.gnu.org/gcc-16/changes.html
[gcc-warnings]: https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html
[gcc-codegen]: https://gcc.gnu.org/onlinedocs/gcc/Code-Gen-Options.html
[libstdcxx-abi]: https://gcc.gnu.org/onlinedocs/libstdc++/manual/abi.html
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
