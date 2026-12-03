---
title: "Sanitizer: the errors that only show up when you run, caught with one compiler flag"
description: "Read data[4] after new int[4] and a bare run prints garbage while the exit code stays 0; turn on -fsanitize=address and it reports heap-buffer-overflow along with the allocation site. INT_MAX + 1 silently wraps to -2147483648 under a bare -O2 build, and UBSan names the undefined behavior on the spot: every command and every piece of output here comes from a measured run"
chapter: 7
order: 2
tags:
  - host
  - cpp-modern
  - intermediate
  - 实战
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 50
prerequisites:
  - "vol7 ch05 01: Static analysis"
  - "vol7 ch04 05: Coverage and embedded testing"
  - "vol7 ch00 04: CMakePresets.json — from the old cmake -D style to reproducible --preset"
related:
  - "Static analysis"
  - "Coverage and embedded testing"
  - "Modern CMake project structure: how to lay out directories, how to split CMakeLists"
translation:
  source: documents/vol7-engineering/chapter05-code-quality/02-sanitizer.md
  source_hash: e01c93f572979528b6297f9247b1cff47d27dce5c515715aa282f9adb079d080
  translated_at: 2026-12-03T16:17:34+00:00
  engine: deepseek-flash
  token_count: 12705
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# Sanitizer: the errors that only show up when you run, caught with one compiler flag

The previous article, [Static Analysis][prev], closed by sorting out the division of labor among the three sides: mistakes in how the code is written go to static analysis, things that happen at runtime go to Sanitizer, whether the behavior is right goes to tests. This article is where the runtime check comes on duty. We walk the whole thing with two small programs, each carrying one planted bug: bare, one prints a garbage value and the exit code is still 0, the other quietly computes the wrong result and exits 0 just the same. Turn the compiler flag on and both bugs get pinned on the spot, the report handing over the error location and the memory allocation site together.

The examples live under `code/examples/vol7/sanitizer/`. `heapbug.cpp` carries the out-of-bounds heap read, `ubbug.cpp` carries the signed overflow. Finish this article and you can turn both checks on in your own project, read both kinds of report, and know which one covers what stretch and where the cost lands.

The two bugs we picked are as small as they get, one line of code each. In a real project the same kind of bug sits buried in thousands of lines and no amount of eyeballing finds it; this toolset is what finds it. The two are also representative: one lives in memory access, one in arithmetic, and those are the two most common runtime bugs in engineering work. Small as the examples are, they land right in the tool's home ground.

The two checks produce differently shaped reports. ASan watches memory access, and its report is long — the address of the offending access, the width of the operation, where the memory came from, all listed together — so we'll walk it section by section. UBSan watches undefined behavior, and its report is short: one line naming the behavior, the location, and the type. Both are waiting below; by the time you get to them they'll look familiar.

The route for this article, one word up front: the ASan scene first, the UBSan scene after, cost and usage wrapped up at the end. Each scene takes the same path — build one bare version as a contrast, build one checked version as a contrast, and put the two outputs side by side to see the difference. If you want to follow along by hand, the files and README in the example directory are all there.

## Running is not the same as running correctly

Static analysis's ability we saw in the previous article: clang-tidy doesn't run the program, it reads semantics and reports dangling references, a missing `override`, a by-value copy. Its reasoning happens entirely on paper; the rules walk the program's path for it. What it can't reach is exactly the things that only hold at runtime: whether a read went past the end of a buffer, whether the arithmetic produced a result the type can't hold. Those need the program to actually get to that step before there's an answer. On paper you can't see right from wrong; it shows up when it runs, and the way it shows up is very quiet.

Quiet to what degree — let's put both bug scenes out. The out-of-bounds read reads a hunk of memory that isn't ours; whatever happened to be stored there is what comes up, and the program mostly keeps going. Signed overflow computes a result outside the representable range, and the language standard doesn't even specify a result for a thing like that; the program hands it over with a straight face anyway. Neither bug crashes, neither one reports.

You may have seen the other kind of memory bug, the one that makes noise: the program crashes halfway through and the OS reports a segmentation fault. That's the hardware's page protection catching an access outside the mapped range. This article's two bugs don't take that path: the out-of-bounds read only reads one cell next to the allocation, landing in memory already mapped for the process, so the hardware doesn't care, and overflow doesn't touch memory at all — it's pure arithmetic. With nothing stopping it, the error slides on down the execution stream.

The nastier part is the exit code, so let's look at that too. Both programs exit 0. Scripts and pipelines decide whether a step succeeded by the exit code; 0 means "it ran, nothing happened", and on to the next step. If nobody's watching the output, the error just slips by.

"It ran" gives a feeling of safety — let's look at that a bit more. Tests and scripts reporting success report the part they can see: the process stayed alive to the end, exit code 0. That's the whole of what they see. The error happened inside the program and left no trace outside the output; an outside observer can't catch a bug like that. The program has to speak for itself. This article calls in exactly the tool that makes the program speak.

Functional tests let these two kinds of bugs through easily too, so let's spell out that layer. Test assertions check business results: input goes in, is the result right? They don't specifically look at memory boundaries and arithmetic boundaries. The garbage value from the out-of-bounds read never reaches an assertion, the wrong number from the overflow has nobody checking it against the boundary, and the test passes anyway. Catching these needs a different tool.

Both example files are short, a dozen-odd lines together. Treat them as examples laid out in front of you: the phenomenon is clear, the report lines up.

