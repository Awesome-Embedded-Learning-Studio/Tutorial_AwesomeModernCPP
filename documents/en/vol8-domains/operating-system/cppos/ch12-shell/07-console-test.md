---
title: "Having a Script Wait for the Prompt and Type the Next Command"
description: "We'll drive QEMU's serial port with two CMake scripts, check command echoes, result order, and prompt counts, and reproduce a timeout caused by a zero byte in the OpenSBI banner."
chapter: 12
order: 7
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch12-shell/07-console-test.md
  source_hash: 890160a0baba366d40de80d209a500d64d6e5a4509f9079c1b257bd92e9a3c62
  translated_at: '2026-12-29T06:19:51+00:00'
  engine: anthropic
  token_count: 3532
---

# Having a Script Wait for the Prompt and Type the Next Command

If you just followed along [when we tried two nested shells last time](./06-status.md), you probably still remember how many times we had to type `exit` to shut down. I'd also like to use up all eight writable file slots and see what happens when we try to write a ninth file. Once you come back out of the inner shell, we'll have to check the free page count again too. We'd have to type the whole thing from beginning to end every time we changed a line in the kernel from now on, and we have two kernels to run, no less.

The old `test/boot.cmake` from Station 11 had it easy. All we had to do was start QEMU, wait for it to finish on its own, and check the output. But now we've replaced `parent` with `init`, which is waiting for `shell`, and `shell` is waiting for you. If the test still waits for QEMU to exit the old way, twenty seconds will be up before we've even had a chance to run the first command.

We need another program to run alongside QEMU. Each time it sees a new `"cppos> "`, it'll write one line to QEMU for us. But it can't see your screen. Where will it find the prompt? We'll save everything QEMU writes to standard output in a file. By reading the file, the other program can tell whether we're being asked for another command in there.

## Don't Send All the Commands While the Firmware Is Still Booting

Go back to the terminal and look at `cmake/qemu.cmake`. The `-serial stdio` we set for `machine` up top is still there, and `cppos_add_boot_test` farther down already passes the emulator command and log name to `boot.cmake`. This time we'll leave `cmake/qemu.cmake` alone. We'll write a separate `test/console.cmake` for sending commands and try it out before replacing `test/boot.cmake`.

```bash
cd ~/cppos-lab/mine
```

You might be thinking of using input redirection to hand QEMU an entire prepared list of commands. But the `poll_console` we wrote in the first article only fetches a byte from the firmware once it finds a process waiting to read. While we're still mounting the directory at boot, we haven't even started `shell`. Send several hundred bytes in one go and the emulated serial port might not be able to keep them all for you. Lose just one newline along the way and two commands become one.

I'd like the script to do the same thing you do when typing by hand. Put the following in a new file, `test/console.cmake`. We'll have the caller put the commands to send in `COMMANDS`, the log path in `LOG`, and the maximum number of bytes to read in `LIMIT`.

```cmake
cmake_minimum_required(VERSION 3.22)

set(sent 0)
foreach(line IN LISTS COMMANDS)
    while(TRUE)
        file(STRINGS "${LOG}" transcript LIMIT_INPUT ${LIMIT} NEWLINE_CONSUME NO_HEX_CONVERSION)
        file(SIZE "${LOG}" size)
        if(size GREATER_EQUAL LIMIT OR transcript MATCHES "panic:")
            message(FATAL_ERROR "Invalid serial output before '${line}'")
        endif()
        string(REGEX MATCHALL "cppos> " prompts "${transcript}")
        list(LENGTH prompts count)
        if(count GREATER sent)
            break()
        endif()
        execute_process(COMMAND "${CMAKE_COMMAND}" -E sleep 0.01)
    endwhile()
    execute_process(COMMAND "${CMAKE_COMMAND}" -E echo "${line}" COMMAND_ERROR_IS_FATAL ANY)
    math(EXPR sent "${sent} + 1")
endforeach()
```

