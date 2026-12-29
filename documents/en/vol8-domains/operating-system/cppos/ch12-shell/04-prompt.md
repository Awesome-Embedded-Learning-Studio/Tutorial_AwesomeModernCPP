---
title: "Keeping cppos> on Screen While We Wait for a Line"
description: "We'll write the shell's command loop, watch Read, echo, and backspace at work in QEMU, and match what the terminal displays to the raw bytes in the serial log."
chapter: 12
order: 4
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch12-shell/04-prompt.md
  source_hash: f9ab3fc0a94898980c5e42280bdc68d4653e0bc9e649cd2e381b1055a1c52180
  translated_at: '2026-12-29T06:15:58+00:00'
  engine: anthropic
  token_count: 2474
---

# Keeping cppos> on Screen While We Wait for a Line

Take a look at your terminal right now. The last command has finished, a string of characters has appeared at the start of the next line, and the cursor is probably sitting just after a `$`. When we type `cmake`, we don't have to type that `$` in front of it too. So who wrote that string of characters to the terminal?

We call it a prompt. The command interpreter prints it to tell you it's ready for you to type the next line. This time I'm using `"cppos> "` with a space deliberately left at the end. Wait for it to appear before typing `hello`. Right now all we want to know is whether we got the right characters, so we'll put the entire line we received in square brackets and read it back to you.

Last time we [deliberately made the shell with process ID 2 exit](./03-init.md) and got `init` to start it again. Now go back to `mine` and replace that entire temporary program that just called `Ps` and returned. This time we need it to stick around and wait for input.

```bash
cd ~/cppos-lab/mine
pwd
```

## Where to Keep a Line We're Still Editing

Let's write `shell.cpp` from the top down. Put the following pieces into the same file in order. Wait until I put in the closing brace of the anonymous namespace in the last piece before compiling.

```cpp
#include "user/runtime/line.hpp"
#include "user/runtime/runtime.hpp"

namespace {
class Shell {
public:
    int run();

private:
    [[nodiscard]] bool execute() const;
    Line               line_;
};
```

The `Line` here is [the line editor we tried on Linux](./02-line.md). I've made it a member of `Shell`. Even though each `Read` gets just one byte back, as long as we keep using the same `Shell`, we can still find the characters we've already typed next time. Remember what we had to keep for the next line after finishing one last time?

Take another look at `after_cr_`. If the terminal sends `\r\n`, we have to hand over a line as soon as we see `\r`. By the time `execute` finishes, we may not have fetched the `\n` that follows yet. Even if a whole program runs between the two calls to `Read`, we still need the `after_cr_` saved by the original `Line` to recognize that line feed.

How come I've already named a function `execute` when I don't even plan to execute commands yet? Because all the outer loop that reads a line needs to ask it is whether we should keep reading. Today we'll have it print a line. Tomorrow we'll replace that with code to start a child process, without having to change anything where the outer loop issues the prompt. Keep writing below the class definition.

```cpp
bool Shell::execute() const {
    if (line_.text()[0] == '\0') {
        return false;
    }
    Print("line: [");
    Print(line_.text());
    Print("]\n");
    return true;
}
```

If you press Enter straight away, `text()[0]` is the terminating zero. For now we'll take that to mean you want to exit. The `false` here tells the outer loop it doesn't have to read any more and the program can finish normally. If you type one space before pressing Enter, that no longer counts as an empty line because the first byte the editor kept is a space. We'll remove this temporary arrangement once we add a proper `exit` in the next article.

## Where the Prompt Belongs Relative to the Loop

Put the following `run` after `execute`. We'll put `Main` here too. As with the `hello` we wrote at Station 6, it's still `UserStart` that ultimately passes the return value of `Main` to `Exit`.

```cpp
int Shell::run() {
    Print("cppos> ");
    for (;;) {
        const long kInput = Read();
        if (kInput < 0) {
            return 1;
        }
        const char kByte = static_cast<char>(kInput);
        switch (line_.push(kByte)) {
        case Edit::kEcho:
            Write(&kByte, 1);
            break;
        case Edit::kErase:
            Print("\b \b");
            break;
        case Edit::kOverflow:
            Print("\nline too long\ncppos> ");
            break;
        case Edit::kReady:
            Print("\n");
            if (!execute()) {
                return 0;
            }
            Print("cppos> ");
            break;
        case Edit::kNone:
            break;
        }
    }
}
}  // namespace

int Main([[maybe_unused]] const char* args) {
    return Shell{}.run();
}
```