The carriers for this article are two small programs; let's take them one at a time. `heapbug.cpp` allocates an array of ints on the heap and then reads one cell past the end. `ubbug.cpp` takes int's maximum value and adds 1. The filenames are plain too: heap marks a heap problem, ub marks undefined behavior, so you can tell at a glance which file demonstrates which kind. Both files live under `code/examples/vol7/sanitizer/`, and the snippets in the text match them character for character.

The toolset we're calling on is called Sanitizer; the Chinese community mostly just uses the name. It ships with GCC, no extra software to install, one compiler flag to come on duty. The idea is compile-time instrumentation: the compiler wedges checking code into the code it generates — not at every line, but at positions that might go wrong, around memory accesses and around arithmetic — and when the program gets to those positions, the checking code verifies on the spot and reports if it's wrong. The checks are compiled into the binary and travel with the program: it runs on this machine, in the test environment, on a colleague's machine, wherever the program goes the check goes. Nobody has to set up a separate tool. Adding a flag and letting the checks travel with the program is something [Coverage and Embedded Testing][coverage]'s `--coverage` already did once; that time it recorded which line executed, this time it checks whether the operation itself went wrong. Turn the flag off and rebuild and the program goes back to its ordinary self, carrying nothing extra.

Let's put the scope up front too: this article's experiments all compile and run on the machine we develop on. The same checks' behavior under cross-compilation was not measured, and we make no claim about it here.

There are two names for the flags we're turning on. `-fsanitize=address` turns on AddressSanitizer, ASan for short, which watches memory access. `-fsanitize=undefined` turns on UndefinedBehaviorSanitizer, UBSan for short, which watches undefined behavior — signed overflow is one class of it. Both full names are long; the community habit is to call them by the abbreviation, and this article follows that habit — knowing the full name means the same thing is enough. Each gets a scene, and at the end we put them together for usage.

The boundary is drawn up front too: ASan and UBSan each cover a large area, and we only walk one small path that's been measured. Functions beyond the reports aren't laid out here; the complete list belongs to the tools' own docs.

The exit codes in the text are written `[exit 0]`, `[exit 1]`, which is how we record the result of checking the exit code in the shell. If you want to see it yourself while following along, type `echo $?` after the program ends and you'll see the same number.

Why are the two programs so small? Shrinking the bug to a few lines is so that the phenomenon and the report line up one to one — you can see at a glance which line did it. In a real project the bug is bigger and longer, but the way to read the report is identical.

One more note on the tool. This article's commands all use g++, since GCC ships both checks. clang has corresponding flags too, but they weren't measured on this machine, so the text doesn't mix them in, and the source stays clear.

## ASan: the out-of-bounds read shows up

We open the scene with `heapbug.cpp`. Here it is in full, 8 lines including the blank ones, matching the file in the example directory character for character:

```cpp
#include <cstdio>

int main() {
    int* data = new int[4]{10, 20, 30, 40};
    std::printf("%d\n", data[4]); // 越界读：堆外一格
    delete[] data;
    return 0;
}
```

Let's read it line by line. `#include <cstdio>` brings in printf's declaration; inside main, the line `new int[4]{10, 20, 30, 40}` allocates room on the heap for 4 ints, the four numbers in the braces are the initializer list filling the four elements one by one — 10 lives at index 0, 40 lives at index 3.

Fold it into bytes: one int takes 4 bytes, four elements total 16 bytes, and the legal indices are 0 through 3. The address we got goes into the pointer `data`, and every read and write from then on goes through it.

The problem is on the printing line, let's read it out. `data[4]` asks for the 5th element, and only 4 were allocated, so the out-of-range position is one cell past the end of the allocation, and the comment marks the problem at the end of the line. `delete[]` returns it when done; the spelling itself has no problem, the problem is only in that one out-of-bounds read. `delete[]` is the array form of delete, paired with `new[]`; getting the pairing wrong is a different class of problem and isn't covered here. In printf's format string `%d` matches one int, `\n` is a newline, and that spelling is ordinary too — the problem is only in the index that gets read.

Such an obvious out-of-bounds — do compilation and running let it pass? Let's build one the ordinary way and run it once. One word on the convention before pasting the command: the commands and output in the text come verbatim from that one measured run, not a character changed. When you rerun it you can type the command as-is, just swap the directory for the experiment files for your own:

```terminal
$ g++ -std=c++20 -O0 heapbug.cpp -o heapbug && ./heapbug
0
[exit 0]
```

Read the command piece by piece: `-std=c++20` sets the language standard, `-O0` turns optimization off, `-o heapbug` names the executable, `&&` runs it after the compile succeeds. No extra check takes part — this is the bare run. `-O0` is something we add by hand; ASan's commands all carry it so you can compare easily. The bare run for UBSan later deliberately uses `-O2`, and the reason comes up in that section.

Put the bare-run screen and the ASan screen below side by side and the difference jumps out on its own. This screen is dead quiet: `0` plus one line of exit code, looking no different from a correct program. The next screen is a long report — the same code's other face.

It printed a `0`, exit code 0. How to read the `0` that got read: the 4 bytes `data[4]` points at aren't inside the allocation; whatever is stored there is what the program reads, and this time it happened to be 0. The garbage value being 0 is a coincidence, not the fixed behavior of an out-of-bounds read — change the compiler options, change the environment, and the value read may differ. Rerun on another machine and the printed value may not be 0; that doesn't undermine the point of this section.

Some readers may wonder how reading out of bounds produced not a peep. Memory allocation is managed in blocks, and the bytes next to the allocation are also in the process's legal address space; reading them trips no protection, and the value depends entirely on what that memory is up to. The error happened and the program had no perception of it — that's the quiet we mentioned at the start.

