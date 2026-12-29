---
title: "Why help Works Even Though It's Missing from the Directory"
description: "We'll have the shell separate command names from arguments, write two builtins ourselves, and try a file with the same name and an invalid program to see who actually handles each name."
chapter: 12
order: 5
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/operating-system/cppos/ch12-shell/05-command.md
  source_hash: 61aa90cfca530f2336c95c18e48cab6c92dc0e067ec4c36d3cc8d9d518d35da5
  translated_at: '2026-12-29T06:21:54+00:00'
  engine: anthropic
  token_count: 2704
---

# Why help Works Even Though It's Missing from the Directory

[Last time we got our keystrokes through](./04-prompt.md), but typing `exit` gave us `line: [exit]` and you still had to press Enter once more to leave. I'd like to turn that around. Press Enter on an empty line and we'll keep waiting for the next one. Only when you actually type `exit` will we exit.

Remember how we wrote `cat` and `write`? Suppose we followed the same pattern, added an `exit.cpp` in `user/commands`, had its `Main` return 0, and called `Spawn("exit")` when you typed `exit`. Whose exit code would that zero be?

The new child really has exited, but the original `shell` waiting in `Wait` gets zero and promptly prints another `"cppos> "` for you. We've gone to all that trouble and the program that was supposed to exit is still there. I'll have `shell` recognize `exit` itself and end its own command loop directly. A command handled by the command interpreter itself like this is called a builtin. You'll see the word builtin in the Bash manual too. <RefLink :id="1" preview="Bash builtins run in the shell itself, and exit leaves the current shell." />

## Finding the Name in a Line of Text

Back to the terminal. If you're still at the `"cppos> "` from last time, press Enter on an empty line to get out. Once we've made the changes in this article, you won't be able to exit with an empty line anymore.

```bash
cd ~/cppos-lab/mine
```

This time leave the `Line` we just wrote alone. Look farther up for `Command::parse`. We used it at Station 11 when `write` received a filename and some text. Now I'd like to give it the entire line. See what we get.

```text
  write  note a  b
```

Move your finger along from the two spaces at the beginning. The first `while (*text == ' ')` skips the spaces and leaves the pointer at `w`. Next we write the five letters from `w` through `e` into `name_` and add the terminating zero. At the spaces after `write`, we move ahead another two positions to `n`. That's where `args_` points.

Remember why we went out of our way to keep the spaces between two letters last time? Because `Command` only separates the first name from the whole stretch of text that follows. `args_` still points to `note a  b`, both spaces in the middle included. Once `write` starts running, it uses its own `Command` to split that up again. Only this time is the name we get `note`, and the remaining `a  b` is the text.

If you type only `hello` with no arguments after it, `args_` points to the zero at the end of the line. What if you don't even type `hello`? `parse` can still give us `true`. We just get an empty name. But if the name is longer than 15 bytes or the arguments after it exceed 127 bytes, `parse` gives us `false`. I'd like empty lines to pass quietly and only bother you when the name or arguments are too long.

## Replacing the Temporary Function That Printed Square Brackets

This time we'll only touch `user/system/shell.cpp`. Find the existing declaration of `execute` inside `Shell` and add a declaration of `run_child` below it. Here's the class definition after the change. Leave the headers and `namespace {` above it as they were.

```cpp
class Shell {
public:
    int run();

private:
    [[nodiscard]] bool execute() const;
    static void        run_child(const Command& command);
    Line               line_;
};
```

Replace the entire `Shell::execute` that used to print `line: [` with the following function. Keep `Shell::run()` below it, which handles `Read` and echo, and `Main` just as they are.

```cpp
bool Shell::execute() const {
    Command command{};
    if (!command.parse(line_.text())) {
        Print("name or arguments too long\n");
    } else if (command.matches("exit")) {
        return false;
    } else if (command.matches("help")) {
        Print("help hello ps mem ls cat NAME write NAME TEXT test exit\n");
    } else if (!command.empty()) {
        run_child(command);
    }
    return true;
}
```

Put your finger on the final `return true` and work through the preceding conditions one by one. Which case never gets here? Only when the name is exactly `exit` do we return `false`. Only then does the `if (!execute())` we wrote in `run` last time get a chance to let `shell` return zero normally. The `init` waiting outside can then exit too.

It's easy to read that `true` backward. For example, `parse` has already told us the arguments are too long, and here I am having `execute` return `true` anyway. That's because the outer loop asked whether to read another line, not whether the last command succeeded. If we wrote `return false` at the error message too, one extra letter in a name would end the entire command interpreter.

