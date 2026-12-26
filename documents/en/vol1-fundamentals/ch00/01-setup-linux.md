---
chapter: 0
cpp_standard:
- 11
- 14
- 17
- 20
description: 'Set up a C++ development environment on Linux: install the compiler,
  CMake, and VS Code, and go from a bare system to compiling and running your first
  program'
difficulty: beginner
order: 1
platform: host
reading_time_minutes: 12
tags:
- cpp-modern
- host
- beginner
- 入门
- 基础
title: Linux Environment Setup
translation:
  source: documents/vol1-fundamentals/ch00/01-setup-linux.md
  source_hash: c048770dc4ccb5df8273895a6fd332d056c5e39a2a59fcdc6541b259d3595bfd
  translated_at: '2026-12-26T11:43:33+00:00'
  engine: glm-5.3-refresh
  token_count: 7419
---
# Linux Environment Setup

Get moving! So says CharlieChen114514.

Alright, enough of the antics—before we put pen to paper on C++, we have to get the environment squared away first. What this article does is simple: build, from zero on Linux, a C++ development environment that can compile, can build, and is comfortable to write in. The whole thing takes roughly **fifteen minutes (or not; hard to say)**, but if this is your first time fiddling with Linux environment setup, set aside half an hour—hmm, or possibly a day, to be safe. This assumes you are already familiar with Linux; friends who aren't should head to the next article and do the Windows setup instead. Grinding through it anyway is not recommended. **But for Windows support, you will need to improvise a little, every single time~**

Why did we pick Linux? Put simply, the whole ecosystem of C++ development tools grew up around Unix and Linux.

Take `gcc`, for example. If you've chosen Linux, that's the compiler we're about to meet. It was first released on Unix in 1987. Clang, which we'll get to later, and CMake, the de facto standard build tool for C++, both take a Unix-first approach. You'll notice a pattern if you run into trouble compiling or debugging C++ on Linux. The docs you find, the answers on Stack Overflow (though these days you might ask an LLM instead), and the CI configurations in open source projects almost all assume you're running Linux. Later in the series, we'll need a Linux environment to cross-compile for embedded systems and develop with WSL. (I'll admit there's another reason I put Linux before Windows here. I prefer developing on Linux. On my machine, I only use Windows for gaming. Who'd be in such a rush to write code on Windows? Just kidding!)

## Get the Compiler Installed! Taking Office on the C++ Journey

> "Bruh, what even is a compiler???"

A compiler is the tool that **translates C++ source code into binary files the machine can execute**. In the Linux world, the two mainstream C++ compilers are the **GCC (GNU Compiler Collection) suite** and **Clang (from the LLVM camp)**. Ubuntu/Debian's default `build-essential` package pulls in GCC together with the related build tools in one fell swoop—that's the least-effort option for us.

Depending on your distribution, run the matching command:

::: code-group

```bash [Ubuntu / Debian]
sudo apt update && sudo apt install build-essential -y
```

```bash [Arch Linux]
sudo pacman -S gcc make
```

:::

`build-essential` is a metapackage. It doesn't contain any software itself, but it pulls in the tools we need to compile our code, including `g++`, `gcc`, `make`, and `libc6-dev`. Install that one package and we've got a basic setup for compiling C and C++.

On Arch, it's even simpler. The default `gcc` package already includes C++ support, so we don't need to install `gcc-c++` separately.

Let's check that the installation worked. Open a terminal and run:

```bash
g++ --version
```