Why both the compiler and the runtime let it through — let's look separately. At the compiler layer, `new int[4]` and `data[4]` are each legal spelling on their own; whether the index is out of range only becomes true once memory is allocated and the address computed, and in a default build nobody checks that step for us. At the runtime layer, a bare program has no check on memory access; reading the cell next to the allocation is an ordinary read as far as the hardware is concerned, the CPU does as told, the program keeps running.

Now let's turn the switch on. Same code, add `-fsanitize=address` to the compile command, give the executable a different name and run it, so the bare version doesn't get overwritten. On and off compile two different binaries: the bare one has no checks, the ASan one verifies on every memory read and write. The ASan build runs slower than the bare one — just not noticeably on a program this size; it shows on a real project.

Let's see what this switch did. It has the compiler insert checking code around memory reads and writes, and memory allocation and release also go under ASan's runtime library's management — the `operator new[]` frame in the report landing in libasan is what that's about. libasan is the runtime library that comes with GCC; no separate install. Want to confirm it's available? One run answers it: a report coming out means the whole set is there:

```terminal
$ g++ -std=c++20 -O0 -fsanitize=address heapbug.cpp -o heapbug_asan && ./heapbug_asan
=================================================================
==384225==ERROR: AddressSanitizer: heap-buffer-overflow on address 0x79ef68de0020 at pc 0x5ec9253da332 bp 0x7ffd79a32320 sp 0x7ffd79a32310
READ of size 4 at 0x79ef68de0020 thread T0
    #0 0x5ec9253da331 in main (/tmp/sandemo/heapbug_asan+0x1331) (BuildId: c2310dfe7cf58d4a17b450ad7134f339b1acc436)
    #1 0x7dcf69c27780  (/usr/lib/libc.so.6+0x27780) (BuildId: d320029ad1a23be2f4bce117fd321cbd23a2014b)
    #2 0x7dcf69c278b8 in __libc_start_main (/usr/lib/libc.so.6+0x278b8) (BuildId: d320029ad1a23be2f4bce117fd321cbd23a2014b)
    #3 0x5ec9253da0e4 in _start (/tmp/sandemo/heapbug_asan+0x10e4) (BuildId: c2310dfe7cf58d4a17b450ad7134f339b1acc436)

0x79ef68de0020 is located 0 bytes after 16-byte region [0x79ef68de0010,0x79ef68de0020)
allocated by thread T0 here:
    #0 0x7dcf6a52d431 in operator new[](unsigned long) (/usr/lib/libasan.so.8+0x12d431) (BuildId: b8a4241051a1621937fdc46e867ba7ecb56d96ea)
    #1 0x5ec9253da1ca in main (/tmp/sandemo/heapbug_asan+0x11ca) (BuildId: c2310dfe7cf58d4a17b450ad7134f339b1acc436)
    #2 0x7dcf69c27780  (/usr/lib/libc.so.6+0x27780) (BuildId: d320029ad1a23be2f4bce117fd321cbd23a2014b)
    #3 0x7dcf69c278b8 in __libc_start_main (/usr/lib/libc.so.6+0x278b8) (BuildId: d320029ad1a23be2f4bce117fd321cbd23a2014b)
    #4 0x5ec9253da0e4 in _start (/tmp/sandemo/heapbug_asan+0x10e4) (BuildId: c2310dfe7cf58d4a17b450ad7134f339b1acc436)

SUMMARY: AddressSanitizer: heap-buffer-overflow (/tmp/sandemo/heapbug_asan+0x1331) (BuildId: c2310dfe7cf58d4a17b450ad7134f339b1acc436) in main
Shadow bytes around the buggy address:
  0x79ef68ddfd80: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
  0x79ef68ddfe00: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
  0x79ef68ddfe80: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
  0x79ef68ddff00: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
  0x79ef68ddff80: 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
=>0x79ef68de0000: fa fa 00 00[fa]fa fa fa fa fa fa fa fa fa fa fa
  0x79ef68de0080: fa fa fa fa fa fa fa fa fa fa fa fa fa fa fa fa
  0x79ef68de0100: fa fa fa fa fa fa fa fa fa fa fa fa fa fa fa fa
  0x79ef68de0180: fa fa fa fa fa fa fa fa fa fa fa fa fa fa fa fa
  0x79ef68de0200: fa fa fa fa fa fa fa fa fa fa fa fa fa fa fa fa
  0x79ef68de0280: fa fa fa fa fa fa fa fa fa fa fa fa fa fa fa fa
Shadow byte legend (one shadow byte represents 8 application bytes):
  Addressable:           00
  Partially addressable: 01 02 03 04 05 06 07
  Heap left redzone:       fa
  Freed heap region:       fd
  Stack left redzone:      f1
  Stack mid redzone:       f2
  Stack right redzone:     f3
  Stack after return:      f5
  Stack use after scope:   f8
  Global redzone:          f9
  Global init order:       f6
  Poisoned by user:        f7
  Container overflow:      fc
  Array cookie:            ac
  Intra object redzone:    bb
  ASan internal:           fe
  Left alloca redzone:     ca
  Right alloca redzone:    cb
==384225==ABORTING
[exit 1]
```

The report is long, but its sections are fixed; let's go top to bottom. The blank lines split it for us too: the error block, the location-and-allocation block, the summary block, the shadow memory block, one section per block. The run of equals signs at the beginning is the separator; the main event is on the second line: `ERROR: AddressSanitizer: heap-buffer-overflow`. The class of error is written right into the name — heap is heap, buffer overflow is a buffer going out of range, and together it's a buffer overrun on the heap. A precisely named class has precise benefits: look up docs with it, search for problems with it, both line up.

