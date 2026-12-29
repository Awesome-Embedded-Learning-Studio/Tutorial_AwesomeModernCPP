---
title: "Why Returning from a C++ Function Doesn't Shut Down the Machine"
description: "We follow the return address of KernelMain to the wait loop, request shutdown through the legacy SBI, and have CTest check the serial output and exit status of two kernel images."
chapter: 1
order: 5
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch01-boot/05-shutdown.md
  source_hash: 9efe12cd6ba55fde3da8ff29b9af74302d20b06bf548d58ff0ddfb62a64d8258
  translated_at: '2026-12-29T06:21:03+00:00'
  engine: anthropic
  token_count: 3362
---

# Why Returning from a C++ Function Doesn't Shut Down the Machine

After we [sent characters to the serial port](./04-console.md), a new line appeared in the terminal:

```text
cppos: supervisor online
```

But we'd like to see the line after that too. Normally, when a little program finishes running in the terminal, up pops a prompt with a username and a directory name, waiting for our next command. We've even written a `return` now. Why do we still have to stop the emulator by hand?

If you still have GDB open from last time, type `kill` at its prompt. Once you've confirmed with `y`, type `quit` to exit. The window running the emulator may report an interruption. If you used the ordinary `run` target, press `Ctrl+C` to interrupt the run.

We'll stay in the Linux terminal and use the Clang we already installed to compile C++23, adding shutdown code for the RISC-V computer QEMU emulates. Once it can shut itself down, we can get the computer to run boot tests for us.

## Where We Called KernelMain From

Type these two lines in the terminal. The second just shows the end of the file. No code changes needed.

```bash
cd ~/cppos-lab/mine
tail -n 3 boot/boot.S
```

```text
2:  call KernelMain
3:  wfi
    j 3b
```

Normally, when we want to know where a program goes after a function returns, we just look for the line that calls it. In the assembly in front of us, `call` left a return address when it called `KernelMain`. And what's right next to it? The very `wfi` we wrote ourselves!

`wfi` stands for Wait For Interrupt. We use it to tell the processor it's free to stop for now and wait for an interrupt. When a timer expires, for instance, the processor might have some work to do. So why follow that with a jump? Because the processor can wake up from the wait. The RISC-V specification even allows `wfi` to be implemented as a no-op. Look at `3b`. It refers to the nearest numeric label `3` going backward. Even if the processor wakes up, we can send it right back to the same spot to keep waiting. <RefLink :id="1" preview="Execution can resume after WFI, and WFI may be implemented as a no-op." />

In that first C++ program we wrote in the terminal, Linux was still running just fine after `main` returned. You could go right ahead and start a second program. If returning from `KernelMain` here meant we'd exited an application, who would clean up the memory it used? Who would arrange for the next program to run? Our kernel hasn't even loaded a single application yet. We decide what happens after the return ourselves, right in `boot.S`.

But you can still press `Ctrl+C` to stop this kernel, can't you? That's because there's another program in front of us running on Linux: `qemu-system-riscv64`. It emulates a computer, and those few lines of assembly run inside it. End the QEMU process from outside and of course we won't see the program inside keep running. Today we want to go the other way and have the kernel on the inside request shutdown itself.

## Using the Same Function for Shutdown and Character Output

Take a look at `kernel/device/rv64/cpu.hpp`. In the `Service` we used last time, alongside `kPutChar = 1` we left a `kShutdown = 8`. Look farther down at the implementation of `Firmware`. We pass the service number as the fourth argument to `EnvironmentCall`. It turns out we use the same entry point to send a character to the serial port and to request shutdown.

On the computer QEMU emulates, our kernel runs in Supervisor mode (S-mode) and the OpenSBI firmware runs at a higher privilege level, Machine mode (M-mode). The two sides have an agreement. We put numbers in registers to say what we want done, and when we get to `ecall`, it's the firmware's turn to handle it. Their interface is called the SBI, short for `Supervisor Binary Interface`. The legacy SBI assigns shutdown the service number `0x08`, the `8` you saw in the code. We don't have to pass any arguments for shutdown. <RefLink :id="2" preview="Legacy SBI System Shutdown has extension ID 0x08." />

Think back to that long stretch of English text that scrolled past at boot. Our copy of OpenSBI printed these two lines:

```text
Platform Reboot Device      : syscon-reboot
Platform Shutdown Device    : syscon-poweroff
```

All we do in C++ is request shutdown. The firmware has already identified the device on the board that handles it. On a different board you might not see `syscon-poweroff`. These legacy SBI services have been deprecated too. We're still using them because our OpenSBI still provides this interface. If you change the firmware yourself, be sure to check separately whether shutdown is among the services it supports.

Back in the same terminal, open `kernel/drivers/console.cpp`. Keep both `Put` and `Print` and add `Shutdown` below the closing brace of `Print`. Here's the whole file with the addition. No need to write the parts you already have a second time.

