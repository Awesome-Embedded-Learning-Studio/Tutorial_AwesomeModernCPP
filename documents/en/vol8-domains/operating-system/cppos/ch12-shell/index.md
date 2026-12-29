---
title: "Station 12: Writing Our Own Shell"
description: "We'll type commands after cppos>, have init start shell, wait for the foreground process to exit before reading the next line, and finally let the test script take over the keyboard."
chapter: 12
order: 0
sidebar_order: 12
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
translation:
  source: documents/vol8-domains/operating-system/cppos/ch12-shell/index.md
  source_hash: 23fe0ebd8b6aac39f12187f50021077c529d3298335adb948cf6d659988d0395
  translated_at: '2026-12-29T06:20:21+00:00'
  engine: anthropic
  token_count: 607
---

# Station 12: Writing Our Own Shell

We [wrote a file at the previous station](../ch11-files/index.md) and even had `cat` read it out for us. But if you wanted to change the message, you had to edit `parent.cpp`, rebuild the kernel, and boot again. I prefer the way we usually type commands in a terminal. We can wait until we've booted to decide what to put in the file.

```text
cppos> write probe keep
cppos> cat probe
keep
cppos> exit
all processes reaped, free pages: 256
```

The `cppos>` here comes from a program we wrote. Give it a line of text and it looks up the corresponding program and runs it. We call a program that interprets commands like this a shell.

<ChapterNav variant="sub">
  <ChapterLink href="01-read">Which Process Gets the K You Type</ChapterLink>
  <ChapterLink href="02-line">Backspacing Over a Typo</ChapterLink>
  <ChapterLink href="03-init">Why We Don't Start shell Directly at Boot</ChapterLink>
  <ChapterLink href="04-prompt">Keeping cppos> on Screen While We Wait for a Line</ChapterLink>
  <ChapterLink href="05-command">Why help Works Even Though It's Missing from the Directory</ChapterLink>
  <ChapterLink href="06-status">Where That 1 Went When the Child Finished</ChapterLink>
  <ChapterLink href="07-console-test">Having a Script Wait for the Prompt and Type the Next Command</ChapterLink>
</ChapterNav>

## From One Byte to a Command

Don't rush to type `hello`. Right now we can't even read the first `h`. We'll [have Read wait for a byte from the serial port](./01-read.md) and give it [a line editor that handles Backspace](./02-line.md). That way you won't have to reboot just because you mistyped a letter.

We used to run `parent` as soon as we booted. Now I'd like you to [have init start shell](./03-init.md), then we'll add [a prompt and echo](./04-prompt.md) to `shell`. At that point you can type a line yourself and see exactly what it received.

Next we'll [have shell handle help and exit itself](./05-command.md) and look up the other names in the in-memory directory as before. Only once [the child hands back its exit code](./06-status.md) will we ask you to type another line.

I'd also like to fill all eight writable file slots and see whether we can create a ninth file. It'd be a nuisance to type that many lines yourself every time we boot, so let's [have a serial console script type the commands for us](./07-console-test.md). If we get an error writing file number nine, can you still read the `keep` we put in `probe` at the beginning?

## Where to Pick Up the Code

Keep using `~/cppos-lab/mine` and put this build in `build-12`. We'll stick with C++23 and keep the experimental copies in `~/cppos-lab/lab/`. The reference code is in `ch11-files` and `ch12-shell` under `~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/`.

If typing commands by hand works just fine but the automated test keeps waiting for a prompt that's already on the screen, we'll start our investigation in the last article with the bytes the firmware prints.

We can handle error codes that programs return themselves now. But what if a program accesses an address it shouldn't before it gets a chance to return? At the next station we'll try to find out [what happens to the other programs when one goes wrong](../ch13-isolation/index.md).