That same line has a few groups of numbers; let's identify them one by one. `==384225==` is the process ID, the address the offending access pointed at is `0x79ef68de0020`, and pc, bp, sp are three values for the instruction position and stack position at the moment of the error — useful for deep investigation, though for daily reading the class is enough.

`READ of size 4` says what the operation was; let's turn it around: one read, width 4 bytes, exactly one int. Match it against the code — the `printf` line reads `data[4]`, and what it reads is one int. The `thread T0` at the end of the line is which thread the error happened on; our program is single-threaded, so T0 is the main thread.

How far out of bounds it went, let's look at the line the report gives for that on its own: `0x79ef68de0020 is located 0 bytes after 16-byte region`. In plain words: the offending address sits 0 bytes past the end of a 16-byte allocation region; "0 bytes after" literally means 0 bytes after, i.e. flush against the end. The `[0x79ef68de0010,0x79ef68de0020)` in brackets is that region's start and end; the closing parenthesis means inclusive start, exclusive end — the end address itself isn't in the region, and the offending address lands right on the end. That 16-byte region is exactly what `new int[4]` allocated, index 4 steps exactly one cell past the end, and the report and the code fit together without a gap.

The section that starts `allocated by thread T0 here` is worth more; let's read it frame by frame: who allocated the offending memory — the stack trace, one line per frame. Frame 0 is in ASan's runtime library libasan; the allocation is already its business. Frame 1 is already main, exactly the `new int[4]` line. The frames further down are the program's startup path: `__libc_start_main` and the frame before it come from libc (look closely at the BuildId in those two frames' parentheses — different from the program's own artifacts, each artifact carries its own identifier), and `_start` at the very bottom is the program's own frame, BuildId the same as the two main frames. Startup-path frames appear in every program's report, no need to study them. Which access went wrong and where the memory came from — both ends are there. In a real project the call depth is deep, so the trace has a few more frames; read it top to bottom the same way.

The print being ordered before the delete has a visible benefit too: at the moment of the error the memory hasn't been released, so what allocated by gives is this very allocation, not another. Let's run the timeline too: allocate, fill, print and go wrong, with no other action between the three steps. The report's READ frame and allocated by frame give both ends of the timeline. If the order of print and release were reversed, things would differ; what the report looks like then, one run tells you.

The SUMMARY line folds the class, location, and function into one line — using it as an anchor when flipping through logs is the least work. After that come the shadow memory table and a legend, explaining how ASan marks memory state; the ins and outs of the table we'll look at next.

Shadow memory is where ASan keeps its checklist; let's take the key from the legend's first line: one shadow byte covers 8 application bytes. Which 8 bytes are touchable is recorded as 00, the marking zones on both sides of an allocation are recorded as fa. The row the arrow points at in the table is the shadow bytes near the offending address; the `[fa]` circled in brackets is exactly the position corresponding to the offending address, and the value fa says it landed on the allocation's marking zone. The table's shape, one word: each row starts with a shadow memory address, followed by 16 shadow bytes, which at one covering eight works out to 128 bytes per row. Runs of 00 up and down the table are regions you can access freely; runs of fa are the marking bands between allocations. Reads and writes have to pass the check; on a marking zone it's caught every time, and out-of-bounds can't hide. Shadow memory takes up space itself, folded into ASan's cost.

The offending row we can read one layer finer. Take `fa fa 00 00[fa]` group by group: the run of fa on the left is the marking band on the allocation's left, the `00 00` in the middle is exactly that 16-byte user region — one shadow byte covers 8 bytes, so 16 bytes is exactly two — and the fa in brackets is the marking zone the offending address stepped on. Put this row next to the located line and the allocation's layout matches on both sides. The table and the main body each cover one end; for ordinary report reading, identifying the class and the scene in the main block is enough, and to trace the memory layout to the bottom you come down into the shadow table.

The word redzone appears several times in the legend: heap, stack, and global variables all call their marking zones by that name, and they do the same kind of job — fencing off what shouldn't be touched. The legend also has a range of values 01 through 07, said to be the case where part of the 8 bytes is accessible; we don't hit it in this article and won't expand. The other values you'll meet in other reports later; come back and check them against the legend.

Let's also cover how the process wraps up: the report's last line ABORTING announces the abort, exit code 1. One detail worth matching: the report doesn't print `0`. The bare version printed the garbage value; the ASan version stopped the access before the read happened, so the garbage never got into the program at all. The printing read went wrong, the process stopped on the spot, the `delete[]` line never got its turn, and once the process exits, memory that wasn't released is swept up by the OS all at once. The process aborted, but the scene stays in the output as text; flipping through logs afterwards you can still read it. Article 1 said static analysis's warnings can't stop a build; this is the other extreme — the runtime report not only comes out, it directly flips the process's exit result to failure. Scripts and pipelines see 1 and know this step went wrong; the error can't slip by.

We wrote a few lines of program and got dozens of lines of report, from the equals-sign line to ABORTING, all of it present — this is the shortest sample. In a real project the allocation site is far away and the call depth is deep, so the report only gets longer, and the order of sections is exactly the same. Long isn't scary: recognize the first few sections and read the rest the same way.

Run the same binary repeatedly and the report comes out every time, only the addresses are new. This example's out-of-bounds is written in, every run reaches the same position; it's not a flaky problem that needs luck. Rerun it a few times and this is the stable shape you see.

