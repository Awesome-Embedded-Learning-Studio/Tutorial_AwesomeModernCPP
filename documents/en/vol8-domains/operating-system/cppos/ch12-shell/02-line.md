---
title: "Backspacing Over a Typo"
description: "We'll try a line editor one byte at a time on Linux, put backspace, CR/LF, and overlong line handling into Line, and pair it with our existing Command."
chapter: 12
order: 2
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch12-shell/02-line.md
  source_hash: f2021d41d1e7d61f4859dab90fd9f80c9d61d8cb4b781d28567df37a7f3c9ddd
  translated_at: '2026-12-29T06:15:58+00:00'
  engine: anthropic
  token_count: 2646
---

# Backspacing Over a Typo

I meant to type `hello`, but somehow I'd got as far as `hex`. When you mistype a letter in a terminal, you've probably already hit Backspace once and filled in `llo` by now. But [the `Read` we wrote last time](./01-read.md) hands back only one byte per call. By the time you read the backspace, you've long since read past that `x`. Where do we go to find it?

We need somewhere to keep the characters you type. Until you press Enter, we can keep adding characters at the end or go back and fix that typo. Only when you actually press Enter will we hand the whole line to the `Command` we used when we wrote `write` last time to separate the name from the arguments.

Watching the cursor move back one position, can you tell what number the terminal sent for Backspace? How many bytes do you get from one press of Enter? I'm going to feed the editor a string of bytes we choose ourselves in the terminal and have it tell us what it plans to do after each byte it reads.

## How Much Room to Leave for a Line

Go back to `mine` and open `user/runtime/line_config.h`. Leave the `one-key` copy we used for the `K` experiment last time where it is. We can try out line editing with just our native C++23 compiler. We don't even have to start QEMU.

```bash
cd ~/cppos-lab/mine
```

You'll see that `namespace shell` already has `kNameLimit` and `kArgsLimit`. We'll add two lines below them and count one space between the command name and its arguments too. Keep all the original headers and compare the whole namespace with this when you're done.

```cpp
namespace shell {
inline constexpr size_t kNameLimit = fs::kNameSize - 1;
inline constexpr size_t kArgsLimit = process::kArgumentSize - 1;
inline constexpr size_t kLineLimit = kNameLimit + 1 + kArgsLimit;
inline constexpr char   kDelete    = '\x7f';
}
```

Open `kernel/fs/fs_config.h` and note the value of `kNameSize`. We left 16 bytes for a name. Now look up `kArgumentSize` in `kernel/process/process_config.h`. We left 128 bytes for arguments. Both have to spare one position for the zero at the end of the string, so the name can take 15 bytes and the arguments 127. Add the space in between and we'll accept a line of up to 143 bytes.

What if you like typing a few extra spaces before the name? We'll skip them when we parse the name, but right now we still have to read them in for real. If both the name and the arguments are at their limits, just one extra space at the start makes the line too long. Does keeping the whole line short enough mean we're in the clear, then? Try typing sixteen letters in a row and pressing Enter. You've used just sixteen bytes, but there's no separating space in the middle, and the name alone is one byte over the limit.

I handle an overlong name separately from an overlong line because before you hit Enter, you still have time to backspace from sixteen letters to fifteen. But if we couldn't fit the whole line, we've already lost the characters at the end. We'd rather wait until you press Enter and ask you to try again than let the part we managed to keep happen to form a command we can execute.

## Handling Backspace in the Array and on the Screen

Open `user/runtime/line.hpp` and add `#include <stdint.h>` below the existing include of `<stddef.h>`. Leave the `Command` we wrote at the previous station as it is. We'll add an enum after its `};`.

```cpp
enum class Edit : uint8_t {
    kNone,
    kEcho,
    kErase,
    kReady,
    kOverflow,
};
```

Try it with the `hex` we mistyped just now. Press Backspace once and all we want left in the array is `he`, yet the `x` is still on the screen. If I made the editor call `Write` directly to erase it, we'd have to provide a working system call for the class when we try it in the terminal in a moment. All the editor needs to do here is return `kErase`. It's already removed one character from the line. We'll deal with erasing the character on the screen when we write the prompt.

Add a displayable character to the array and the editor uses `kEcho` to ask the surrounding program to display it as is. But what if you hit Backspace on an empty line? There's nothing left in the array to remove, and you don't want the cursor backing up into `cppos>` either, so the editor just returns `kNone`. Only at the end of the line do we use `kReady` to say there's a line to pick up, or `kOverflow` to tell the surrounding program to discard the whole line.

Here's the entire class we'll put after the enum. You can read up from `private` at the end. Besides the array holding the characters, what values will we need the next time we call `push`?

