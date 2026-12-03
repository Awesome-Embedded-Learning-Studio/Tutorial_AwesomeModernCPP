---
title: "GDB and LLDB"
description: "Two broken little programs take you through GDB from the ground up: building with -g, conditional breakpoints, looking at variables, catching return values with finish, digging a crash's call stack out with bt and frame, and where LLDB sits and how its commands map over"
chapter: 7
order: 1
tags:
  - host
  - cpp-modern
  - intermediate
  - 实战
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 20
prerequisites:
  - "vol7 ch02 02: FetchContent and CPM.cmake"
  - "vol7 engineering-intro 01: From one file to a project"
  - "vol7 engineering-intro 02: A C++ Project from Code to Delivery"
  - "vol7 ch00 04: CMakePresets.json — from the old cmake -D way to reproducible --preset builds"
  - "vol7 ch00 05: Modern CMake project structure — where directories go and how to split CMakeLists"
related:
  - "A C++ Project from Code to Delivery"
  - "CMakePresets.json — from the old cmake -D way to reproducible --preset builds"
translation:
  source: documents/vol7-engineering/chapter03-debugging/01-gdb-and-lldb.md
  source_hash: 919a66e6069ffc473f1f1b9fdaef09adafb747b6e600eafbef73df32a0461c0b
  translated_at: '2026-12-03T16:15:27+00:00'
  engine: deepseek-flash
  token_count: 7177
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# GDB and LLDB

In chapter 2 we got someone else's library into the project, pulling fmt down with FetchContent and compiling it alongside our own code ([FetchContent and CPM.cmake][fetch-cpm]). Let me sort out the chapter numbering here: this volume's chapters start at 0, chapter 0 holds the two introduction articles, chapter 1 covers builds and CMake, chapter 2 covers dependencies and package management, and chapter 3 — the one this article sits in — covers debugging. When the program behaves differently from what you intended, or just dies, the reason is buried inside the running program, and the tools in this chapter are what dig it out.

This article is the entry point for the chapter. We'll take two broken little programs and run GDB through its paces: what a program has to look like before the debugger can swallow it, how to set a breakpoint, how to look at a variable, how to grab a function's return value, how to dig the call stack out after a crash. Beyond GDB there's a sibling tool, LLDB, and we'll be clear about where it sits and how its commands correspond. By the end of this article you'll have a working set of debugging moves for single-threaded programs.

## print can say it's wrong, not why

The sort of defect a debugger exists for, we saw one in the introductions ([From one file to a project][intro-one]). In greet.cpp the `"你好，"` had been swapped for `"你好 "` — the fullwidth comma turned into a space. The interface didn't change, `-Wall -Wextra` were both on, the compiler said nothing, and the program ran as usual. test_greet reported it as wrong, and its output looked like this:

```terminal
$ ./test_greet
greet("世界") 得到 "你好 世界！"，期望 "你好，世界！"
```

Checking whether the program is right, it can do. Why it's wrong, it can't — we have to go find that ourselves.

When we want to know why, we still have the print trick: stuff a `std::cout << c << '\n';` into the code and print the value we want while it runs. The trick works, and the nuisance is right in front of us. Look at one value, take a pass at the code, add a line, recompile, run it once, and then delete that line again after looking. Want to see one more value? Another round. And values pass by and are gone: once the program finishes, that moment's scene is gone, and to confirm one more look you can only run it again.

With a crash, print can't even reach. Let's run the example program crash bare:

```terminal
$ ./crash
bash: line 83: 635733 Segmentation fault         ./crash 2>&1
[exit 139]
```

The program produced not a single line of its own output. Let's read these few lines. Segmentation fault is a segmentation fault. The program touched memory it had no business touching, the operating system sent that signal to the program, and crash died right there. bash reported that the program died from a signal, and [exit 139] is the exit code that came along in the record from the actual run. The `bash: line 83:` at the start of the first output line and the `2>&1` at the end of the command line are traces left by the session recording and have nothing to do with the program itself. To see the value passed in before the crash, we'd have to get the print in ahead of the crash point — and where to put it we'd have to guess.