A few things the report doesn't say either: it doesn't give source line numbers, only the function name plus offset in the frame — how many lines main in `heapbug.cpp` is, reading it against the code isn't hard. Nor does it say how long the process lived, or which millisecond after startup the error happened — don't ask the report those. In a big project, to get the report down to line numbers you add debug symbols to the compile; that layer isn't covered here.

There's a grip for reading long reports too, we've got one for you: the class sets the nature, READ and located set the scene, allocated by sets the origin — with those three in hand you can act, and the rest of the sections can wait. To actually watch the process step by step is the debugger's job; ASan's benefit is that nobody has to stand watch — the report prints the scene itself. The information one report gives, assembled by hand-printing, would take several rounds and might still not be complete; the time saved there is the check's value. The first time through a long report takes longer than writing the code — don't be discouraged; the report's sections are fixed, and after two reads a glance at the class tells you where to go. In a real project, seeing heap-buffer-overflow, the direction for the fix is already settled before you start: check the index, check the length computation, and you're close.

The boundary is out in the open: ASan covers more than out-of-bounds reads; what this article measured is the heap-buffer-overflow class, and other kinds aren't covered. If you're in a hurry to know what else it covers, the docs page at the end has the complete list — checking it beats guessing. The class name's two dimensions, let's identify them too: the region comes first — heap is heap, stack and global are the stack and global areas, all of them in the legend. Whether the access is a read or a write is marked on the READ line: read means a read went wrong, write means a write went wrong. Read it along the two dimensions of region and read/write and the class lines up.

One expectation to hold: reporting and stopping is its temperament — it stops at the first error, and errors later in the same program only get their turn after the first one is fixed. On an old project turning the check on for the first time, reports may come in batches; go through them directory by directory or module by module, and don't expect to clear them in one breath.

Put the two screens side by side and the difference is right there: the bare run read a garbage value and kept running; with ASan on it's a clear report with exit code 1 — the class, the width read, how far out of bounds, where the memory came from, all written down.

Let's go back to the dangling example from article 1: the bind and the use were two lines apart, and static analysis settled it on paper. The out-of-bounds here only becomes true the moment the address is computed; on paper it can't be settled — it has to really run, and get to that step, to show up. When to use which path — the reason for the division of labor is right here. The moment of action differs too: static analysis can report without waiting for the program to run; ASan's report has to wait for the program to reach the step where it goes wrong. Run both, and someone's watching while you write code and after it runs.

After fixing, keeping a trace follows the same route as the earlier articles: put the report in the log, keep the output before and after the change in the record, and half a year later flipping back we can still match how it was handled at the time.

How to fix it? Change the index back into the legal range, or loop through 0 to 3 — both are proper. Rerun with the ASan build after the change: the report disappears and the exit code is 0, which says the fix is right. What it looks like after the fix, one run tells you; we don't give output we haven't run.

::: warning Reading 0 is not the fixed manifestation of this kind of bug
This time the read happened to be 0 — that was the content of that memory at the time. Try the same kind of bug with another program and you may read a different value, or several runs in a row may look normal. So "it ran, exit code 0" can't serve as proof that nothing went wrong.
:::

## UBSan: the overflow shows up

Let's move the second bug over to arithmetic. ASan catches memory access going wrong; arithmetic problems it doesn't check — UBSan is what checks arithmetic. `ubbug.cpp` in full, matching the example character for character:

```cpp
#include <cstdio>

int main() {
    int value = 2147483647; // INT_MAX
    value = value + 1;      // 有符号溢出：未定义行为
    std::printf("%d\n", value);
    return 0;
}
```

Let's read it line by line. `int value = 2147483647;` hands `value` the largest value an int can hold; the `INT_MAX` in the comment is the macro name for that maximum in C++, formally defined in the `<climits>` header, and the example writes the literal directly — the value is the same, and it saves one line of include. On common platforms int is 32 bits, and the representable range is -2147483648 to 2147483647; the wrap value measured on this machine lands exactly on the two endpoints. Writing out a literal this large in a real project is uncommon; more often a big number falls out of another expression, and the report still points at the offending expression line, the same way.

Next line: `value = value + 1;` takes the maximum and adds 1, giving 2147483648, which int can't hold; the comment marks "signed overflow: undefined behavior" at the end of the line, and the problem is right at this step. The print and the return are written as usual; the program never planned to stop for this addition. Writing it `value += 1` or `value++` is the same addition, equally out of range.

Signed integer overflow is undefined behavior in C++; let's unpack undefined behavior. It means the language standard doesn't specify what the program should do at this moment — the result is left to the compiler and platform, and the standard doesn't even guarantee "some value must be produced".

Undefined behavior has another layer: the compiler is entitled to assume it doesn't happen. On that assumption, optimization can be done freely, so the result seen in a bare run varies with the machine and platform, and can also vary with the optimization level. That's exactly why we set the bare run's optimization level to `-O2`, close to the level release builds commonly use, to see how it behaves under optimization:

```terminal
$ g++ -std=c++20 -O2 ubbug.cpp -o ubbug && ./ubbug
-2147483648
[exit 0]
```

It printed `-2147483648`, exactly int's minimum, looking as if it wrapped from the maximum around to the minimum, exit code 0. How to read this: since the standard doesn't specify the result, the wrap we see is only one possible manifestation under this machine, this compiler, this optimization level; change any one of them and it isn't guaranteed to still be that. The number a bare run gives can serve as an observation, not as what ought to be.