We certainly could write a separate program to print `help`. I put it here to save myself some trouble. We haven't made a place to register help text for each program, so what `help` prints is the string we just wrote. It won't automatically stay in sync with the directory. If you add a program to the build script later and forget to add its name here, you can still use that name to start it.

Will `matches` take `helpful` for `help` too? Go back to `line.hpp` and look at the final `return name_[index] == word[index];`. The first four letters do all match, but at index 4 the `helpful` you typed still has an `f` while `help` has reached its terminating `\0`, so the comparison fails. Leave off the `p` and the difference will show up where the string ends too.

## Who Looks Up the Other Names

Write the following function between the closing brace of `Shell` and `Shell::execute`. I'll have it wait for the child to exit but hold off on printing the exit code for now. We'll come back and change it [when we cover exit codes in the next article](./06-status.md).

```cpp
void Shell::run_child(const Command& command) {
    const long kPid = Spawn(command.name(), command.args());
    if (kPid < 0) {
        Print("unknown command or spawn failed\n");
        return;
    }
    Wait(kPid);
}
```

We only passed a name and an argument string. We didn't ask where in memory the instructions for `hello` live. Look at `Kernel::spawn`. The kernel uses the current process's `space.string` to fetch the two strings and store them in its own `name` and `arguments`. It can then use the image found by `files_.find(name)` to ask the process table to create a child. Even if the supplied name has never been registered, we don't need to fetch a separate copy of the directory and walk through it in user mode.

I rather like the way we originally wrote `Command` here. The name has its own little array, but `args_` borrows the stretch of text inside `line_` that we haven't touched. Since we call `run_child` directly in `execute`, both `command` and `line_` are still right where we left them. By the time `Spawn` returns successfully, the kernel has finished preparing the child's arguments. We don't have to hand the child that pointer from the parent as is, and the child would have no reason to recognize it in its own address space anyway.

::: warning
Don't stash `command.args()` in a global variable somewhere and wait until the next `Read` has finished to use it. That's a pointer into `line_`, and we're already writing new contents into the same array. If you want to add command history someday, you'll have to save a separate copy of the bytes you want to keep while this line is still valid.
:::

## Using Process IDs to See Whether We Created a Process

```bash
cd ~/cppos-lab/mine
cmake --build build-12 --target run
```

After rebooting, type just one line with `help` and one with `ps`. Don't run anything else in between. I'd like to compare the ID `ps` gets with yours.

```text
cppos> help
help hello ps mem ls cat NAME write NAME TEXT test exit
cppos> ps
pid state name
1 waiting init
2 waiting shell
3 running ps
```

We worked out where IDs 1 and 2 came from earlier at this station [when we had `init` start `shell`](./03-init.md). The first process at boot, `init`, took ID 1, and the `shell` it created right afterward is process 2. Now, you've already run `help` once. If it had started a new process like `ps`, wouldn't ID 3 have been used up? It's still `ps` that gets 3, which fits the `Print` we just wrote. `shell` printed the help text itself. We didn't create a separate process for it.

Now look at `2 waiting shell`. Where did the `reading` we worked so hard to add in the first article go? `shell` really was reading all that time, but once we pressed Enter, `Read` had already handed back the byte. Now it's created `ps` and is sitting in `Wait(kPid)` waiting for the child's exit code. Naturally, if you look while `ps` is printing the process table, you won't see `shell` waiting for the keyboard.

## Saving a File Also Called help

Remember [the experiment at the previous station where we had the parent try to overwrite hello](../ch11-files/06-read-only.md)? We had `parent` start `write` and pass it `hello denied`. The in-memory directory wouldn't let us overwrite the original program, and `parent` got the exit code of 1 it was hoping for. The `help` you just typed works too. Can I use it as a filename? Let's keep going in the same QEMU session and type the following lines.

```text
cppos> write help saved
cppos> help
help hello ps mem ls cat NAME write NAME TEXT test exit
cppos> cat help
saved
cppos> helpful
unknown command or spawn failed
cppos> ls
busy cat hello init ls mark mem ps shell test write help
```

It really did let us write `help`. The things we mounted at boot were programs like `hello` and `ls`. `help` only appeared in a check in `execute`. The original directory didn't have that name at all. Notice the last name in `ls`. The data file we just wrote comes after `write`. If you reboot and type `ls` right away, before we've had a chance to create this file, the list ends with just `write` again.