There is a purpose-built tool for this job, and it's the debugger. [A C++ Project from Code to Delivery][intro-two] gave its positioning: a breakpoint stops the program on a line, stepping moves it a line at a time, and looking at variables means showing values while it's stopped partway. Put concretely, it's a tool that stops when we tell it to stop and lets us look around once it has: the program stops at a set position, we look inside at variables and at call relationships, and when we're done looking we let it carry on. Stepping didn't get used in this article's sessions — we jump straight to the place things go wrong with a breakpoint, which beats walking a line at a time. The introductions only stated where the tool sits; here we put it to work.

The material is two small companion programs, one with a logic bug and one with a crash. The logic-bug one is called vowels and counts the vowel letters in an English word. Look — it runs perfectly fine:

```terminal
$ ./vowels
visualization 里有 6 个元音字母
```

Output, exit code, all normal; only the number it reports is wrong — visualization has 7 vowels and it reports 6. The crash one is the crash from above, three layers of function calls carrying a null pointer all the way to the innermost dereference. Let's take them one at a time.

## The debugger needs a build with debug info

The debugger reads the executable. What gets compiled by default holds machine instructions, with no source line numbers and no variable names. `-g` has the compiler write debugging information into the executable as well: which instruction corresponds to which source line, what each variable is named, all recorded inside. Holding that, the debugger can turn an address like 0x21f1 into vowels.cpp line 5. When we paste sessions below, the line numbers line up one-for-one with the source — that's `-g` doing its work, right there.

`-O0` turns optimization off, and writing it into the command says so out loud. With optimization on, the compiler reorders and merges instructions, the path the machine actually takes stops matching the source, and where a breakpoint stops drifts. When debugging we want the path the program takes to match the source: stop on line 5, and line 5 of the source is what it's doing.

These settings are the same thing as a build configuration tier. In the chapter 1 article where we set up presets ([CMakePresets.json][presets]), we configured debug and release tiers and dug out both tiers' build files to compare: the debug tier's compile command carries `-g`, the release tier's carries `-O3 -DNDEBUG`, and the CMAKE_BUILD_TYPE written in the preset really did flow through to the compiler's hands. Debug sessions run against the debug tier's build; releases use another tier; how to switch between the two builds is covered in that article. This article's two little programs are single files, so the one g++ command from the starting-point introduction is enough — going through CMake would be overkill, so we type the compile command directly, matching the debug tier, one line for each program:

```terminal
$ g++ -std=c++20 -g -O0 -Wall -o vowels vowels.cpp
$ g++ -std=c++20 -g -O0 -Wall -o crash crash.cpp
```

`-std=c++20` and `-Wall` we've seen since the introductions: the standard spelled out, and the common warnings all on. Anything a warning can catch gets reported at the compile stage and never needs the debugger. Anything warnings can't catch — the introduction's behavior-breaking case was one — we only see once the program is running, and that's when the debugger gets its turn.

::: details "A C++ Project from Code to Delivery" already covered debug info
[A C++ Project from Code to Delivery][intro-two] laid it out: the debugger can map machine code back to source line numbers and variable names because of the debugging information written into the executable at compile time, and when debugging we generally use an unoptimized build with debug info, and another build for release. This article's `-g -O0` is that sentence landing on the command line.
:::

## Finding the logic bug: stop the program at the moment things go wrong

Let's paste the full source of vowels; it's the companion example, living in the `code/examples/vol7/debugging/vowel-count/` directory:

```cpp
#include <iostream>
#include <string>

bool is_vowel(char c) {
    return c == 'a' || c == 'e' || c == 'i' || c == 'o';
}

std::size_t count_vowels(const std::string& text) {
    std::size_t count = 0;
    for (char c : text) {
        if (is_vowel(c)) {
            ++count;
        }
    }
    return count;
}

int main() {
    const std::string text = "visualization";
    std::cout << text << " 里有 " << count_vowels(text) << " 个元音字母\n";
    return 0;
}
```