Why compilation and running let it through, let's look too. On the left is the variable value, just assigned the maximum; on the right the literal 1; both operands are legal ints on their own, the addition itself is a legal operation, and what's out of range is the result of the operation — and that result only gets computed at runtime, and in a default build nobody checks it. Someone might ask why the compiler, which can see this assignment, doesn't just compute it and refuse to compile. The language doesn't require the compiler to stop a legal addition, and measured, it indeed didn't; it put the operation into runtime as-is. Same as in the ASan section: the position that goes wrong only becomes true once the program reaches it.

The instruments differ too; let's look separately. ASan inserts checks around memory reads and writes; UBSan inserts them around arithmetic, type conversions, that class of operations — each minds its own ground. That's why the two reports are so differently shaped: one is a complete file on a memory scene, one is a one-line notice of the behavior going wrong.

Now let's turn UBSan on. `-fsanitize=undefined` carries a group of checks for undefined behavior; signed overflow is one of them, and what this article measured is the signed-overflow class, the rest not covered. Bring `-fno-sanitize-recover=all` along too; what it's for we'll say after reading the output. The `all` at the end means it applies to all checks, not just the overflow class:

```terminal
$ g++ -std=c++20 -O0 -fsanitize=undefined -fno-sanitize-recover=all ubbug.cpp -o ubbug_ubsan && ./ubbug_ubsan
ubbug.cpp:5:11: runtime error: signed integer overflow: 2147483647 + 1 cannot be represented in type 'int'
[exit 1]
```

Let's read the error line as written. `runtime error` is the prefix UBSan reports with — it means it was found only at runtime; this class of error isn't reported at compile time. The whole line is split by colons: location, error prefix, class, detail — read it piece by piece. The start is the location, file, line, column; `ubbug.cpp:5:11` anchors the error at line 5's assignment, the column points at the assignment itself, and the addition that triggers it follows on the right of the equals sign. After that comes plain language: signed integer overflow, 2147483647 + 1 cannot be represented in type 'int' — this result doesn't fit in int. The number is written exactly as the literal in the code, zero cost to cross-read. The program stops at this step, exit code 1. The layout, one word: this report starts with the location, without ASan's process ID and big title; the two kinds of report each have their own style.

The meaning of cannot be represented in type 'int' in the error text, let's state directly: 2147483648 goes past what int can represent and can't be put into an int no matter how you compute it; the error text and the code say the same number, so reading them against each other is one step, not two.

Compare it against ASan's big report: here one line of error and it's done. It checks the behavior itself; saying clearly which step went wrong is enough — unlike memory errors, which also need addresses and an allocation scene. One long, one short, each with its reason. The error line carries no stack trace either: it wants the location, not the scene, and that's exactly where its lightness comes from. The error text is English; our plain translation is only a reference — matching the report to code and looking things up all go by the original.

A one-line report is also easier to search in logs: use `runtime error` as a keyword and every error in the whole log comes out at once, no flipping through sections as with ASan.

The column number deserves a word too. This path's error anchors on the assignment; change the source and the line and column follow, so matching someone else's report to code has to be against the same source.

What the same program does without that half option, let's build a contrast:

```terminal
$ g++ -std=c++20 -O0 -fsanitize=undefined ubbug.cpp -o ubbug_recover && ./ubbug_recover
ubbug.cpp:5:11: runtime error: signed integer overflow: 2147483647 + 1 cannot be represented in type 'int'
-2147483648
[exit 0]
```

We see the same error line reported, and after that the program keeps running, prints `-2147483648`, exit code 0. UBSan's default working mode is to report and then keep executing; this default is called recover mode — recover means to restore, to resume from the offending point and run on. `-fno-sanitize-recover=all` turns that off: report and stop. The two executables are named `ubbug_ubsan` and `ubbug_recover`, two behaviors of one source, and sitting them side by side for contrast is just right.

Continuing after reporting has its price too, let's say it clearly. The value after overflow is still in the program's hands being passed along; what printf prints is it, code after it keeps computing with it, and the error travels along. Stopping at the report cuts exactly the passing-on: go wrong and don't go further.

Stopping at the report also means one more thing worth knowing: it stops at the first error, and the errors after it aren't visible. A program with two overflows planted in it shows only the first in one run; fix it and rerun and the second gets its turn. recover mode doesn't have that problem — one run reports many, which is the reason to use it during debugging to see the whole picture.

The places where we most easily go out of range when writing code are a countable few classes: a counter that keeps accumulating, a loop's boundary condition, doing arithmetic with external input. Thinking one step ahead about the boundary when writing this code, and running with UBSan as a backstop, puts two lines of defense up together. There's also a preventive route at the spelling level: switch to a wider type when operating near the maximum, or leave headroom at the boundary.

One more thing to notice: both UBSan commands use `-O0`, a different level from the bare run's `-O2` — don't mix levels when comparing outputs. When debugging we run under `-O0` anyway, and that's exactly the scenario UBSan's checks are used in.

The two modes have their own places; let's take them separately. During debugging use the default recover — after one error is reported the program can keep running, and whether there are others can be seen in one round. To use the check as a gate, where going wrong means you must not go further, add `-fno-sanitize-recover=all`.

We're done comparing these two outputs; sum it into one sentence: the wrap a bare run gives isn't reliable, the reason lying in those three letters "undefined" — the standard gives no guarantee. What UBSan does is state clearly "this is undefined behavior": at which line and column, what operation, what type, reported as-is.

There's a convention for verifying after the fix too. Change the addition so the result fits, then run all three commands: the bare run prints the correct number, both UBSan runs report nothing more, the exit code is back to 0 — only then is it clean. All three outputs matching is more solid than looking at one run, and this way of verifying works for other bugs you fix later too.