Let's walk through one pass starting with `sent` equal to zero. `REGEX MATCHALL` finds all occurrences of `"cppos> "` so far, and `list(LENGTH ...)` counts the matches. Once the first prompt appears at boot, the `count` we get is 1. Since that's greater than `sent` when we haven't sent any commands yet, `break()` takes us out of the inner `while`, leaving us in the outer `foreach`. Only after `cmake -E echo` has written the command and a newline to standard output do we increment `sent` to 1. <RefLink :id="1" preview="CMake string(REGEX MATCHALL) collects all matches into a list." />

The next time you look at the same file, the first prompt is still there. If we only checked whether `"cppos> "` was present, the second line would go out immediately after the first. Now `count` and `sent` are equal, so we won't send until the second prompt appears. The `sleep 0.01` here just keeps the external script from reading the file nonstop. It has nothing to do with the kernel's ten-millisecond time slice from Station 9. We aren't requiring the next command to finish within ten milliseconds either.

Take one more look at `echo`. We didn't use an ordinary `message` to send commands because we'll be connecting standard output to QEMU's standard input. If you add another `cmake -E echo` here for debugging, the words you meant for your own eyes will turn into commands typed into the shell too.

## Why the Script Counts Zero Prompts with cppos> Right on Screen

When I tried the old script on Arch Linux, I deliberately switched to a slightly older set of tools. This time I booted the kernel with QEMU 8.2.2 and OpenSBI 1.3. All six Linux tests passed, but when it came to the regular kernel, I waited twenty seconds and got this instead.

```text
Boot failed (Process terminated due to timeout, 2210 bytes):
```

Scroll to the end of the serial log following the error and, of all things, you can still see the `cppos>` that's already been printed. Adding more printing inside `Read` now would only make it easier to muddle the original log. Let's set QEMU aside for a moment and just give the script a file with a prompt plain as day in it. How many does it count?

Prepare a small file in the terminal. We'll deliberately tuck a byte with value zero (NUL) in the middle. We're using Bash's `printf` here. The zero byte it writes is quite different from the `0` you type on the keyboard.

```bash
cd ~/cppos-lab/lab
printf 'banner\0text\r\ncppos> ' > prompt.log
od -An -tx1 prompt.log
```

```text
62 61 6e 6e 65 72 00 74 65 78 74 0d 0a 63 70 70
6f 73 3e 20
```

Put the following lines in `count-prompt.cmake` in the lab directory. I'll run the old way of reading and the one we just wrote once each. The expression we use afterward to find prompts is identical in both cases.

```cmake
cmake_minimum_required(VERSION 3.22)
file(READ "${LOG}" raw)
file(STRINGS "${LOG}" text NEWLINE_CONSUME NO_HEX_CONVERSION)
foreach(mode IN ITEMS raw text)
    string(REGEX MATCHALL "cppos> " hits "${${mode}}")
    list(LENGTH hits count)
    message("${mode}: ${count}")
endforeach()
```

```bash
cmake -DLOG="$PWD/prompt.log" -P count-prompt.cmake
```

```text
raw: 0
text: 1
```

Look, both searches are of the very same file, yet when we run the regular expression against what `file(READ)` read in, it doesn't count the prompt farther down. Switch to `file(STRINGS)` to extract the text, skipping the binary content, and we can recognize the `"cppos> "` that follows. It turns out that when we could see the prompt, the script still had a `count` of zero. The very first command we wanted to run never even went out. No wonder both sides waited all the way to the timeout.

Why did I go out of my way to put a zero in the middle? In the serial log left by that older firmware, there's a `00` in the artwork OpenSBI draws at boot. Counting from zero at the beginning of the file, I found it at offset 276. Once you've run the tests below and have a real `kernel.elf.serial.log`, we can use the following command to read sixteen bytes starting at offset 268. Count to the ninth and take a look.

```bash
od -An -tx1 -j 268 -N 16 ~/cppos-lab/mine/build-12/kernel.elf.serial.log
```

```text
5f 5f 5f 2f 7c 5f 5f 5f 00 2f 5f 5f 5f 5f 5f 7c
```