```cpp
#include "kernel/drivers/console.hpp"

#include "kernel/device/rv64/cpu.hpp"

void Put(char byte) {
    rv64::Firmware(rv64::Service::kPutChar, static_cast<unsigned char>(byte));
}

void Print(const char* text) {
    while (*text != '\0') {
        Put(*text++);
    }
}

void Shutdown() {
    rv64::Firmware(rv64::Service::kShutdown);
    for (;;) {
        rv64::WaitForInterrupt();
    }
}
```

Hang on. We're trying to get around an infinite loop in assembly. Why have we just written another one in C++?

Look at `kernel/drivers/console.hpp`. We declared `Shutdown` with `[[noreturn]]`. That attribute tells the compiler that a call to `Shutdown` won't return normally. In C++23, if you declare a function this way and a call to it does return normally, you have undefined behavior. The compiler is under no obligation to keep the code at the call site that would run after a normal return. <RefLink :id="3" preview="Returning normally from a function declared noreturn results in undefined behavior." />

Under the legacy SBI convention, the shutdown call doesn't return. But what if the firmware did come back to the `ret` after `ecall`? Follow the return address saved in `ra`. Which instruction should the processor execute after `EnvironmentCall` returns?

Once we've built it in a moment, you can examine `Shutdown` with `llvm-objdump -d -C build/kernel.elf`. In our build the `jalr` that calls `EnvironmentCall` is at `0x802000a6`, so `ret` takes the processor back to `0x802000aa` in `Shutdown`. Read on from there and we're about to call `WaitForInterrupt`. We wrote `wfi` just once in the assembly function. If it returns, the C++ `for` loop arranges the next wait.

Can we delete the loop in `boot.S`, then? Last time `KernelMain` didn't call `Shutdown` at all. How could it possibly get to the `for` loop we just wrote? Last time we returned from `KernelMain` and took the loop in assembly. Now that we're calling `Shutdown`, we reach the C++ loop only if the shutdown request returns unexpectedly. On a normal shutdown, we need neither loop.

Open `boot/kernel.cpp` and replace the old `return;` with a call to `Shutdown`. Here's the entire file after the change:

```cpp
#include "kernel/drivers/console.hpp"

extern "C" void KernelMain() {
    Print("cppos: supervisor online\n");
    Shutdown();
}
```

Now we can try it. In the same terminal, type:

```bash
cd ~/cppos-lab/mine
cmake -S . -B build -G Ninja
cmake --build build
cmake --build build --target run
echo $?
```

On our end the serial output still ends with the line we saw at the start. But this time you don't have to press `Ctrl+C`. Once the emulated computer shuts down, QEMU exits too, given the startup options we chose. Ninja, which has been waiting for it, can finally finish `run`. CMake then hands the result back to the command interpreter in the terminal. That's the program that prints the prompt you see.

`$?` holds the exit status of the previous command, so type that line immediately after the one with `run`. Even if you read a `0` for success, it's the exit status of the build command on the outside. Our `KernelMain` doesn't even have a return value!

## Letting the Debugger Skip That Whole String of Characters

If you'd like to see for yourself which request number the firmware receives, let's stop on `ecall` in GDB. Type this in the first terminal window:

```bash
cd ~/cppos-lab/mine
cmake --build build --target debug
```

This time QEMU will pause and wait for you to connect the debugger. Open another terminal window, enter the same directory, and show GDB the kernel image we just built:

```bash
cd ~/cppos-lab/mine
gdb -q build/kernel.elf
```

Type the following commands at the GDB prompt one line at a time. Open `kernel/device/rv64/cpu.S` and count the lines if you like. Line 7 is exactly where `ecall` is. If you've added your own comments, replace the `7` below with your line number.

```text
target remote 127.0.0.1:1234
tbreak kernel/device/rv64/cpu.S:7 if $a7 == 8
continue
info registers pc a0 a7
```

Every character we send with `Print` takes one `ecall`. With an ordinary breakpoint here we'd have to type `continue` a whole lot of times just to finish printing that sentence. We'll add a condition to the temporary breakpoint `tbreak` so it stops only when the service number equals `8`. Here's what we read this time:

```text
pc             0x8020005a	0x8020005a <EnvironmentCall+4>
a0             0x0	0
a7             0x8	8
```

Your program counter `pc` may point to a different address. What matters is that `mv a7, a3` has already moved the fourth argument into `a7`, while `a0` holds the default argument to `Firmware`, `0`. If you set the breakpoint at function entry, `mv` won't have executed yet when you stop. You'll need to look at `a3` instead.

Type `continue` once more in GDB. Here's the message we got. At this point you can type `quit` to exit.

```text
[Inferior 1 (process 1) exited normally]
```