I'd like you to read up from the end. `Shell{}.run()` constructs a `Shell` object and uses it to call `run`. Until `run` returns, we're using the same `line_` the whole time. Even if `Read` waits several minutes, we don't start over at the top of `Main`. Only when `run` returns does `Main` pass on the integer it got back. <RefLink :id="1" preview="In C++23 the lifetime of a temporary object normally extends to the end of the full-expression containing it." />

Now look at the `Print` above the `for`. Moving it to the top of the loop to issue a prompt every time we're about to read sounds sensible enough. But we only read one byte per pass. Once you type `h`, you'd get another `"cppos> "` before we read `e` on the next pass. So we print the first prompt outside the loop and subsequent ones only where we've finished dealing with a line.

Follow `kReady` down and you'll see we deliberately put `Print("\n")` for the newline before `execute` too. When the editor takes a carriage return or line feed as the end of a line, it just returns `kReady`. It doesn't echo that byte for us. Forget the newline here and the `hello` you just typed and the `line: [hello]` we print will run together.

There's also a seemingly redundant `kInput < 0`. When the firmware says there's no character, our `poll_console` just leaves the process in `kReading`. The user program never gets the firmware's `-1`. I kept the check here so that if `Read` really does return an error, we can have `shell` return 1 and leave it to `init` to decide what to do. If you move the check to after the conversion to `char`, you'll have to worry about whether you can still test the original negative value the way you intended.

## Booting Up and Trying a Few Keys

```bash
cmake --build build-12 --target run
```

Wait for the OpenSBI boot messages to go by, then type `hello` after `"cppos> "` and press Enter. Next type `exit` on a line and press Enter again. When the third prompt appears, press Enter without typing anything to exit. Here are just the relevant lines from my run. You don't need to type the `cppos>` on the left too.

```text
cppos> hello
line: [hello]
cppos> exit
line: [exit]
cppos>
all processes reaped, free pages: 256
```

The `hello from user` we used to see as soon as we booted at the previous station is missing this time. Look at `execute` again. Where does it ever call `Spawn`? So typing `exit` is no different from typing `hello`. If you've forgotten how to get out, just press Enter at the start of a line. If you've already typed spaces, backspace over all of them first.

You see `hello` twice on the screen. The first time we write it one byte at a time in `kEcho`. Even if all you've typed is `h` and you haven't pressed Enter, you can already see it. Only the second time does `execute` use `Print` to write the whole string in `line_.text()` from the beginning. I deliberately left both in. If every character you type looks right on the screen but one's missing inside the square brackets, we'll know to check what the editor stored.

Start it again. This time we'll type the two letters `a` and `b`, leaving two spaces after each letter. What I saw on the second line this time was `line: [a  b  ]`. Take away that closing square bracket and it's hard to tell how many spaces are still there. We'll use this little experiment again in the next article to check what `write` saves.

## Why Erasing One Character Takes Three Bytes

Type that `hex` from the beginning again and this time press Backspace once. If your terminal handles backspace in the usual way, you'll see the cursor move back one position and the `x` disappear. Add `llo` and we have `hello`. We only wrote `--size_` once inside the editor, so what's that `"\b \b"` doing outside it?

Write `hex` on paper and draw a cursor just to the right of the `x`. The first `\b` moves the cursor to the position of the `x`. The `x` on the paper hasn't disappeared on its own. Now we write a space. The original `x` is finally gone, but the cursor has moved one position to the right along with it. So we need that final `\b` to get back to where we wanted to put the `l`. <RefLink :id="2" preview="The BS terminal control character moves the cursor to the left." />

Just watching the cursor move back and forth on screen, you'd be hard pressed to count how many bytes we actually wrote. Press Enter on an empty line to return to the terminal, then use `tee` below to save a separate copy of the serial output. Just as before, type `hex`, Backspace, `llo`, and Enter, then press Enter once more to exit. Next we'll use `od` to look at the bytes we just wrote to `edit.log` and compare them with the `hello` you saw on screen.

```bash
cd ~/cppos-lab/mine
qemu-system-riscv64 -machine virt -m 128M -smp 1 -bios default \
    -display none -serial stdio -monitor none -nic none -no-reboot \
    -kernel build-12/kernel.elf | tee build-12/edit.log
tail -n 4 build-12/edit.log | od -An -tx1
```