Looking at the structure, there are two layers. is_vowel takes a character and decides whether it's a vowel; the basis for that decision is the chain of comparisons on line 5. count_vowels feeds text's characters through one at a time, and every time is_vowel returns true, count goes up by one.

The program reports that visualization has 6 vowels. Let's count ourselves: v, i, s, u, a, l, i, z, a, t, i, o, n — the vowels are i, u, a, i, a, i, o, 7 of them. The program under-reports by one. Which decision came out wrong, and on which character, isn't visible from the output. The print trick would work for this too, at the price of a code edit per look; let's go straight into GDB.

Into GDB, and the whole session is pasted below. `(gdb)` is GDB's prompt, holding the same place as `$` in a shell — we type commands after it. First stretch:

```text
$ gdb -q ./vowels
Reading symbols from ./vowels...
(gdb) list 4,11
4	bool is_vowel(char c) {
5	    return c == 'a' || c == 'e' || c == 'i' || c == 'o';
6	}
7
8	std::size_t count_vowels(const std::string& text) {
9	    std::size_t count = 0;
10	    for (char c : text) {
11	        if (is_vowel(c)) {
(gdb) break is_vowel if c == 'u'
Breakpoint 1 at 0x21f1: file vowels.cpp, line 5.
(gdb) run
Starting program: /tmp/dbg2.XtBNOB/vowels

This GDB supports auto-downloading debuginfo from the following URLs:
  <https://debuginfod.archlinux.org>
Enable debuginfod for this session? (y or [n]) [answered N; input not from terminal]
Debuginfod has been disabled.
To make this setting permanent, add 'set debuginfod enabled off' to .gdbinit.
[Thread debugging using libthread_db enabled]
Using host libthread_db library "/usr/lib/libthread_db.so.1".

Breakpoint 1, is_vowel (c=117 'u') at vowels.cpp:5
5	    return c == 'a' || c == 'e' || c == 'i' || c == 'o';
```

Let's go through them one at a time. `gdb -q ./vowels` starts the session; `-q` is quiet mode, GDB's opening blurb is suppressed, and the first line is directly Reading symbols from ./vowels... — what GDB reads on that line is exactly the debugging information written into the file when we talked about `-g` in the last section. `list 4,11` displays source lines 4 through 11 with line numbers, a range that takes in all of `is_vowel` and the opening of `count_vowels`. That we can see numbered source in a GDB session depends on the line numbers recorded in the debugging information; they line up with the .cpp file, which is the evidence that `-g` is present.

`break is_vowel if c == 'u'` sets a breakpoint with a condition. is_vowel gets entered once per character, and visualization has 13 characters; without a condition we'd be hitting continue a dozen-odd times in a row. The condition c == 'u' makes the breakpoint stop only on the pass where the argument is u. GDB replies with one line: breakpoint number 1, sitting at vowels.cpp line 5, which is the line of the is_vowel body, and 0x21f1 is where it lands in the program. Which character you pick for the condition is your call; at the moment the breakpoint stops, is_vowel's verdict on that character is right there to see. In the recorded session we set the condition on u, so what follows starts from u.

::: details What a conditional breakpoint's condition looks like
The condition is written as an expression; GDB evaluates it every time the breakpoint is hit, and only stops on the pass where the value is true. Here we use c == 'u', comparing against the argument. With any other expression the idea is the same: have GDB evaluate it on each hit, stop when true, let it through when false. The variables available in the expression are the ones visible at the breakpoint's location.
:::

`run` starts the program. A few lines cut in the middle, and let's recognize them: GDB asks whether to enable debuginfod, a service that automatically downloads debugging information from a server, and the recorded session answered n and carried on.