If you're running different firmware, don't go putting zeros in the log just to find one. That position holds only for the banner I checked. We didn't change the script to skip a fixed length of boot messages either. The next time we switch to a banner of a different length, the number we put up front would be no good.

While you're here, look at the options after `file(STRINGS)`. We used `NEWLINE_CONSUME` to keep newlines in the extracted strings so we can check later whether each command line ended where it should. Carriage returns are ignored anyway.

Don't mistake `NO_HEX_CONVERSION` for a switch that removes zero bytes. If you give `file(STRINGS)` an Intel Hex or Motorola S-record file, by default CMake converts it to binary for us before extracting text. Adding this option turns off that conversion. `LIMIT_INPUT` limits how many bytes we read this time. To find out how big the file actually is, we still have to call `file(SIZE ...)` separately. <RefLink :id="2" preview="Text extraction, newlines, and input limits for file(STRINGS)." />

Let's leave QEMU off for now and have the sender script we just wrote read our little file directly. This time standard output still goes to your terminal, so you can see the `hello` it prints.

```bash
cd ~/cppos-lab/mine
cmake -DLOG="$HOME/cppos-lab/lab/prompt.log" -DLIMIT=262144 \
    -DCOMMANDS=hello -P test/console.cmake
```

::: warning
We've provided only one prompt in this little experiment, so pass just one command. The sender script doesn't set an overall time limit on waiting for prompts itself. During normal tests the outer `execute_process` keeps time. If you leave off the space at the end of the prompt when you run this by hand, the script will wait forever. Press `Ctrl+C` to stop it, fix the space in the test file, and try again.
:::

## Catching Errors Beyond the Zero Byte Too

Seeing `hello` tells us the script recognized the prompt after the boot messages. I'd like to try the opposite case. Suppose there's also a `panic:` farther down. Will the script be so busy sending commands for us that it misses the fact that the kernel has already failed? Let's write another little file and leave the original `prompt.log` alone.

```bash
cd ~/cppos-lab/mine
printf 'banner\0\r\ncppos> panic:' > ../lab/panic.log
cmake -DLOG="$HOME/cppos-lab/lab/panic.log" -DLIMIT=262144 \
    -DCOMMANDS=hello -P test/console.cmake
```

CMake reported `Invalid serial output before 'hello'` here and I got a return value of 1. The prompt is clearly in the file too. How come we didn't send it a single character? Look back at `transcript MATCHES "panic:"` before we count the prompts. The script stopped right there. If we could only read the `banner` before the zero byte, we wouldn't even notice the error and we'd be back to waiting for a timeout.

Let's try the file size limit too. Count the bytes we just wrote with `wc -c < ../lab/prompt.log`. I got exactly twenty. Leave the file alone and rerun the command that successfully sent input, changing only `-DLIMIT=262144` to `-DLIMIT=20`. The script checks `GREATER_EQUAL`, so it has to stop even when we hit the limit exactly. If we read just the first twenty bytes without checking the file's actual length, and `panic:` happened to come right after them, there'd be no way to tell from what we read alone.

Try the original `-DLIMIT=262144` and `prompt.log` again and see whether `hello` comes back. All we've done is change the script's inputs on Linux. We haven't used the `shell.elf` we just wrote at all. Next time an automated test refuses to type anything, you can also take a short excerpt from the failed run's serial log and ask the sender on its own what it actually saw.

## Connecting the Two Commands

We're still in `~/cppos-lab/mine`. Open `test/boot.cmake`. We'll be waiting in vain for the likes of `child: running` and `file round-trip ok` at the start of the old script. Replace the entire file with the following three pieces, one after another. If you added extra checks at the previous station, remember to save a separate copy of the original script so you can pick out the ones that still apply and put them back later.