So which one do we look up when you type `help`? Let's look in `execute`. As soon as the command name matches, `shell` prints the help itself and we never get as far as the later call to `run_child`. But when you type `cat help`, the command name is now `cat`, and the `help` after it goes to the child in the arguments. Only when `cat` calls `Load` do we look up the file we just stored `saved` in.

Go on and type `help x`. On my end that still printed the help. That's because `matches` compares just the command name, and we haven't made any rule against arguments for builtins. So `exit x` will get you out too. The `x` after it never comes into play. If you want to try it, save that for the end so we don't lose the file we just wrote when we shut down.

## Checking Whether the Spaces Survived

```text
cppos> write note a  b
cppos> cat note
a  b
cppos> note
unknown command or spawn failed
cppos> cat note extra
usage: cat NAME
```

Count the spaces between `a` and `b`. I still have two. The outer `Command` sent `note a  b` to `write`, and `write` took only the `note` at the beginning and saved the rest by byte count. If we'd stored every word as a separate string and joined adjacent words back together with a single space, you'd be one space short.

`cat note` clearly read the contents, so how come typing `note` on its own gives us `unknown command or spawn failed`? Look in `RamFs::find`. Once we find a file we can get its bytes and length. But we're trying to create a process, so we still have to load those bytes as an ELF file. `a  b` certainly isn't a user program we can load. Right now `Spawn` just gives us a negative number. That alone doesn't tell you whether we couldn't find the name or couldn't load the program. That's why I made the error message a little longer.

By the time you see the final `usage: cat NAME`, we've successfully started `cat`. It was `cat` itself that picked out `extra` when it parsed `note extra` again, noticed there was an argument besides the filename, and showed you the usage message.

## One More Letter Changes Where the Error Comes From

I'd like you to count process IDs with me one more time. End that run with `exit`, return to the terminal, and type `cmake --build build-12 --target run` to boot again. This time feel free to press Enter on a few empty lines or try typing just a few spaces and then pressing Enter. Once you see a fresh prompt, type the alphabet from `a` through `o`, then add the final `p` on the next line.

```text
cppos> abcdefghijklmno
unknown command or spawn failed
cppos> abcdefghijklmnop
name or arguments too long
```

See, we deliberately chose two program names we've never written, yet the errors come from different places. From `a` through `o` we typed exactly fifteen letters, so `Command::parse` filled the name array with the addition of the terminating zero. Then `run_child` really did call `Spawn`, but the program wasn't in the directory. When you add a `p`, the entire line still takes just 16 bytes, nowhere near the limit of 143, so `Line` hands over `kReady` as usual. But `parse` already returns `false` as it's about to put in the `p`. We never look in the directory at all.

Try typing a few more lines. This time I've left two spaces after `write` and put a pair of double quotes around the text. When you run commands in a terminal, double quotes often let you treat text containing spaces as a single argument. Will our `Command` do that too?

```text
cppos> write  x "a b"
cppos> cat x
"a b"
cppos> write x
usage: write NAME TEXT
cppos> cat x
"a b"
cppos> ps
pid state name
1 waiting init
2 waiting shell
7 running ps
```

This time the answer's right in the output of `cat`. We saved the double quotes too. Both rounds of parsing used only spaces as separators and gave double quotes no special meaning. By the time `write` got the text, the quotes had become bytes to save right along with `a` and `b`. If all you want to save is `a b` without the quotes, just type `write x a b` in this shell.

The second `write` got just the filename, so we saw the usage message again and the `cat` that followed still read the original contents. Don't be too quick to credit the kernel for protecting the old contents here. Open `user/commands/write.cpp`. This time `file.args_size()` is zero and the program has already returned before calling `Save`. We didn't get as far as we did at the previous station when we actually made the kernel reject a write.

Now let's count again. Empty lines never reached the `run_child` that creates a child. The fifteen-letter name didn't result in a successful creation, and the sixteen-letter name didn't even get through `parse`. But the two calls to `write` and two to `cat` that followed all created processes. Even the one that just printed a usage message used up an ID. So the final `ps` got 7. Take another look at the spot where we printed that usage message. There's clearly a `return 1;` right after the `Print`, so how come the serial output didn't tell us about that 1?

Type `exit` to get back to the terminal. In the next article we'll [print the number Wait hands back](./06-status.md).

<ReferenceCard title="References">
<ReferenceItem :id="1" author="GNU Project" title="Bash Reference Manual: Shell Builtin Commands" url="https://www.gnu.org/software/bash/manual/bash.html#Shell-Builtin-Commands" />
</ReferenceCard>