The two Thread lines are GDB reporting that it loaded the thread debugging library; this article's programs are single-threaded, so it has nothing to do with what we're looking at. If GDB asks you the same thing when you run a session yourself, answering n is fine and affects nothing you're looking at. If the question every time is annoying, the `To make this setting permanent` line in the output gives the method: write `set debuginfod enabled off` into the .gdbinit file. That file is the initialization file GDB reads at startup, in your home directory by default, and per GDB's own words the question won't come back.

Then the breakpoint hits, the program stops inside is_vowel, and GDB reports the scene: stopped in is_vowel, argument c is 117 'u'. 117 is the ASCII code for the character u, and GDB gives the numeric and character forms together. u is the 4th character in visualization, so we're stopped on the pass that feeds u in for judging. Type on:

```text
(gdb) print c
$1 = 117 'u'
(gdb) finish
Run till exit from #0  is_vowel (c=117 'u') at vowels.cpp:5
0x0000555555556279 in count_vowels (text="visualization") at vowels.cpp:11
11	        if (is_vowel(c)) {
Value returned is $2 = false
(gdb) print count
$3 = 1
(gdb) continue
Continuing.
visualization 里有 6 个元音字母
[Inferior 1 (process 636088) exited normally]
```

`print c` prints c's value. The value comes out prefixed with $1, a number GDB assigns to each evaluation result, counting up through the session. `finish` has the program run the current function to the end and stop at the moment of return; the output has four lines. The first line, Run till exit from #0, reports leaving is_vowel; the second line is back in count_vowels, stopped at line 11 where the call lives, with text's value printed along on that line. The third line reprints line 11's source, and the last line, Value returned is $2 = false, reports the return value. The return value takes a number too, landing at $2. u went into is_vowel, is_vowel gave back false, and we saw it right there.

`print count` looks at the accumulator, and we get $3 = 1. By the time the program has processed u, count sits at 1. That number checks out: visualization's first four characters are v, i, s, u, only i among them counted as a vowel, so the count at this moment is 1. `continue` lets the program run on to exit, and the output is still 6 vowels. The illness is still there — the debugger only observes, it doesn't change a line of the program. Inferior 1 is GDB's number for the process under debug, the 636088 in parentheses is its process ID, and the program exited normally.

`continue` and `finish` both let the program run on, at different distances. continue runs all the way to the next breakpoint or the end of the program; this example has no other breakpoint, so it ran all the way to exit. finish runs only the current function to the end and then stops, putting us back on the line that called it — in the session above it stopped at line 11 of count_vowels, exactly where the call happens.

The root of the illness needs no guessing from here. Two pieces of evidence are both in view: is_vowel received u and judged false, and count sits at 1. Let's go back and look at source line 5:

```cpp
return c == 'a' || c == 'e' || c == 'i' || c == 'o';
```

The comparison chain has a, e, i, o, and no u. That's the root: a letter got left out. Add u to the comparison and the number vowels reports matches what we counted ourselves.

Once it's fixed, how do we verify? Recompile and walk the session again: the conditional breakpoint still stops on the pass where u comes in, the return value from finish turns into true, and count keeps climbing. The session is the place to re-check — whether the fix is right, the commands will tell us.

GDB's common commands all have short forms: break is b, run is r, print is p, continue is c, list is l, and typing the short form works the same as the full name. The sessions pasted here use full names; when you type them yourself, either is fine.

## Looking at a crash: the call stack lays out the path that went wrong

Let's paste crash's full source as well; the companion example lives in the `code/examples/vol7/debugging/crash-lab/` directory:

```cpp
#include <cstddef>
#include <iostream>

int first_value(const int* data, std::size_t n) {
    return data[0];
}

int run_report(const int* data, std::size_t n) {
    const int value = first_value(data, n);
    std::cout << "第一项是 " << value << '\n';
    return 0;
}

int main() {
    const int* data = nullptr;
    const std::size_t n = 0;
    return run_report(data, n);
}
```

Let's take the three layers of calls from outside in. In main, data is a null pointer (nullptr) and n is 0. main hands them to run_report, and run_report passes them through to first_value unchanged. In first_value, `return data[0]` dereferences a null pointer, and the program dies on that line.