I've pulled out the hexadecimal bytes starting at the prompt below. Your `od` may put sixteen numbers on each line. All we need to find is the sequence `08 20 08`.

```text
63 70 70 6f 73 3e 20 68 65 78 08 20 08 6c 6c 6f 0d 0a
```

Read from left to right. The first seven bytes spell `"cppos> "`, and the `68 65 78` that follows spells `hex`. See how the `78` is still right there in the log? The three bytes that erase it come afterward. Next, `6c 6c 6f` is exactly the `llo` we added. So if you search the log for the whole string `cppos> hello`, you might actually come up empty this time. The result on the screen is the same, but the bytes we sent aren't.

The `0d 0a` at the end is the carriage return and line feed I captured on the output side this time. We only called `Print("\n")` once in `kReady`, yet you see two bytes in the serial output. How many bytes did the keyboard actually send in, then? You can't tell from the output alone. That's why we tried `Line` with known inputs last time.

## Getting the Prompt Back After an Overlong Line

Find the check for `overflow_` inside `line_.push`. When we've just filled all 143 bytes, we can still backspace. But if you type one more printable character, the editor sets `overflow_` to `true` and returns `kNone`. So the cursor stops moving to the right, and pressing Backspace won't move it left either. Only at the end of the line do we get a single `kOverflow`. That branch goes straight to a new line, reports the error, and prints the prompt too.

I filled the array with 143 consecutive copies of `a`, then sent a `b` and a backspace, ending the line with a carriage return and line feed. On the next line I sent just a `c`. Let's skip that long string of `a`s at the beginning and look at the output that follows.

```text
line too long
cppos> c
line: [c]
cppos>
all processes reaped, free pages: 256
```

I certainly don't want you to count out 143 copies of `a` on the screen one at a time. Let's temporarily set the line limit to 4 so you can see a whole line get discarded by typing just five letters. Go back to the terminal and make another copy of the current project in the lab directory. If the directory already exists, pick another name.

```bash
cd ~/cppos-lab
mkdir -p lab
mkdir lab/short-line && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/short-line/
cd ~/cppos-lab/lab/short-line
pwd
```

In the copy, change `kLineLimit` in `user/runtime/line_config.h` to `4`, keeping the original values of `kNameLimit` and `kArgsLimit`. All we want this time is a smaller array for the whole line so we don't have to press so many keys.

```bash
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target run
```

Once you see the prompt, type `abcde` on one line, press Enter, then type `c` on the next. Press Enter to see the result and exit with an empty line as usual. Count the letters on my first line here. How many did it actually display?

```text
cppos> abcd
line too long
cppos> c
line: [c]
cppos>
all processes reaped, free pages: 256
```

You certainly typed an `e` just now. How come it's missing from the serial output? Let's go back to `Line::push`. Before we accepted the fourth letter, `d`, `size_` was 3. Only after writing it did `size_` become 4. So when it came to `e`, `size_ == shell::kLineLimit` was exactly right. We set `overflow_` and returned `kNone` immediately, so `kEcho` never got that letter. Looking only at the screen you might think the `e` got lost along the way. But the `line too long` after you press Enter tells us the editor really did receive that extra byte.

Start it once more. This time press Backspace as soon as you've typed `abcd`, fill the vacant spot with `e`, and press Enter. We hadn't dropped any characters yet when we backspaced this time, so `size_` could go from 4 back to 3, leaving the last position for `e`. See whether the last letter inside the square brackets changes too.

::: warning
Use only `run` in the copy to see what happens. Don't run the original `host.line` with the smaller limit because the test still requires the longest name and arguments to fit exactly. And don't paste too much text into the emulated serial port at once. If a device earlier in the input path can't keep up, the editor won't get the complete input.
:::

Exit with an empty line and restore `kLineLimit` in the copy to `kNameLimit + 1 + kArgsLimit`. Rebuild, then type `cd ~/cppos-lab/mine` to return to the project you wrote by hand. Now as long as the line isn't too long, `execute` gets the complete string every time we press Enter. In the next article we'll [give shell a working help and exit](./05-command.md) and try looking up a program in the in-memory directory using the `hello` you type.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="cppreference" title="Lifetime: temporary object lifetime" url="https://en.cppreference.com/w/cpp/language/lifetime.html" />
<ReferenceItem :id="2" author="Linux man-pages" title="console_codes: console escape and control sequences" url="https://man7.org/linux/man-pages/man4/console_codes.4.html" />
</ReferenceCard>