There's an order for reading the three outputs too; let's arrange a readable one. First the stop-on-report one, cleanest — the error line plus exit code all in view. Second the recover one, with the continuing part added, showing the difference between the default behavior and the switch. Last the bare run, to look back and understand how these errors slipped by without checks. The order isn't absolute; with all three in hand, any order reads fine. The benefit of this set of contrasts, one word: three commands, three behaviors, who says what at which level, all in their own outputs, so you don't have to piece it together from memory when you flip back.

Where the number comes from and where it goes — the report only reports the last out-of-range step; tracing the origin back is your reading of the code, and both sides together are what works.

The overflow prototypes common in real projects are the three counted at the start: a counter that keeps accumulating, a loop's boundary condition, arithmetic with external input — all favorite hiding places for this kind of problem.

Both bugs are done here; let's look at them together — the common point is that a default build lets everything through, nobody stops it, and the two switches make up exactly the missing stretch of checking.

Where does the exit code come from? main returns normally and the return value is the process's exit code; both programs end with `return 0`, so the bare-run exit code we see is 0. ASan, when aborting the process, changed the exit code to 1 — that's where the failure a pipeline sees comes from.

## Cost and usage

The checks' price isn't free. Instrumentation wedges verification logic into the generated code, and ASan also moves memory allocation and release into its own runtime library, so a program with it on does more work at every step than a bare run; shadow memory takes up space too, and it lives with the process — gone when the process exits, nothing left on disk.

The cost lands in two places: slower run, bigger binary. The source is visible too: every memory access is verified before and after, small per instance, noticeable once there are many. How much slower and how much bigger follows the project and the compiler options; this article did no measurement, and we don't make numbers up. If after turning it on you feel the program get sluggish and bigger, that's normal, not a misconfiguration. Build both executables and compare their sizes and you have a number.

With the price on the table, the convention for using it is clear too. Keep it on during daily development so errors show up during development, where fixing is cheap — the report points at the few lines just written, and the memory of them is still warm. Slower during development is trading runtime for certainty: the investigation time one out-of-bounds read eats in an unchecked build is usually far more than the check's own cost.

Performance measurement and release builds, we leave it off. Measuring performance wants the real speed without instrumentation; release builds want size and speed not carrying the check's cost. How to split the levels, [CMakePresets.json][presets] already compared the Debug and Release levels — the Debug level used for development is exactly where these switches belong. How to write the switches into the build: the asan preset example in the CMakePresets.json article is a ready-made shape — put the switches in `CMAKE_CXX_FLAGS`.

The two checks can be on at the same time; the spelling is `-fsanitize=address,undefined`, two names in one option, the worry-free way. Picking by suspicion works too: for memory things turn ASan on, for arithmetic and undefined behavior turn UBSan on, and the report is cleaner. This article's two examples ran separately; the combined run's output wasn't measured, so here we give only the spelling, not a combined report. `-fsanitize`'s granularity is a group at a time; what this article uses is whole-group on, and finer per-check spelling is out of scope here — check the docs page at the end when needed.

Its division of labor with static analysis, the [previous article][prev] laid out: static analysis doesn't run the program and reports spelling, Sanitizer has to really run to report runtime matters; the two complement each other, so we keep both on. The load isn't equally heavy either: static analysis has "the rule is right but doesn't apply to this project" cases that need a human judgment; Sanitizer reports things that really ran, and when they come you fix them per the report.

It also fits with chapter 4's testing. Tests check behavior; Sanitizer checks the memory and arithmetic behind the behavior — run the same set of tests and you check deeper than just looking at whether the result is right. Run the tests on a checked binary and the report flips the exit code to 1, and the test records a failure along with it. But paths the tests don't touch, Sanitizer can't reach either; it doesn't write tests for us.

This toolset has one more member, TSan, specifically for data races; the switch is `-fsanitize=thread`. Not measured on this machine, so no functional detail here; knowing the name is enough.

The daily rhythm can go like this: run tests and integration with the checked build, measure speed and performance with the unchecked build; both builds coexist, each doing its own job, neither in the other's way. Your daily routine of opening the editor and writing code doesn't change; what changes is that the compiled program has checks running along with it.

The checks don't disturb a normal program either: paths with no error run as usual, the exit code is 0 as usual. That's also the confidence for turning the switch on in a project — with it on, the parts without problems run as usual, and the parts with problems surface on their own.

Cross-compilation also commonly uses GCC, the same family, and the switches follow the toolchain; but this article's measurements are all on the machine we develop on, nothing ran on the embedded side, and we make no claim.

## Putting it into a project

Using the checks as a gate in CI belongs to chapter 6, not covered here. What's actionable right now is at hand: add these two checks to the build used for development, run the project through the tests and scripts you normally run, and fix what gets reported per the report. Fix reported errors on the spot, or note them down and put them in the backlog — don't let them pile up; pile them up and you're back to the old road of ignoring warnings, the scene article 1 described.

A practical way to confirm the checks are really on, we have one for you too: run once and look for the report; a report coming out is evidence it's on. What the config file says and what actually compiles are two layers; seeing the report is what counts.

The configuration's cost is one-time. Write the switch into the build config and every build carries it automatically after that one write; what's left afterwards is reading reports and changing code — this investment is spent once.

Sharing a report with people has a convention too, one reminder: paste it into an issue or send it to a colleague without trimming the original — the addresses, BuildIds, and other messy-looking parts are also helping people recognize the scene, and with the context complete it's easier for them to pick up.