::: warning
If you can see the line of serial output but a normal run never seems to finish, this breakpoint can help tell the possibilities apart. If the program never stops at the shutdown request, go back and check whether you still have a `return` at the end of `KernelMain`. Check the breakpoint line number too. If you've already stopped on `8`, you have to type `continue` again to actually execute the request. To finish a session early, press `Ctrl+C` in GDB to stop the program, then use `kill`, `y`, and `quit` as we did at the start. After editing the code, rebuild and restart the debugging commands in both windows.
:::

## Do We Need Two Windows Every Time We Change the Code

We rather like looking at registers in GDB. But if every little addition from now on meant going through all that just to check whether the kernel could boot, it would soon get tedious. Now that we can wait for QEMU to exit from the outside, let's save the serial output too and have a program check it for us.

We'll use CTest, the testing tool that comes with CMake. In the terminal type `cd ~/cppos-lab/mine` to get back to the project root, then open `CMakeLists.txt`. We'll add the test setup below the existing `include(cmake/qemu.cmake)`. Here's the edited file:

```cmake
cmake_minimum_required(VERSION 3.22)
set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/compiler.cmake")
project(cppos LANGUAGES CXX ASM)

include(cmake/rv64.cmake)
cppos_image(kernel)
include(cmake/qemu.cmake)

include(CTest)
if(BUILD_TESTING)
    cppos_image(kernel_ubsan -fsanitize=undefined -fsanitize-trap=all)
    add_subdirectory(test)
endif()
```

There's another use of the `cppos_image` we wrote earlier. From the same source we're going to build `kernel_ubsan.elf` in addition to the original `kernel.elf`. Look at the extra arguments on the second call. In `cmake/rv64.cmake` we pass them to Clang to use when compiling the C++ sources.

`UBSan` is short for UndefinedBehaviorSanitizer. We can have Clang insert checks at compile time, for instance to check whether adding two signed integers overflows. We've also specified `-fsanitize-trap=all` so the enabled checks use a trap instruction to raise an exception when they find a problem. That saves us linking a separate runtime library into the kernel to print error reports. The tradeoff is that you can't count on the serial port telling us which line overflowed. We might see nothing but a boot test timing out. <RefLink :id="4" preview="What Clang UBSan checks, its trap mode, and its runtime library requirements." />

Next we'll create two files in the `test` directory. Type the following at the project root:

```bash
mkdir -p test
```

This time the file you open should be empty. Put the following in it, save, and exit:

```cmake
foreach(image IN ITEMS kernel kernel_ubsan)
    set(command ${machine} -icount shift=2,sleep=off -kernel "$<TARGET_FILE:${image}>")
    add_test(NAME rv64.${image} COMMAND "${CMAKE_COMMAND}"
        "-DMACHINE=${command}" "-DLOG=$<TARGET_FILE:${image}>.serial.log"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/boot.cmake")
    set_tests_properties(rv64.${image} PROPERTIES TIMEOUT 30)
endforeach()

add_custom_target(check COMMAND "${CMAKE_CTEST_COMMAND}" --output-on-failure
    WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
    DEPENDS kernel kernel_ubsan USES_TERMINAL VERBATIM)
```

Let's follow the regular image through one iteration of the loop. `machine` holds the QEMU command and all those arguments we set up in `cmake/qemu.cmake`. We add `-icount` to have the emulator advance virtual time according to the number of instructions executed, then use `-kernel` to specify the image to load on this run. `$<TARGET_FILE:...>` tells CMake to fill in the actual path to the generated file. While we're at it, we append `.serial.log` to that path to give each image a log file of its own.

Now look at `add_test`. It registers a test named `rv64.kernel`, but the program it runs is CMake itself. We want to read the emulator's log after it exits, so we use `-P` to have CMake execute a script. The two preceding `-D` options pass in the command and the log path respectively. When the loop gets to `kernel_ubsan`, we register another test.

The `add_custom_target(check ...)` below the loop adds a target called `check`. The `ctest` we run in `COMMAND` is the testing tool that ships with CMake. `--output-on-failure` prints the captured output of failed tests so you don't have to go digging through the logs. `DEPENDS kernel kernel_ubsan` gets both images built before testing. `WORKING_DIRECTORY` sets CTest's working directory to `build`, and `USES_TERMINAL` gives it direct access to our terminal as in the previous article. When you type `cmake --build build --target check` in a moment, that's the whole sequence you'll run.

In the same terminal, create `test/boot.cmake` and put this script in it:

```cmake
cmake_minimum_required(VERSION 3.22)

set(expected
    "cppos: supervisor online")

math(EXPR limit "256 * 1024")
execute_process(COMMAND ${MACHINE} OUTPUT_FILE "${LOG}" RESULT_VARIABLE result TIMEOUT 20)

file(READ "${LOG}" output LIMIT ${limit})
string(REPLACE "\r" "" output "${output}")
file(SIZE "${LOG}" size)
if(NOT result STREQUAL "0" OR size GREATER_EQUAL limit OR output MATCHES "panic:")
    message(FATAL_ERROR "Boot failed (${result}, ${size} bytes):\n${output}")
endif()
foreach(event IN LISTS expected)
    string(FIND "${output}" "${event}" position)
    if(position EQUAL -1)
        message(FATAL_ERROR "Missing or out-of-order event '${event}' in ${LOG}:\n${output}")
    endif()
    string(LENGTH "${event}" length)
    math(EXPR next "${position} + ${length}")
    string(SUBSTRING "${output}" ${next} -1 output)
endforeach()
```

We use `execute_process` to start QEMU. Since `-serial stdio` connects the emulated serial port to standard input and output, saving standard output to the file specified by `LOG` lets us find the text we saw at boot in that file. If you forget to call `Shutdown` and the program stays in the assembly wait loop, the script terminates QEMU once its 20 seconds are up. `result` will contain text describing the timeout. CTest on the outside allows 30 seconds for the whole test. <RefLink :id="5" preview="How execute_process redirects output, handles timeouts, and records the result." />

We read at most the first 256 KiB of the log and strip out carriage returns. Look at the size check below. As soon as the file reaches that size, the test counts as a failure. We're limiting how much we read and how large a log we'll accept. QEMU can still write more than that to the file while it's running. The test also fails if QEMU's exit status is wrong or if the log contains `panic:`, the prefix we've reserved for kernel error reports.

Take an extra look at the `foreach` at the end. We're only looking for one sentence. Why bother cutting off the part we've already searched? Suppose later we also want to check something the kernel did before announcing that it was up. We can put the output from that operation at the front of `expected`. Each time we find one piece of text, we search for the next only in what's left. That way we can even check the order in which the two things happened.

## Letting Our Project Run the Tests Itself

Back in the terminal, let's tell CMake about the new tests. `include(CTest)` enables `BUILD_TESTING` by default. If you previously turned it off by hand, append `-DBUILD_TESTING=ON` to the configuration command below. We didn't put the tests directly in the top-level `CMakeLists.txt`. `add_subdirectory(test)` tells CMake to go on to read the `test` directory's own `CMakeLists.txt`. That's where the two blocks we just wrote come in.

```bash
cd ~/cppos-lab/mine
cmake -S . -B build -G Ninja
cmake --build build
cmake --build build --target check
```

Here's what CTest printed on our end. Your timings and the wording of the summary line may differ:

```text
    Start 1: rv64.kernel
1/2 Test #1: rv64.kernel ......................   Passed    0.10 sec
    Start 2: rv64.kernel_ubsan
2/2 Test #2: rv64.kernel_ubsan ................   Passed    0.10 sec

100% tests passed out of 2
```

We gave `check` the dependencies `DEPENDS kernel kernel_ubsan`, so in the future if you've changed only the sources, just type the last line. Once Ninja has rebuilt the images that need it, it's CTest's turn. `--output-on-failure` tells CTest to display the test's output if it fails. If both tests pass and you want to see the text we just wrote to the files, you can pull up the ends of the logs yourself:

```bash
tail -n 1 build/kernel.elf.serial.log
tail -n 1 build/kernel_ubsan.elf.serial.log
```

Both times we should see the `cppos: supervisor online` we started with. If you can see it with `run` but `check` says some text is missing, compare the capitalization and spaces with `test/boot.cmake`. We're using `string(FIND)`. Even changing the initial lowercase `c` to uppercase is enough to stop it finding the original string.

Now go back to `boot/boot.S` and look at the zeroing loop before the call to `KernelMain`. Suppose we left out the instruction that stores zeros in memory. Would those two tests notice? Keep the project that can now shut down normally somewhere safe. Let's [try it on a separate copy](./06-boot-lab.md).

<ReferenceCard title="References">
<ReferenceItem :id="1" author="RISC-V International" title="Machine-Level ISA: Wait for Interrupt" url="https://docs.riscv.org/reference/isa/v20260120/priv/machine.html" />
<ReferenceItem :id="2" author="RISC-V International" title="Supervisor Binary Interface: Legacy Extensions" url="https://docs.riscv.org/reference/sbi/v2.0/ext-legacy.html" />
<ReferenceItem :id="3" author="cppreference" title="C++ attribute: noreturn" url="https://en.cppreference.com/w/cpp/language/attributes/noreturn.html" />
<ReferenceItem :id="4" author="Clang" title="UndefinedBehaviorSanitizer" url="https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html" />
<ReferenceItem :id="5" author="CMake" title="execute_process" url="https://cmake.org/cmake/help/latest/command/execute_process.html" />
</ReferenceCard>