The std::cout output line sits after the crash point and never got its turn, which is why the bare run had no output at all. To see what data is at each layer, a print would have to be in place ahead of the crash point, and where to put it would be guesswork. Running under GDB, the program stops in place at the moment it crashes, and we stand at the crash site and look back. The whole session follows:

```text
$ gdb -q ./crash
Reading symbols from ./crash...
(gdb) run
Starting program: /tmp/dbg.Rqq7Ef/crash

This GDB supports auto-downloading debuginfo from the following URLs:
  <https://debuginfod.archlinux.org>
Enable debuginfod for this session? (y or [n]) [answered N; input not from terminal]
Debuginfod has been disabled.
To make this setting permanent, add 'set debuginfod enabled off' to .gdbinit.
[Thread debugging using libthread_db enabled]
Using host libthread_db library "/usr/lib/libthread_db.so.1".

Program received signal SIGSEGV, Segmentation fault.
0x0000555555555169 in first_value (data=0x0, n=0) at crash.cpp:5
5	    return data[0];
(gdb) bt
#0  0x0000555555555169 in first_value (data=0x0, n=0) at crash.cpp:5
#1  0x0000555555555190 in run_report (data=0x0, n=0) at crash.cpp:9
#2  0x00005555555551f9 in main () at crash.cpp:17
(gdb) frame 2
#2  0x00005555555551f9 in main () at crash.cpp:17
17	    return run_report(data, n);
(gdb) info locals
data = 0x0
n = 0
(gdb) frame 1
#1  0x0000555555555190 in run_report (data=0x0, n=0) at crash.cpp:9
9	    const int value = first_value(data, n);
(gdb) print data
$1 = (const int *) 0x0
(gdb) quit
A debugging session is active.

	Inferior 1 [process 635759] will be killed.

Quit anyway? (y or n) [answered Y; input not from terminal]
```

`run` starts it, the program receives SIGSEGV, and it stops. Program received signal SIGSEGV, Segmentation fault. is GDB's report: the program got a segmentation fault signal, GDB caught it, and the program stopped at the moment it received the signal instead of dying outright the way the bare run did. Right after, GDB reports where it stopped: first_value, arguments data=0x0 and n=0, line 5, which is exactly the data[0] line. Before we typed a single inspection command, the function that crashed and its argument values were already in front of us.

`bt` is short for backtrace, and it prints the call stack. Every time the program calls a layer of function, the scene of that call — where it was called from, what was passed — gets recorded as a layer on the stack, and on the way back the return uses it to find the way home. The newly called layer piles on top, the return peels layers off from the top down, the later the call the earlier it leaves; that structure is called a stack. Let's read this example's three layers from top to bottom:

- #0 is first_value, data=0x0 and n=0, line 5 — the layer that went wrong.
- #1 is run_report, data=0x0 and n=0, line 9 — where it calls first_value.
- #2 is main, line 17 — where it calls run_report.

Each layer is called a frame, and every # number in bt's output is one frame. #0 is the top of the stack and also the frame that went wrong. Counting the numbers up, each layer is one step further out, all the way to main. Look at the argument values — both layers that passed arguments carry them: the null pointer went from main to run_report, then to first_value, and the whole path is on the stack. The line-number annotations like at crash.cpp:5 at the end of each frame come from the same source as the line numbers list printed earlier — all recorded in the debugging information. That the stack can turn machine addresses into function names and line numbers still rests on `-g`.

`frame 2` switches to frame 2, GDB re-reports that frame, and main's current line is line 17. After we switch over, the commands that look at variables query the variables under main's name. `info locals` lists the current frame's local variables: data is 0x0, n is 0. The null pointer was born in main, in the `const int* data = nullptr` on source line 15.