When we want to act, start from one small thing: pick one test target you run often, turn ASan on, run it once, and fix per the report — the report disappears after the fix, and that step has landed. The rhythm of changing is the same as UBSan's stop-on-report: one at a time, run after each change, and the next surfaces on its own. No need to do it all at once; adding both switches together works too — if the racket is too much, one at a time, run a few days with one, and add the other once used to it.

From example to project there's one step in between: in the example the switches are written by hand on the command line, so you can see each switch's effect. In a project you don't do that — the switches go into the build config, written once and the whole project follows. The convention for the switches is worth writing into the project's own documentation too, so everyone configuring it uses the same set, and a new colleague can hook up by following the doc. The release config needs one more look: confirm the checks didn't get mixed in, and don't let the release artifact go out carrying the checks' cost.

Chapter 5 has later articles on formatting and automation that string this chapter's tools into a process; the lineup is on the [chapter index][ch05-index], subject to the planned updates — we just keep the direction in mind, not covered here.

Both scenes in this article are walked; you have two switches, a way to read two reports, and a starting point for action. What's left is to build once and run once in your own project — the report will do the talking for us.

## On reproducible output

The commands and output pasted here come from one measured run: WSL2, GCC 16.2.1, 2026-11-29. WSL2 is the Linux environment inside Windows; running in another Linux environment, the chain is the same one. The date is marked so you know how fresh the convention is — tools upgraded after a while may shift a wording or two. The experiment files were in `/tmp/sandemo` at the time; yours come out at your own path. The commands used two different executable names for bare and checked, `heapbug` and `heapbug_asan`, so the two binaries don't overwrite each other — following along saves you a rebuild too. With a different GCC version, a wording or two in the report may differ slightly; the structure is still this one, and what article 1 said about clang-tidy applies here the same way.

A batch of things in the ASan report differs on every compile: the offending address `0x79ef68de0020` group, the pc, bp, sp register values, offsets like `+0x1331`, the BuildIds in parentheses, and process ID 384225. BuildId is an identifier the build artifact carries; each rebuild may give it a new value, and with a few logs piled up it's how you recognize which build a report came from. Offsets, like BuildId, travel with the binary: the same binary run repeatedly doesn't change them, only a rebuild does. The shadow memory table's addresses change too. Your report not matching the text at these positions doesn't mean you ran it wrong; matching structure is enough.

Let's look at the part that doesn't change: the report's textual structure is the ERROR line, the READ line, the located line, the allocated by trace, the SUMMARY line, then the shadow memory table and legend — the order and wording are both stable. UBSan's error line carries file, line, column; `ubbug.cpp:5:11` doesn't move as long as the source doesn't, and the error line's text is generated by the compiler, equally stable.

The UBSan section's bare-run output needs a note too: wrapping to `-2147483648` is this machine's behavior under `-O2`; if you switch machines and the number doesn't match, that's no surprise — the two error lines' text and position are what to match. The `ubbug_ubsan` and `ubbug_recover` built by the two UBSan commands also don't overwrite each other, same as the heapbug pair.

The `[exit 0]` and `[exit 1]` in the text — one word on the convention: they are the exit codes checked after each run, recorded one by one, not guesses; what you check should match.

When you match the text against the output, do it like this: for ASan match the class and the structure — the class reads `heap-buffer-overflow` and the multi-section report order doesn't change, that's a match. For UBSan match the error line's original text and position — the wording identical and `5:11` not moving is a match. When numbers don't match, look back at whether the level or the command was written differently.

## Accompanying examples

The examples live under `code/examples/vol7/sanitizer/`; let's go through the three files:

- `heapbug.cpp`: reads `data[4]` after `new int[4]`; the bare run prints `0` and exits 0; with ASan on it reports `heap-buffer-overflow`. The example has no build system; compiling the single file by hand is enough, and the projectized hookup is covered in chapter 1's CMake articles.
- `ubbug.cpp`: signed overflow of `INT_MAX + 1`; a bare `-O2` run wraps to `-2147483648`; with UBSan on it reports `signed integer overflow`. Both the recover and the stop-on-report ways of running have commands in the text.
- `README.md`: all five commands used in the text are recorded in it, consistent with the text; the order for cross-reading the three outputs just follows the text.

If you want to walk it by hand, go into the example directory and run the commands per the README; reading the reports against the text is enough. There's also a small place to change left as an exercise: switch `int` to `long long` and 2147483648 fits, and this error disappears along with it — rebuild, rerun, and you have a number.

If you can't reproduce the text's phenomenon, don't panic; check two things: whether the command matches the README character for character, and whether the level matches the text. If both match and it's still off, it's most likely a tool version difference — go by the report on your machine, and read it per the text.

The route to practicing report reading is plain too: take the examples at hand and run them repeatedly, change a line, rebuild, rerun, and watch the report change along — that's how we came to read it fluently.

## References

- [GCC manual's Instrumentation Options page][asan-docs]: `-fsanitize=address`'s usage, compile options, and runtime environment variables are all here; this article used only the most basic switch.
- [GCC manual's Instrumentation Options page][ubsan-docs]: `-fsanitize=undefined` and `-fno-sanitize-recover` are documented on the same page, and recover's default behavior also goes by this page.

[prev]: 01-static-analysis.md
[coverage]: ../chapter04-testing/05-coverage-and-embedded-testing.md
[presets]: ../chapter01-cmake-fundamentals/04-cmake-presets.md
[ch05-index]: index.md
[asan-docs]: https://gcc.gnu.org/onlinedocs/gcc/Instrumentation-Options.html#index-fsanitize_003daddress
[ubsan-docs]: https://gcc.gnu.org/onlinedocs/gcc/Instrumentation-Options.html#index-fsanitize_003dundefined