```cmake
cmake_minimum_required(VERSION 3.22)

function(step line)
    set(commands ${commands} "${line}" PARENT_SCOPE)
    set(expected ${expected} "cppos> ${line}\n" ${ARGN} PARENT_SCOPE)
endfunction()

step(ps "1 waiting init" "2 waiting shell" "3 running ps")
step(mem "free pages:")
step(hello "hello from user")
step(test "busy: begin" "mark: running" "busy: end" "test: both children exited")
step("write probe keep")
step("cat probe" "keep\n")
step("write hello no" "write: save failed")
step(hello "hello from user")
step(unknown "unknown command or spawn failed")
step(ls "shell" "probe")
foreach(index RANGE 0 6)
    step("write f${index} x")
endforeach()
step("write ninth x" "write: save failed")
step("cat probe" "keep\n")
step(shell)
step(hello "hello from user")
step("cat probe" "keep\n")
step(exit)
step(mem "free pages:")
step(exit "all processes reaped, free pages: 256")
```

Try substituting `step("cat probe" "keep\n")`. We only added one `cat probe` to `commands`, so how come we added two things to `expected`? The first line we want to find is `cppos> cat probe` including the newline at the end. Only after that comes the `keep` and newline that `cat` prints. `ARGN` holds the arguments beyond `line` in the function declaration, and `PARENT_SCOPE` lets us get the newly extended lists outside the function too. Even if you write just `step(shell)`, we still need to see the input echoed. We aren't asking it to print a welcome message too.

Keep adding to the file. We're about to use the `commands` we just collected.

```cmake
math(EXPR limit "256 * 1024")
execute_process(
    COMMAND "${CMAKE_COMMAND}" "-DLOG=${LOG}" "-DLIMIT=${limit}" "-DCOMMANDS=${commands}"
            -P "${CMAKE_CURRENT_LIST_DIR}/console.cmake"
    COMMAND ${MACHINE}
    OUTPUT_FILE "${LOG}" RESULTS_VARIABLE results TIMEOUT 20)
```

We've written `COMMAND` twice in the same `execute_process`. Don't wait for the first script to finish before starting QEMU. It's waiting for QEMU to print a prompt! Putting the two commands together tells CMake to start them concurrently and use a pipe to connect the first program's standard output to the second one's standard input. QEMU's standard output goes into `LOG`, which happens to be the very file the first script is reading. <RefLink :id="3" preview="Pipelines, OUTPUT_FILE, RESULTS_VARIABLE, and TIMEOUT in execute_process." />

Notice the quotes around `"-DCOMMANDS=${commands}"`. We want to pass the entire list to the script as one argument. We can't let each subsequent command become a separate command-line argument to `cmake`. But at `COMMAND ${MACHINE}` we specifically want the list to expand because it contains both the emulator's name and a series of separate arguments like `-machine` and `virt`. Put those all inside quotes too and where's CMake supposed to find a program with a name that long?

## Who Checks the Results Once All the Commands Are Sent

Let's put the remaining checks at the end of `boot.cmake`. We can keep using the loop that looks for each piece of output in turn, but the code that reads the log has to change along with the sender. If we only change the sender, the script can indeed send all the commands, but when we go back and check the output we might still miss some prompts.