`frame 1` switches to the run_report frame. `print data` gives $1 = (const int *) 0x0: data is a pointer to const int and its value is null. It was born in main, changed hands through run_report, and first_value takes it and dereferences it. At every layer along the way, whichever layer we flip the stack to is the layer we can see.

Looking closely at first_value's signature, we can spot one more thing: it received n, and the function body never uses n for any check — data[0] just reaches out. n is 0, so even if data weren't a null pointer, data[0] would be reading an element that doesn't exist. The null pointer is the direct cause of the crash; n going unused is another defect standing off to the side.

We close the session with `quit`. On the way out GDB reminds us: the program under debug hasn't finished, and quitting GDB will kill it — Inferior 1 [process 635759] will be killed — and asks whether we're sure. Answer y, and the session ends.

The program crashed in GDB's hands, and the scene is preserved: which frame it crashed in, the argument values of the two layers that passed them, which line each layer's call stopped on — bt lists it all with one command, and whichever frame we want a closer look at we frame over to, and to get back to the frame that went wrong, frame 0 does it. Where it crashed and where the root lies need not be the same place: it crashed in first_value's data[0], and the root is the nullptr in main. Flipping frames up from #0, the layer where the value first goes wrong is where the root most likely lives. In this example, flipping up to #2 hits the end of the line — data is null the moment it enters main.

Let's put the two sessions side by side: the path is the same one. Stop the program at the moment that has the problem, then look. For the logic bug we stop it inside the function and look at arguments and return values. For the crash we stop it on the signal and look at the stack and each layer's variables. Once it's stopped on the signal, the first thing is bt — the stack lays out the whole road from main to the crash point.

## LLDB: the same set of ideas, another tool

Beyond GDB there's a sibling tool: LLDB. The machine we recorded on didn't have it installed, and in the recorded run, typing lldb got this answer from the shell:

```terminal
$ lldb
bash: line 9: lldb: command not found
```

So all of this article's sessions were run with GDB. On LLDB we'll cover two things: what it is, and how the commands correspond — how to carry this article's material over when you have it installed.

Let's go look at how LLDB's own homepage positions it; the line is:

> LLDB is a next generation, high-performance debugger.

In translation: LLDB is a next-generation, high-performance debugger. LLDB comes out of the LLVM project. In the introductions we compared `clang++` against `g++` ([From one file to a project][intro-one]), and the chapter 1 [CMakePresets.json][presets] article mentioned clangd — both are tools from that project, and LLDB is the one it keeps for debugging. Its homepage and docs live at lldb.llvm.org; the llvm in the domain is exactly the project's name, and there's an entry in the references.

For how the commands correspond, let's go to LLDB's docs, where one page lists them: it's called GDB to LLDB command map, and the page opens with this sentence:

> Below is a table of GDB commands with their LLDB counterparts.

In translation: below is a table of GDB commands with their LLDB counterparts. From that page let's take three groups covering the commands used in this article's sessions:

| What we typed in GDB | The LLDB counterpart | What it does |
| --- | --- | --- |
| `break` | `breakpoint set` | Set a breakpoint |
| `run` | `process launch` | Start the program |
| `bt` | `thread backtrace` | Print the call stack |

run also has the abbreviation `r` in LLDB, so both sides share it. `print` and `frame` are same-named or similarly spelled in LLDB, and the mapping page lists them too. For other commands, look them up on that page; this article only lists the three groups above.

::: tip The command mapping comes from the official docs
The LLDB command spellings in this article are sourced from the `GDB to LLDB command map` page in LLDB's docs. LLDB wasn't installed on the recording machine, so these commands were never run in this article's recorded sessions. If LLDB is installed on your machine, take the mapping table and translate this article's commands into LLDB's spellings; both little programs' sessions can be walked through again.
:::

The moves practiced in this article are one set in both debuggers: we set breakpoints to stop the program, look at variables once stopped, and flip the stack after a crash. What GDB and LLDB swap is only the command names. The recording machine has GDB 18.1 installed, and this article uses it. On your own machine, type `gdb --version` and `lldb --version`; whichever one you have, walk in through that door.

