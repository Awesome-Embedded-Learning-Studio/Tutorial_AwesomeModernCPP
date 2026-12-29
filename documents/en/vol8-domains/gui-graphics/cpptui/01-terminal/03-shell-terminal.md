---
title: "03 · After You Press Enter, Who Runs the Program and Who Displays the Text"
chapter: 1
order: 3
description: "Bash and a C++ program can both write the same line. Pipe the output of one of them to another command and see whose output the terminal actually receives."
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
prerequisites: ["02 · From an Empty Directory to One Line of Channel Status"]
related: ["04 · Why Updating a Number in Place with Carriage Return Leaves Two Extra Characters"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/01-terminal/03-shell-terminal.md
  source_hash: 89c9a185699ef826afd4d20a089faa061cdcea6d4a1ddbeea6ebe8e98184742f
  translated_at: '2026-12-29T06:04:38+00:00'
  engine: anthropic
  token_count: 1115
---

# 03 · After You Press Enter, Who Runs the Program and Who Displays the Text

Run [our program from last time](./02-first-line.md) again. Leave the window open. I'd like you to find a few things in it.

```bash
cd ~/my-tui
c++ main.cpp -o tui
./tui
```

You can see `通道  3/4` (Channels 3/4) and the `./tui` you typed. Look a little farther down and there's a prompt waiting for your next command.

Which line in `main` printed that last prompt?

## Who else is in the window

Search all of `main.cpp` and you'll find just one line with `std::cout`. Type `./tui` several times in a row and the program starts afresh each time, runs, and exits. But the program waiting to read your next command has been there all along. It's called a **shell**, or command interpreter. I usually use zsh, though we'll ask Bash to run a script below. You don't have to switch your usual shell to follow along.

When you press Enter, the interactive shell reads the command `./tui` and asks the operating system to run `tui` in the current directory. We're running it in the foreground this time, so the shell waits for it to finish before showing another prompt. Once `tui` starts reading the keyboard itself, the characters you type can go to `tui` for processing. Otherwise, imagine typing `ls` in a terminal editor and getting a directory listing in the middle of writing an article!

So why do “open a terminal” and “open Bash” sound like the same thing?

Take a look at this [Teletype ASR 33](https://www.computerhistory.org/collections/catalog/search-catalog/object-102752152-teletype-asr-33-terminal/search/featured-page:discovery-wall/) in the Computer History Museum's collection. It has a keyboard and a roll of paper behind the printing mechanism. You could type at this end and send characters to the computer at the other end. The characters it sent back could be printed on the paper. The device sitting in front of the user was the **terminal**. As for what the computer at the other end did with `ls`, you won't find the code for that in the teletype.

Today the window we open on a graphical desktop usually belongs to a **terminal emulator**. It passes keyboard input along, draws the text it receives on the screen, and often starts a shell for you when it opens. No wonder they feel like one program in everyday use.

## Which of the two channel lines did C++ write

Keep `main.cpp` and create [observe.sh](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch01-terminal/observe.sh) beside it. I've deliberately put `./tui` in there twice. Count how many lines with `通道` you see in the end.

```bash
#!/usr/bin/env bash
set -eu
printf '通道  3/4\n'
./tui
./tui | od -An -tx1
```

The first line specifies which interpreter to use if we execute the script directly. Here we're explicitly asking Bash to read it, so we don't need to give the file execute permission:

```bash
bash observe.sh
```

![Running bash observe.sh displays two lines of `通道  3/4` in the terminal, followed by a row of hexadecimal bytes](../images/terminal/shell.png)

Two channel lines for two runs of `./tui`? Hang on, there's a [`printf`](https://www.gnu.org/software/bash/manual/html_node/Bash-Builtins.html) in that script, too. Temporarily change its `3/4` to `1/4`, save, and type `bash observe.sh` again. No need to recompile this time. Just see which line changes.

Bash wrote the first line with its `printf` builtin. Only the second came from `./tui`. The last time Bash ran `./tui`, it put a [pipe](https://www.gnu.org/software/bash/manual/html_node/Pipelines.html) between it and `od`. That's the `|` in the middle of the command. This time every byte `tui` wrote to standard output went to the standard input of `od`. The standard output of `od` was still connected to the terminal, which explains that third line.

## What to send the terminal to draw `通`

Try typing the last line of the script on its own at the command line. `od` lists data in a format you specify. `-An` omits the address at the start of each line, and `-tx1` displays the data in hexadecimal, one byte at a time.

```bash
./tui | od -An -tx1
```

```text
 e9 80 9a e9 81 93 20 20 33 2f 34 0a
```

Reading from left to right, `e9 80 9a` is the UTF-8 encoding of `通`, and `e9 81 93` encodes `道`. The two `20` bytes that follow are the two spaces we deliberately left in the string. `33 2f 34` spells `3/4`, and there's a final `0a` for `\n`. That's 12 bytes in all.

Which of those bytes specifies the font or point size for `通`? Increase the terminal's font size, run the command again, and see whether any of the 12 bytes change. To check whether the two programs really do write the same thing, restore `3/4` in the script, then try `printf '通道  3/4\n' | od -An -tx1` on its own.

When I'm writing a UI, I like to keep two windows side by side, one showing the screen and the other the bytes the program sent. In a moment you'll see digits printed clear as day on the screen that we never wrote in the source.

::: warning A pipe also affects how you interpret the result
In the script, `set -u` reports an error when expanding an unset ordinary variable. `-e` makes the script exit when many kinds of commands fail, but there are exceptions. For instance, we haven't enabled `pipefail` here, so the exit status of the whole pipeline on the last line defaults to that of the final `od`. Its success alone doesn't tell us that `tui` exited normally, too.
:::

Still have that photo of the teletype open? Find RETURN on the keyboard, then LINE FEED. Let's see [what stays on the screen when we use carriage return and line feed separately](./04-carriage-return.md).