```cmake
file(STRINGS "${LOG}" output LIMIT_INPUT ${limit} NEWLINE_CONSUME NO_HEX_CONVERSION)
file(SIZE "${LOG}" size)
if(NOT results STREQUAL "0;0" OR size GREATER_EQUAL limit OR output MATCHES "panic:")
    message(FATAL_ERROR "Boot failed (${results}, ${size} bytes):\n${output}")
endif()
foreach(marker IN ITEMS "cppos> " "fault: pid ")
    string(REGEX MATCHALL "${marker}" wanted "${expected}")
    string(REGEX MATCHALL "${marker}" seen "${output}")
    if(NOT seen STREQUAL wanted)
        message(FATAL_ERROR "Unexpected number of '${marker}' events:\n${output}")
    endif()
endforeach()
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

Last time we checked the return value of just one process. Now `RESULTS_VARIABLE` gets separate results from the sender script and QEMU, and only if both exit normally do we get the `"0;0"` we're after. But that `write hello no` you just tried clearly returns 1. Does that conflict with our requirement for two zeros here? That 1 is what `write` gives `shell` inside the emulator. Outside, we're checking two different processes.

I'd also like you to look at the `marker` loop. If one press of Enter printed an extra prompt, our forward search for strings could skip right over the extra part and still find all the text we wanted. So we also compare the match count for `"cppos> "`. Too many or too few and we fail. The other marker, `"fault: pid "`, is there for the next station. We haven't put it in `expected` this time, so naturally it shouldn't show up in the output either.

## Running Both Kernels

```bash
cd ~/cppos-lab/mine
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target check
grep -ao 'cppos> ' build-12/kernel.elf.serial.log | wc -l
tail -n 16 build-12/kernel.elf.serial.log
```

I ran the tests with two different sets of tools on Arch Linux. If you're using the older set too, you can compare versions with mine. I compiled and linked with Clang and LLD 20.1.2 and built with CMake 3.28.3 and Ninja 1.11.1. We'll still use QEMU 8.2.2 and OpenSBI 1.3 from earlier to see whether we get another timeout with the new scripts.

With CTest 3.28.3 you'll see `100% tests passed, 0 tests failed out of 8`. Switch to Arch's CTest 4.5.2 and the last line reads `100% tests passed out of 8`. All we need to confirm is that the six Linux tests and both kernels passed. The `grep` above uses `-a` to search the logs as text. I counted 25 prompts in each of the two logs.

```text
cppos> write f6 x
cppos> write ninth x
write: save failed
exit 1
cppos> cat probe
keep
cppos> shell
cppos> hello
hello from user
cppos> cat probe
keep
cppos> exit
cppos> mem
free pages: 226
cppos> exit
all processes reaped, free pages: 256
```

Count the files we wrote earlier. We've already saved one `probe`. Add the seven files from `f0` through `f6` and all eight writable slots are full. But even counting the 11 programs we mounted at boot, we've only used 19 of the 24 directory entries. We can still register read-only images in the five remaining spots, yet there's no ninth place to store the contents of `ninth`.

When we go back to read `probe`, we still get `keep`. Even the newly started `shell` read `keep` because both shells use the same in-memory directory mounted by the kernel. The first `exit` left only the inner shell, so we could still type `mem`. Only the final `exit` took us all the way back out to shutdown.

Here's something else to try yourself. The log already contains `exit 1`, but the `step("write ninth x" "write: save failed")` above only requires the message about the failed save. If you'd like to check the exit code we added last time too, put another argument, `"exit 1"`, before the closing parenthesis on that line and run `check` again. Deliberately change it to `"exit 2"` and you should see the script report `Missing or out-of-order event`. Restore the original `step` afterward so we don't carry this deliberately wrong condition over to the next station.

Our test only works for the inputs we just agreed on. If the file you ask `cat` to print itself contains `"cppos> "`, how can the sender script tell from those few characters alone whether it's time to send another line? I'm using short commands I've picked out myself here. I never intended the script to interpret the contents of just any terminal transcript.

Our automated test still uses `-icount shift=2,sleep=off` from Station 9, while `cmake --build build-12 --target run` doesn't include those options. I also tried sending and receiving with the `run` configuration on both sets of tools. Type `hellq`, backspace, and add `o` to see whether it recognizes that the program we want to run is `hello`. Then save some text with `write note abc`, type `shell` to get to the inner prompt, and type `cat note` there. I saw `hello from user` and `abc` on both setups. You'll have to type `exit` twice more to get back to the terminal because we just opened another shell inside the first one.

But it only takes one `panic:` from the kernel and we'll never get another prompt. At the next station I'd like you to [have a program deliberately access a bad address](../ch13-isolation/index.md) and see whether we can make just the offending program exit and keep `shell` around to run `hello` again.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="Kitware" title="CMake string command" url="https://cmake.org/cmake/help/latest/command/string.html" />
<ReferenceItem :id="2" author="Kitware" title="CMake file command: STRINGS" url="https://cmake.org/cmake/help/latest/command/file.html" />
<ReferenceItem :id="3" author="Kitware" title="CMake execute_process command" url="https://cmake.org/cmake/help/latest/command/execute_process.html" />
</ReferenceCard>