## Going deeper: where the next places are

This article's handful of commands is enough for most of what goes wrong in a single-threaded program. A program that runs right but is just slow is the profiler's business. There's a class of tools that measures where the time goes by function; the tool is called a profiler, and hunting slowness with it is called profiling. Profiling's introduction is later in this chapter, and the deep dive is in volume six, Performance Optimization, entered at [Performance Mindset and Correctness First][vol6-mindset]. Multithreading, reverse debugging, offline core dumps and the like — the deeper water — are also scheduled later in this chapter; see the [chapter index][ch03-index] for the article list.

Both defects are located, and the commands are yours to use today: program wrong, go into GDB, stop it, take a look.

Practice doesn't need a special program. Take the introductions' greet, or the greet_app executable that links greet in the chapter 1 skeleton project ([Modern CMake project structure][structure]), compile it with `-g -O0`, set a breakpoint on main, run and stop for a look, then bt and flip the stack, and you've walked the first few steps through the door.

## The companion example

This article's companion examples are under `code/examples/vol7/debugging/`, and this article uses two of its directories. vowel-count/ holds vowels.cpp, crash-lab/ holds crash.cpp, exactly the two pasted verbatim in the body; build instructions are in `code/examples/vol7/debugging/README.md`. The advanced/ in the same directory is reserved for the next, advanced debugging article and isn't touched here. Neither program goes through CMake; the compile commands are pasted above, so go into each directory, type them, produce vowels and crash, and walk the sessions through again.

When you run sessions yourself, a few places will differ from what's pasted here. The path after Starting program was /tmp/dbg2.XtBNOB and /tmp/dbg.Rqq7Ef in the two recorded runs, which were the working directory at the time; yours will be your own. The process IDs 636088, 635733, 635759, along with the breakpoint address 0x21f1 and the addresses in the stack frames, can differ from run to run. The debuginfod lines follow your machine's GDB configuration — some machines don't ask and go straight to the breakpoint. If it does ask, answer n, and nothing you're looking at is affected. The rest — the breakpoint report, finish's return value, bt's three-layer stack, the order of the $ numbers — should be the same as long as the source is unchanged.

If you want more hands-on work, both directions are worth a try. Add u to the comparison on line 5 of vowels.cpp, recompile and run again, and the number it reports becomes 7, the one we counted — logic bug cured. Or change the breakpoint condition from c == 'u' to some other character and walk the session through again to see is_vowel's verdict on that character; the cure follows the same path. The crash side is hands-on too: set a breakpoint on first_value with no condition, run it under GDB again, and see what the stop before the crash looks like.

## References

- [LLDB homepage][lldb-site] — the positioning sentence comes from the front page.
- [LLDB docs, GDB to LLDB command map][lldb-map] — the page's opening sentence and the three command mappings come from here.
- [GDB documentation][gdb-doc] — this article's session command semantics follow the recorded sessions; here's the manual's main entrance, with no per-command citations.
- [GDB manual, Startup][gdb-startup] — .gdbinit is the initialization file GDB reads at startup; that sentence comes from here.

[fetch-cpm]: ../chapter02-dependencies/02-fetchcontent-and-cpm.md
[intro-one]: ../chapter00-engineering-intro/01-from-one-file-to-a-project.md
[intro-two]: ../chapter00-engineering-intro/02-from-code-to-delivery.md
[presets]: ../chapter01-cmake-fundamentals/04-cmake-presets.md
[ch03-index]: index.md
[structure]: ../chapter01-cmake-fundamentals/05-modern-project-structure.md
[vol6-mindset]: ../../vol6-performance/ch00-performance-mindset/index.md
[gdb-startup]: https://sourceware.org/gdb/current/onlinedocs/gdb.html/Startup.html
[lldb-site]: https://lldb.llvm.org/
[lldb-map]: https://lldb.llvm.org/use/map.html
[gdb-doc]: https://sourceware.org/gdb/documentation/