```cpp
class Line {
public:
    Edit push(char byte) {
        const bool kSkip = after_cr_ && byte == '\n';
        after_cr_        = byte == '\r';
        if (kSkip) {
            return Edit::kNone;
        }
        if (byte == '\r' || byte == '\n') {
            const Edit kResult = overflow_ ? Edit::kOverflow : Edit::kReady;
            text_[size_]       = '\0';
            size_              = 0;
            overflow_          = false;
            return kResult;
        }
        if (overflow_) {
            return Edit::kNone;
        }
        if ((byte == '\b' || byte == shell::kDelete) && size_ > 0) {
            --size_;
            return Edit::kErase;
        }
        if (byte < ' ' || byte > '~') {
            return Edit::kNone;
        }
        if (size_ == shell::kLineLimit) {
            overflow_ = true;
            return Edit::kNone;
        }
        text_[size_++] = byte;
        return Edit::kEcho;
    }

    [[nodiscard]] const char* text() const { return text_; }

private:
    char   text_[shell::kLineLimit + 1]{};
    size_t size_     = 0;
    bool   overflow_ = false;
    bool   after_cr_ = false;
};
```

Let's walk through the example from the beginning. By the time you've typed `hex`, `size_` has reached 3 and the array holds `h`, `e`, and `x` starting at index 0. Now whether you send `\b` or `0x7f`, we can subtract one from `size_` since it's greater than zero. But look farther down. Which statement clears the old `x` to zero?

We haven't touched the `x` in the array at all. The recorded length is now 2, so the `l` you type next goes right into index 2, overwriting the `x`. If you backspace once and press Enter, we'll put a `\0` at index 2. That way `Command` reaches the end as soon as it's read `he`, and whatever's left after that doesn't matter.

What happens when we hit Backspace on an empty line? Try substituting zero for `size_`. The condition for subtracting one is false, and `\b` is below space while `0x7f` is above `~`, so both return `kNone` at the check for printable characters. Apart from backspace, carriage return, and line feed, which we handle separately, we only accept printable ASCII bytes from space through `~`. If you want to support Chinese later, deleting one character won't be as simple as subtracting one byte. <RefLink :id="1" preview="C++23 character escape sequences, including backspace, carriage return, line feed, and hexadecimal escapes." />

## Two Line Endings from One Press of Enter

Look at the start of `push` again. Here `\r` is carriage return (CR), and `\n` is the line feed (LF) we normally use for a newline. Your terminal might send just `\r`, a script might send only `\n`, and sometimes the two bytes arrive together as `\r\n` (CRLF). Whichever we get, we only want to hand over one line.

If I waited for the next byte to pair up with every `\r`, we'd be in trouble with a terminal that sends just `\r`. You've typed `hello` and pressed Enter, so naturally you're waiting for the result. Meanwhile we're waiting for you to type one more character. Neither side is going to budge. So we have to hand over the line as soon as we see `\r` and just remember that we saw a carriage return.

Walk through `\r\n\n`. On receiving `\r` we set `after_cr_` to `true` and hand `kReady` straight to the caller. When the `\n` immediately after it comes in, `kSkip` still uses the `true` left over from last time, so we skip that line feed. But read a little farther down. Before returning, we've already set `after_cr_` to `false`. One more `\n` and we have to hand over a new, empty line.

If you reverse the first two statements, the `\n` we just received obviously doesn't equal `\r`, so the `true` from last time disappears immediately. That would give us an extra empty line every time the terminal sent CRLF. Later when you write the command loop, you'll need to keep using the same `Line`. If you construct a fresh object every time you hand over a line, the `after_cr_` you just saved goes away with it.

## Having Linux Type Some Awkward Bytes for Us

Create `edit-line.cpp` in `~/cppos-lab/lab/`. We'll use `std::printf` and `std::string_view` below only on Linux. Don't put this little program on the list of files to compile for RISC-V.

```bash
cd ~/cppos-lab/lab
```

```cpp
#include "user/runtime/line.hpp"
#include <cstdio>
#include <string_view>

int main() {
    Line line;
    for (char byte : std::string_view{"hex\bllo\r\n\nx\x7fZ\n"}) {
        switch (line.push(byte)) {
        case Edit::kEcho: std::printf("echo %c\n", byte); break;
        case Edit::kErase: std::puts("erase"); break;
        case Edit::kNone: std::puts("ignore"); break;
        case Edit::kReady: std::printf("ready [%s]\n", line.text()); break;
        case Edit::kOverflow: std::puts("overflow"); break;
        }
    }
}
```

```bash
clang++ -std=c++23 -I../mine edit-line.cpp -o edit-line
./edit-line
```

```text
echo h
echo e
echo x
erase
echo l
echo l
echo o
ready [hello]
ignore
ready []
echo x
erase
echo Z
ready [Z]
```

What I'd most like you to look at is the `ignore` below `ready [hello]`. The carriage return already handed over the line, the line feed that followed printed only `ignore`, and it took one more line feed before we saw `ready []`. The `x` at the end is followed by `\x7f`, which took one character back just like the `\b` near the beginning.

::: warning
Wait until you get `kReady` to fetch `text()`, and finish using its contents before the next call to `push`. We clear `size_` so we can start writing at the beginning next time. We haven't saved a separate copy of the array for you. If all you keep is a pointer and you wait until you've read the entire next line to parse it, you're quite likely looking at the contents of that next line already.
:::