You should see something like this (the exact version depends on your distribution and which updates you've installed):

```text
g++ (Ubuntu 13.2.0-23ubuntu4) 13.2.0
Copyright (C) 2023 Free Software Foundation, Inc.
This is free software; see the source for copying conditions.  There is NO
warranty; not even for MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
```

If you see a version number, GCC is installed. I recommend GCC 11 or later because GCC 11 supports most C++20 features, and we'll be using C++17 and C++20 quite a bit in later tutorials. If your distribution ships an older version (Ubuntu 20.04 defaults to GCC 9, for example), you can upgrade through a PPA or build GCC from source. We won't get into that here.

If you'd like to try Clang while you're at it (we'll use it for comparison when we look at some features later on), here's how to install it:

```bash
# Ubuntu / Debian
sudo apt install clang -y

# Verify
clang++ --version
```

```text
Ubuntu clang version 17.0.6 (++20231206065830+6009708b4367-1~exp1~20231206065905.65)
Target: x86_64-pc-linux-gnu
Thread model: posix
InstalledDir: /usr/bin
```

Clang's error messages are a little easier to follow than GCC's. When I get stuck debugging template code, I often switch to Clang to see what it says. GCC is plenty for everyday development, though, and you can keep both compilers installed without any conflicts.

Still getting `command not found` in WSL after installation? Don't panic. Chances are you skipped `sudo apt update` or your WSL distribution didn't initialize properly in the first place. Run `sudo apt update && sudo apt upgrade -y` in your WSL terminal, then reinstall `build-essential`. The Ubuntu image WSL downloads by default is sometimes a little old, too. If you're unsure which version of the distribution you have, check the Microsoft Store.

## Install CMake

Now that we have a compiler, we need a build tool to manage how we compile the project. Can't we just run `g++ hello.cpp -o hello`? Sure, for one file. But real projects often have dozens or even hundreds of source files, and those files depend on one another. Typing all those compiler commands by hand just isn't practical.

> Wait, you've never seen a CMake project? Open GitHub and take a look at these two:
>
> - CFBox: <https://github.com/Awesome-Embedded-Learning-Studio/CFBox>
> - CFDesktop: <https://github.com/Awesome-Embedded-Learning-Studio/CFDesktop>
>
> Have a look around. I bet you won't want to type the compiler commands by hand.
> (I'm definitely not plugging my own projects again. Nope.)

That's where CMake comes in. It reads a configuration file called `CMakeLists.txt` and automatically generates build scripts, such as a Makefile or a Ninja file, that handle the tedious work of compiling and linking for us.

We can install CMake with a single command, too:

```bash
# Ubuntu / Debian
sudo apt install cmake -y

# Fedora
sudo dnf install cmake -y

# Arch
sudo pacman -S cmake

# Yay users, rejoice
yay -S cmake
```

Check your installation:

```bash
cmake --version
```

```text
cmake version 3.28.3

CMake suite maintained and supported by Kitware (kitware.com/cmake).
```

You don't need the exact version shown above (`3.28.3`). The `hello_cmake` project we're about to create requires **CMake 3.16 or later** because we'll put `cmake_minimum_required(VERSION 3.16)` in `CMakeLists.txt`. If the version in your distribution's repositories is too old, you can install a newer one from Kitware's official repository or upgrade with pip. Run `cmake --version` again to check which version you have.

We won't use configure presets or C++20 named modules in this example. CMake 3.19 was the first version to recognize `CMakePresets.json` for configure presets<RefLink :id="1" preview="CMake 3.19 Release Notes: Presets" />. CMake 3.28 added official support for C++20 named modules, but only for certain combinations of compilers and generators<RefLink :id="2" preview="CMake 3.28 Release Notes: Compiler and generator combinations for C++20 named modules" />.

## Set Up VS Code

Editors are a matter of taste. Vim and Emacs are both fine, of course, but if you want a C++ development environment that **works out of the box and has a mature extension ecosystem**, VS Code is the most popular choice right now. (Okay, an IDE is what really works out of the box, but I'd advise against using one here. I'd rather you go through the pain of setting things up yourself and know what's happening from the start than muddle along until something breaks and you have no idea where to look.) VS Code also handles remote development with WSL really well. You get to compile and run your code on Linux while keeping the editor window on Windows.

> Yes, I wrote this very tutorial in VS Code! It's a joy to use. I can't recommend it enough!

![vscode text](assets/01-linux/vscode-interfaces.png)

There are plenty of ways to install VS Code. Let's take the easiest one: download the `.deb` package (Ubuntu/Debian) or the `.rpm` package (Fedora) from the [official website](https://code.visualstudio.com/) and double-click it to install. If you're on Arch, just run `sudo pacman -S code`.

With VS Code installed, we still need a few extensions. Press `Ctrl+Shift+X` to open the Extensions view and search for C/C++ by Microsoft first. We rely on it for syntax highlighting, IntelliSense, and debugging when we write C++ in VS Code. Next, install CMake Tools, also from Microsoft. It lets you configure, build, and debug CMake projects by clicking buttons in the editor without switching to a terminal. Add the CMake extension by twxs for syntax highlighting and completion in `CMakeLists.txt`. Once you've installed all three, you're set.

## Build and Run Your First CMake Project

We've got all the tools now, so let's put them to work. We'll create a C++ project from scratch, use CMake to manage the build, then compile and run the program. If that all works, we know the toolchain is set up correctly and can get on with writing code in the chapters ahead.

Pick a spot for your project directory and fire up the Linux terminal:

```bash
# Create ~/projects if needed, then create and enter ~/projects/hello_cmake.
mkdir -p ~/projects/hello_cmake && cd ~/projects/hello_cmake
```

Now let's create our first C++ source file, `hello.cpp`:

```cpp
// Create the file in VS Code, or with touch, or with echo "" > hello.cpp, whatever works~
#include <iostream>

int main()
{
    std::cout << "Hello, Modern C++!" << std::endl;
    return 0;
}
```

Let's take a look at this tiny C++ program. `#include <iostream>` brings in the standard input and output library. `std::cout` is the standard output stream in C++, and we use the `<<` operator to send the string to that stream. `std::endl` adds a newline and flushes the output buffer so you see the text right away.

Next, create `CMakeLists.txt` to tell CMake how to build our project:

```cmake
cmake_minimum_required(VERSION 3.16)
project(hello_cmake LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(hello hello.cpp)
```

Hey, don't run off! Let me walk you through it.

- `cmake_minimum_required(VERSION 3.16)` sets the minimum CMake version this project needs. If you're running an older version, you'll get an error during configuration instead of a mysterious build failure later.
- `project(hello_cmake LANGUAGES CXX)` sets the project name and specifies which languages the project uses. `CXX` is CMake's name for C++.
- `set(CMAKE_CXX_STANDARD 20)` sets the C++ standard to C++20. If your compiler doesn't support C++20, `CMAKE_CXX_STANDARD_REQUIRED ON` makes CMake report an error instead of silently falling back to an older standard.
- `add_executable(hello hello.cpp)` tells CMake we want to build an executable called `hello` from the source file `hello.cpp`.

Now let's build the project. CMake recommends building in a separate directory so we don't clutter the source directory with temporary files:

```bash
mkdir build && cd build
cmake ..
make
```

You should see output like this:

```text
-- The CXX compiler identification is GNU 13.2.0
-- Detecting CXX compiler ABI info
-- Detecting CXX compiler ABI info - done
-- Check for working CXX compiler: /usr/bin/c++ - skipped
-- Detecting CXX compile features
-- Detecting CXX compile features - done
-- Configuring done (0.3s)
-- Generating done (0.0s)
-- Build files have been written to: /home/charlie/projects/hello_cmake/build
[ 50%] Building CXX object CMakeFiles/hello.dir/hello.cpp.o
[100%] Linking CXX executable hello
[100%] Built target hello
```

The build succeeded. Now let's run our program:

```bash
./hello
```

```text
Hello, Modern C++!
```

When you see that line of output, congratulations: the compiler, CMake, and the entire toolchain are all in place, and you can officially start writing C++. If you open this project directory with VS Code (`code ~/projects/hello_cmake`), the CMake Tools extension will recognize `CMakeLists.txt` automatically and configure the project; build and run buttons will appear in the status bar at the bottom, and from then on a click inside VS Code compiles and runs things—no more typing the commands every time.

## What to Do When You Hit Problems

Toolchain configuration is the step that varies the most from machine to machine, so stumbling into a pit here is perfectly normal. Here are a few of the most common errors and the corresponding lines of attack.

**`g++: command not found` or `cmake: command not found`**

This means the tool in question isn't installed, or is installed but isn't on your `PATH` environment variable. First check where they live with `which g++` and `which cmake`—if either comes back empty, reinstall the corresponding package. If a path comes back but the command still isn't found, your `PATH` configuration is the problem; check whether `~/.bashrc` or `~/.zshrc` has removed `/usr/bin` from `PATH`.

**CMake reports `CMake Error: Could not find CMAKE_CXX_COMPILER`**

This usually happens inside WSL or a Docker container—the system has CMake installed but no compiler. Go back to the compiler installation section, confirm that `g++ --version` prints normally, then rerun `cmake ..`.

**Linker errors during the build, like `undefined reference to symbol`**

The single-file `hello.cpp` won't run into this one. But once projects grow more complex later on, if you hit a linking error, it's almost always a forgotten library in `CMakeLists.txt`: the `target_link_libraries` command is missing the library in question. We'll cover this in detail in later chapters.

**Slow file system performance under WSL**

WSL accessing the Windows file system (paths under `/mnt/c/`) is far slower than accessing the native Linux file system. If your project lives under `/mnt/c/Users/.../projects/`, compilation will visibly chug. The fix is to keep the project in the Linux-side home directory (`~/projects/`) and edit it through VS Code's Remote - WSL.

**Anything else?**

For whatever remains, ask the community, ask an AI, or ask the gurus around you; you can also come straight to <https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP> and open an Issue on this repository to ask me directly. I sometimes read Issues faster than I go through email. As for why this sits apart from the previous item—the reason has been given already: I'm honestly mediocre, truly no guru, but beginner questions I can help look at.

<ReferenceCard title="References">
  <ReferenceItem :id="1" title="CMake 3.19 Release Notes" chapter="Presets" url="https://cmake.org/cmake/help/latest/release/3.19.html#presets" />
  <ReferenceItem :id="2" title="CMake 3.28 Release Notes" chapter="Languages" url="https://cmake.org/cmake/help/latest/release/3.28.html#languages" />
</ReferenceCard>