## Backspace Still Works at the Limit, but One Byte Over Means Starting Again

Let's go back to `mine` and add editor tests to the `host.line` from last time. The new `test/line.cpp` keeps the original `check_fields` and adds `check_editing` and `check_limits`. If you've added tests of your own, merge the changes using the output of `diff`. Don't let the `cp` below overwrite them. If you haven't made any other changes, just copy over the new line editing test.

```bash
cd ~/cppos-lab/mine
ref="$HOME/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch12-shell"
diff -u test/line.cpp "$ref/test/line.cpp"
cp -i "$ref/test/line.cpp" test/line.cpp
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target host_line
ctest --test-dir build-12 -R '^host\.line$' --output-on-failure
```

When the files differ, `diff` exits with code 1. Compare the changes before deciding whether to copy. If you've already merged them yourself, answer `n` when `cp -i` asks whether to overwrite. I deliberately built only `host_line` because we can test by handing bytes straight to `push` on Linux. There's no need to build a separate user program that reads the serial port.

> If you're using an older version of the project and CTest reports `Not Run` even though you built `host_line`, compare the two test configurations from `mine`:
>
> ```bash
> diff -u test/CMakeLists.txt "$ref/test/CMakeLists.txt"
> ```
>
> Find the `foreach(suite IN ITEMS ...)` loop. Since Station 7 we've passed `hello.elf` only to `host.process`. For the other tests, `add_test(NAME host.${suite} COMMAND host_${suite})` is enough. If you're still passing that file to every test, merge the test registration code from the new version, then repeat the configure, build, and single-test run above.

Once you see `host.line` pass, look at the loop at the end of `check_limits`. We've already filled the line with 143 copies of `a`. If a backspace came in now, `push` would have subtracted one before even getting to the capacity check. But the test goes out of its way to add one more `a`. Only then does `overflow_` become `true`.

Look at the backspace and `b` that follow. Both get `kNone`. Since we've already dropped a byte, the entire line is a write-off. At `\r` we have to return `kOverflow` and still skip the `\n` immediately afterward. I particularly like that last `c`. Even once we get `kReady`, we have to check that the contents consist of just `c`. If you put the `overflow_` check before the one for the end of the line, we'd skip even the carriage return and nothing you typed afterward would ever get us back.

## Making the Mistake We Just Guessed At

Since we can run `host.line` on Linux, it's just the thing for testing our guess about swapping those two lines. I don't want to leave deliberately broken code in the original project. Set the copy from the previous article aside and make another just for testing line editing. If you've used the directory before, give it another name.

```bash
cd ~/cppos-lab
mkdir lab/line-cr && cp -R mine/{CMakeLists.txt,base,boot,cmake,kernel,scripts,test,user} lab/line-cr/
cd ~/cppos-lab/lab/line-cr
pwd
```

Change the first two statements of `push` to the following and leave the `if (kSkip)` that follows right where it was. We've only reversed the order of the two assignments. We haven't changed the test input.

```cpp
        after_cr_ = byte == '\r';
        const bool kSkip = after_cr_ && byte == '\n';
```

```bash
cmake -S . -B build-12 -G Ninja -DBUILD_TESTING=ON
cmake --build build-12 --target host_line
ctest --test-dir build-12 -R '^host\.line$' --output-on-failure
```

This time I saw `check failed in void (anonymous namespace)::check_editing()` at line 25 of `test/line.cpp`. If you've added checks of your own, the reported line number may differ a little. Look two lines up from `Check(line.push('\n') == Edit::kNone);`. The carriage return handed over the entire line and the contents really did consist of a single `a`. It was the line feed immediately afterward that went wrong.

On paper, put `\n` in `byte`. Now the first statement sets `after_cr_` to `false`. How can the second possibly get `true`? If you put in `\r`, the first half of the condition holds, but how can it also be a line feed? What we meant to compare was two successive bytes. Now both comparisons use the byte that just came in.

Look in the middle of `check_limits` too. There's another input deliberately designed to make `parse` fail. We put a space between the name `a` and 128 copies of `b`, so the whole line comes to only 130 bytes. The editor agreed to echo every byte and handed over the string normally at the end of the line. But we only have 128 bytes in the argument area for the child. Once we've put all those `b`s in, where do we add the zero? If we made `push` do this check too, we'd have to guess as we took in characters whether the user was going to back up and change the earlier spaces. It's simpler to leave the splitting to `parse` once the whole line is in.

Swap the two statements back to match the original `Line`, rebuild `host_line`, and run that test again. Once you've confirmed it passes, type `cd ~/cppos-lab/mine` to return to the original project. But QEMU is still running our old `parent` at boot. In the next article we'll [change the first user program to init](./03-init.md) and have it start the program that will eventually read our commands.

<ReferenceCard title="References">
<ReferenceItem :id="1" author="cppreference" title="Escape sequences" url="https://en.cppreference.com/w/cpp/language/escape.html" />
</ReferenceCard>
