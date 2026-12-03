---
title: "Profiling Basics"
description: "When the program runs right but slow, breakpoints don't help. Two programs that differ by one reserve line take us through time, perf stat, perf record, Callgrind, and gprof, to see what each measurement method can and can't show, and then we measure again after the fix"
chapter: 7
order: 3
tags:
  - host
  - cpp-modern
  - advanced
  - 实战
difficulty: advanced
platform: host
cpp_standard: [20]
reading_time_minutes: 22
prerequisites:
  - "vol7 ch03 01: GDB and LLDB"
  - "vol7 ch03 02: Advanced Debugging"
  - "vol7 ch00 04: CMakePresets.json — from old-style cmake -D to reproducible --preset"
related:
  - "GDB and LLDB"
  - "Advanced Debugging"
  - "A C++ Project from Code to Delivery"
translation:
  source: documents/vol7-engineering/chapter03-debugging/03-profiling-basics.md
  source_hash: bdfcf7d60c42ba1ebd15fc8e122206b88b3ff6760a28a292213c92bf4b657d93
  translated_at: '2026-12-03T16:17:05+00:00'
  engine: deepseek-flash
  token_count: 4133
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# Profiling Basics

In the previous article, [Advanced Debugging][advanced], we had several ways to make a program stop: core keeps the memory from the moment it crashed, a watchpoint waits for some value to change, record writes down the path the program walked, thread stacks show who's holding the lock, and gdbserver splits the debugger and the program onto two computers. The common move in all of these is to stop the program and look at the state at that moment. That set of moves treats a program doing something wrong.

## The program runs right, just slow

But some programs get every line right, and are simply slow. Stop on a line and that line itself is fine; put down a breakpoint and, apart from pressing continue a few more times, you can't ask it anything. The second introductory article, [A C++ Project from Code to Delivery][intro-two], puts debugging and profiling on the same link: the program runs wrong, or it runs slow. The two previous articles, [GDB and LLDB][gdb] and [Advanced Debugging][advanced], handle the first half; this article takes the second.

Slow can't be guessed by eye. Where a piece of code actually spends its time and where it looks suspicious while we read it often don't line up. Change a version based on a guess, and you may have wasted the change and broken a spot that was right. Measured numbers are the basis for the next step. Using tools to measure where the time goes is called profiling, and that's what this article does. This is also where profiling differs most from debugging: debugging lets you see state, profiling lets you see time and events.

`slow.cpp` and `fast.cpp` are under `code/examples/vol7/profiling/`, and do the same thing: both call `repeat`, run 200 rounds, each round glues a million characters into a `std::string`, and at the end both print `total 200000000`. The two files differ by one line; where they differ and why, we'll look at them side by side when we get to the fix. This article takes slow and fast through four measurement methods, then checks them with gprof. The build commands and the commands for each measurement method are in the README in the same directory, and the sessions pasted in the text were run from there.

## Timing: how much slower, and in which stretch of time

We build both programs with `-O2 -g`. `-O2` has the compiler optimize, `-g` writes line numbers and variable names into the executable, and that's what Callgrind later relies on to attribute instructions to source lines. The commands are these two:

```terminal
$ g++ -std=c++20 -O2 -g slow.cpp -o slow
$ g++ -std=c++20 -O2 -g fast.cpp -o fast
```

After building we measure with the shell's `time`. `time` runs a command and at the end prints three lines: `real`, `user`, `sys`. real is the wall-clock time from process start to exit, user is the CPU time the command spends in user mode, sys is the CPU time the kernel spends working on its behalf. This machine has no `/usr/bin/time`, so we use the shell's built-in keyword, which prints exactly those three lines, real/user/sys.

```terminal
$ time ./slow
total 200000000

real	0m0.346s
user	0m0.124s
sys	0m0.199s
```

```terminal
$ time ./fast
total 200000000

real	0m0.114s
user	0m0.107s
sys	0m0.000s
```

We put the two side by side and the difference is clear. slow's real is 0.346 seconds, user 0.124 seconds, sys 0.199 seconds. fast's real is 0.114 seconds, user 0.107 seconds, sys 0.000 seconds. In slow's wall clock, sys takes 0.199 seconds, more than user. fast's sys is 0.000 seconds, and nearly all the time is in user mode.

Look at slow's user-mode time: only 0.017 seconds more than fast's, and the extra 0.199 seconds is time the kernel spends doing things for it. Both programs do two hundred million push_backs, the user code doesn't compute any extra, and the slow stretch is mostly recorded under sys.

From timing we get two things: how much more, and in which kind of time. It can't give a function name, and it can't say what the kernel is doing during those 0.199 seconds. Next we switch to counters, and let the counter report the events that happened one by one.

## perf stat: the counters put page faults into numbers

Where the 0.199 seconds of sys goes, `time` can't say; we switch to perf stat to answer. It runs a command and collects the performance counter statistics, and that's how the manual defines it. Counters are maintained by the CPU and the kernel; they add one each time an event happens, they aren't periodic sampling. perf stat runs a command and arranges the counted numbers into a table.

We run both programs:

```terminal
$ perf stat ./slow
total 200000000

 Performance counter stats for './slow':

                 0      context-switches:u               #      0.0 cs/sec  cs_per_second
                 0      cpu-migrations:u                 #      0.0 migrations/sec  migrations_per_second
           138,770      page-faults:u                    # 322586.5 faults/sec  page_faults_per_second
            430.18 msec task-clock:u                     #      nan CPUs  CPUs_utilized
           262,794      branch-misses:u                  #      0.0 %  branch_miss_rate         (49.66%)
       608,107,935      branches:u                       #   1413.6 M/sec  branch_frequency     (66.70%)
       669,603,079      cpu-cycles:u                     #      1.6 GHz  cycles_frequency       (66.48%)
     2,992,745,124      instructions:u                   #      4.5 instructions  insn_per_cycle  (66.76%)
        53,788,315      stalled-cycles-frontend:u        #     0.08 frontend_cycles_idle        (67.10%)

       0.454621448 seconds time elapsed

       0.151409000 seconds user
       0.276322000 seconds sys
```

```terminal
$ perf stat ./fast
total 200000000

 Performance counter stats for './fast':

                 0      context-switches:u               #      0.0 cs/sec  cs_per_second
                 0      cpu-migrations:u                 #      0.0 migrations/sec  migrations_per_second
               624      page-faults:u                    #   5871.1 faults/sec  page_faults_per_second
            106.28 msec task-clock:u                     #      nan CPUs  CPUs_utilized
            41,620      branch-misses:u                  #      0.0 %  branch_miss_rate         (46.41%)
       601,995,287      branches:u                       #   5664.1 M/sec  branch_frequency     (64.28%)
       492,548,468      cpu-cycles:u                     #      4.6 GHz  cycles_frequency       (66.06%)
     2,972,220,957      instructions:u                   #      6.1 instructions  insn_per_cycle  (69.64%)
        30,075,815      stalled-cycles-frontend:u        #     0.06 frontend_cycles_idle        (69.72%)

       0.113399907 seconds time elapsed

       0.105081000 seconds user
       0.000000000 seconds sys
```

The table has a lot of columns, and this machine prints them oddly too: the CPU utilization on the task-clock line says `nan CPUs`, the branch-misses rate says `0.0 %` in both tables while slow's miss count is six digits. This article doesn't explain the formatting of those columns; we only look at the page-faults, instructions, and cpu-cycles three lines. The commands and numbers are pasted as they were, unchanged.

Line by line: page-faults is the page-fault count — the memory page the program accesses isn't currently in the page table, the kernel has to step in and fill the page, and each fill is counted. instructions is the number of instructions executed. cpu-cycles is the CPU cycle count; how many cycles a second on one core follows the frequency.

slow has 138,770 page faults, fast 624, a difference of more than two hundred times. Instruction counts, 2,992,745,124 against 2,972,220,957, differ by only about twenty million, less than one percent. cpu-cycles 669,603,079 against 492,548,468, we see slow is about thirty-six percent higher. time elapsed is 0.454621448 seconds against 0.113399907 seconds.

The instruction counts are almost the same, page faults differ by more than two hundred times, and the difference is mainly in sys. User-mode time is nearly the same; sys time lines up with the page-fault count, and the bulk is in filling pages.

That's as far as perf stat gets us. Which function caused the page faults, which push_back triggered the growth — it doesn't answer. It gives totals; locating takes the sampling in the next section.

## perf record: sampling to find hot functions

Do the two programs' hot spots land on the same function, and if so, where does the threefold difference in wall clock come from. To answer that, samples have to land on functions. perf record runs a command and records the profile into perf.data; the recording method is sampling: interrupt once every so often, write down which function the program was in at that moment, and when it finishes, group the samples by function. Functions with many samples are the hot spots we're looking for.

After sampling we look with perf report. The event perf samples by default is called `cpu/cycles/Pu`: `cycles` is CPU cycles, `P` is precise sampling, and the `u` at the end counts user mode only; the `:u` in `page-faults:u` and `cpu-cycles:u` in the perf stat table is the same qualifier. In the report `[.]` marks user-mode symbols and `[k]` marks kernel symbols. `--stdio` prints the report to the terminal, `-i` names the input file, `--no-children` doesn't fold child functions' cost into the caller, `--sort symbol` sorts by symbol, and `--percent-limit 1` keeps only rows at or above one percent. slow's session:

```terminal
$ perf record -o slow.data ./slow
total 200000000
[ perf record: Woken up 1 times to write data ]
[ perf record: Captured and wrote 0.059 MB slow.data (1489 samples) ]

$ perf report --stdio -i slow.data --no-children --sort symbol --percent-limit 1
# To display the perf.data header info, please use --header/--header-only options.
#
#
# Total Lost Samples: 0
#
# Samples: 1K of event 'cpu/cycles/Pu'
# Event count (approx.): 688081140
#
# Overhead  Symbol                                      IPC   [IPC Coverage]
# ........  ..........................................  ....................
#
    82.04%  [.] repeat[abi:cxx11](char, unsigned long)  -      -
     5.45%  [k] 0xffffffffa8001320                      -      -
     2.91%  [.] 0x000000000018f62b                      -      -
     1.20%  [.] 0x000000000018f654                      -      -


#
# (Tip: To compare hot regions in two workloads use perf record -b -o file ... ; perf diff --stream file1 file2)
#
```

We have fast run the same way:

```terminal
$ perf record -o fast.data ./fast
total 200000000
[ perf record: Woken up 1 times to write data ]
[ perf record: Captured and wrote 0.025 MB fast.data (598 samples) ]

$ perf report --stdio -i fast.data --no-children --sort symbol --percent-limit 1
# To display the perf.data header info, please use --header/--header-only options.
#
#
# Total Lost Samples: 0
#
# Samples: 598  of event 'cpu/cycles/Pu'
# Event count (approx.): 564715544
#
# Overhead  Symbol                                      IPC   [IPC Coverage]
# ........  ..........................................  ....................
#
    99.10%  [.] repeat[abi:cxx11](char, unsigned long)  -      -


#
# (Tip: To compare hot regions in two workloads use perf record -b -o file ... ; perf diff --stream file1 file2)
#
```

Of 1489 samples, 82.04% land in repeat. The report writes it as `repeat[abi:cxx11]`; the brackets hold the suffix GCC adds to C++11 ABI function names, and you read it as `repeat`. Of fast's 598 samples, 99.10% land on repeat too, and the first hot spot in both reports is `repeat`. The report header writes slow's sample count as `Samples: 1K`, which is rounding. slow's report also has 5.45% on a `[k]` address, and the other two rows have no symbol; this article doesn't explain those rows, we only look at the repeat line. fast's report has only the repeat line left, everything else is below one percent.

Let's stop here a moment: both times the first hot spot is the same function, yet fast's wall clock is only a third of slow's. Sampling didn't lie; the event perf reports is `cpu/cycles/Pu`, user-mode time is nearly the same, and the samples land overwhelmingly in repeat. The extra stretch in slow is in the page faults and the system calls that grow the string.

We have sampling answer which code is burning CPU; it can't answer which code is waiting on the kernel. The page-fault numbers are still in perf stat's output.

## Callgrind: counting instructions one by one

Let's get to know Callgrind; it's a tool of Valgrind. The manual has two sentences. The first:

> Callgrind is a profiling tool that records the call history among functions in a program's run as a call-graph.

The second says what data it collects by default, and we go on:

> By default, the collected data consists of the number of instructions executed, their relationship to source lines, the caller/callee relationship between functions, and the numbers of such calls.

Let's turn them over: Callgrind records the call relation among functions in one run as a call graph, and the data it collects by default is the number of instructions executed, the correspondence between instructions and source lines, the caller/callee relation between functions, and the number of such calls.

`Ir` in Callgrind's report is Instruction Reads, counting instructions executed. We run slow:

```terminal
$ valgrind --tool=callgrind --callgrind-out-file=slow.callgrind ./slow
total 200000000
==777043==
==777043== Events    : Ir
==777043== Collected : 3394530754
==777043==
==777043== I   refs:      3,394,530,754

$ callgrind_annotate --auto=yes --threshold=95 slow.callgrind | head -30
--------------------------------------------------------------------------------
Profile data file 'slow.callgrind' (creator: callgrind-3.25.1)
--------------------------------------------------------------------------------
I1 cache:
D1 cache:
LL cache:
Timerange: Basic block 0 - 990966252
Trigger: Program termination
Profiled target:  ./slow (PID 777043, part 1)
Events recorded:  Ir
Events shown:     Ir
Event sort order: Ir
Thresholds:       95
Include dirs:
User annotated:
Auto-annotation:  on

--------------------------------------------------------------------------------
Ir
--------------------------------------------------------------------------------
3,394,530,754 (100.0%)  PROGRAM TOTALS

--------------------------------------------------------------------------------
Ir                      file:function
--------------------------------------------------------------------------------
1,800,027,600 (53.03%)  /usr/include/c++/16/bits/basic_string.h:repeat[abi:cxx11](char, unsigned long)
  800,017,204 (23.57%)  /usr/include/c++/16/bits/char_traits.h:repeat[abi:cxx11](char, unsigned long)
  400,003,800 (11.78%)  slow.cpp:repeat[abi:cxx11](char, unsigned long) [/tmp/prof/slow]
  390,468,212 (11.50%)  ???:0x0000000000176380 [/usr/lib/libc.so.6]
```

In the table repeat is split into three rows, recorded on `basic_string.h`, `char_traits.h`, and `slow.cpp`, at 53.03%, 23.57%, 11.78%, and libc takes another 11.50%. The same function is split across several files because `push_back` and the character operations expand in headers, and instructions are attributed to whichever source file they land in. To work out repeat's total cost, we have to look at those rows together.

Now let's look at fast:

```terminal
$ valgrind --tool=callgrind --callgrind-out-file=fast.callgrind ./fast
total 200000000
==777411==
==777411== Events    : Ir
==777411== Collected : 3002864550
==777411==
==777411== I   refs:      3,002,864,550

$ callgrind_annotate --auto=yes --threshold=95 fast.callgrind | head -30
--------------------------------------------------------------------------------
Profile data file 'fast.callgrind' (creator: callgrind-3.25.1)
--------------------------------------------------------------------------------
I1 cache:
D1 cache:
LL cache:
Timerange: Basic block 0 - 600523350
Trigger: Program termination
Profiled target:  ./fast (PID 777411, part 1)
Events recorded:  Ir
Events shown:     Ir
Event sort order: Ir
Thresholds:       95
Include dirs:
User annotated:
Auto-annotation:  on

--------------------------------------------------------------------------------
Ir
--------------------------------------------------------------------------------
3,002,864,550 (100.0%)  PROGRAM TOTALS

--------------------------------------------------------------------------------
Ir                      file:function
--------------------------------------------------------------------------------
1,800,001,600 (59.94%)  /usr/include/c++/16/bits/basic_string.h:repeat[abi:cxx11](char, unsigned long)
  800,000,400 (26.64%)  /usr/include/c++/16/bits/char_traits.h:repeat[abi:cxx11](char, unsigned long)
  400,003,200 (13.32%)  fast.cpp:repeat[abi:cxx11](char, unsigned long) [/tmp/prof/fast]

--------------------------------------------------------------------------------
```

slow is 3,394,530,754 Ir, fast is 3,002,864,550; put the two together and we see slow is about 13% more than fast. Yet fast's wall clock is only a third of slow's.

Instruction counting is exactly right for comparing how much less the two versions compute, because it's deterministic: the same binary, the same set of inputs, and Ir is the same every time, no matter how busy the machine is. Its limit is just as obvious: Valgrind simulates execution in user mode, and the part after page faults and system calls enter the kernel it can't see. It's also slow to run; this article won't give a multiple, one run on the machine and you'll feel it. It can count instructions, it can't count how many pages the kernel moved for the program.

## gprof: one more sample with -pg

gprof's flat profile carries two columns: how many times each function was called, and how much time each call gets. It's another profiling tool from binutils; it needs the program compiled with `-pg`, records call counts at runtime, and writes the data into gmon.out at exit. The manual says profiling lets you know where the program's time goes and which function called which. The flat profile puts call counts and per-call time side by side, and it reads differently from the previous measurement methods.

Three commands, we run them as given:

```terminal
$ g++ -std=c++20 -O2 -g -pg slow.cpp -o slow-pg
$ ./slow-pg
total 200000000
$ gprof ./slow-pg gmon.out | head -40
Flat profile:

Each sample counts as 0.01 seconds.
  %   cumulative   self              self     total
 time   seconds   seconds    calls  us/call  us/call  name
100.00      0.12     0.12      200   600.00   600.00  repeat[abi:cxx11](char, unsigned long)

 %         the percentage of the total running time of the
time       program used by this function.

cumulative a running sum of the number of seconds accounted
 seconds   for by this function and those listed above it.

 self      the number of seconds accounted for by this
seconds    function alone.  This is the major sort for this
           listing.

calls      the number of times this function was invoked, if
           this function is profiled, else blank.

 self      the average number of milliseconds spent in this
ms/call    function per call, if this function is profiled,
	   else blank.

 total     the average number of milliseconds spent in this
ms/call    function and its descendents per call, if this
	   function is profiled, else blank.

name       the name of the function.  This is the minor sort
           for this listing. The index shows the location of
	   the function in the gprof listing. If the index is
	   in parenthesis it shows where it would appear in
	   the gprof listing if it were to be printed.
```

The copyright notice gprof prints after this has nothing to do with reading the numbers; we cut off at the end of the flat profile.

In the flat profile repeat takes 100.00%, self 0.12 seconds, 200 calls, 600.00 us/call. The 200 calls line up: main runs 200 rounds and calls repeat once per round. 0.12 seconds divided by 200 is 600 microseconds. The header prints `us/call` by the actual unit (microseconds per call), while the block of gprof's own explanation below the table still says `ms/call`; go by the header. gprof prints the sampling interval itself in the header, and we read it as given: `Each sample counts as 0.01 seconds.`, one sample counts as 0.01 seconds, and the seconds in the table are the sample count multiplied out.

gprof's samples land on the program's own code; the 0.199 seconds of sys in time it can't record, so don't use it to explain sys. Its 0.12 seconds and time's real 0.346 seconds shouldn't be subtracted directly either: the `-pg` build has extra instrumentation and isn't the same binary as the timed one, and the two numbers each say their own thing.

We use gprof for the call counts and the per-call time together; 200 calls and 600.00 us/call appear in neither time nor perf stat.

The three hot-spot tools we've used, perf record, Callgrind, gprof, all point at repeat.

## Measure again after the fix: one reserve line

The `[[gnu::noinline]]` on the function head keeps GCC from inlining it, so the `repeat` symbol survives in the report. We paste both programs' repeat in full. slow's:

```cpp
[[gnu::noinline]] std::string repeat(char c, std::size_t n) {
    std::string out;
    for (std::size_t i = 0; i < n; ++i) {
        out.push_back(c);
    }
    return out;
}
```

Now fast's:

```cpp
[[gnu::noinline]] std::string repeat(char c, std::size_t n) {
    std::string out;
    out.reserve(n);
    for (std::size_t i = 0; i < n; ++i) {
        out.push_back(c);
    }
    return out;
}
```

We compare the two and the difference is one line: `out.reserve(n)`. What reserve does is get the capacity to n in one go; after that push_back writes into this block of memory that's already big enough, the capacity stays sufficient, and it never grows again.

Let's go back to the version without reserve. The string starts empty, and whenever push_back finds the capacity insufficient it switches to a bigger block of memory: allocate a new one, move the old contents over, free the old one. By the time the length reaches a million characters, the number of switches isn't small, and each one moves everything again. Over 200 rounds, the allocations and moves multiply, and the pages the kernel has to fill come up too.

Switch to the fast version: page faults drop from 138,770 to 624, sys drops from 0.199 seconds to 0.000 seconds, real drops from 0.346 seconds to 0.114 seconds. User-mode time barely moves; what we see is 0.124 seconds against 0.107 seconds. The Ir Callgrind counts is also only a bit over ten percent less than slow's. reserve changed how memory is used, and not a line of the algorithm moved.

Measuring again after the fix matters as much as the measuring itself. Without measuring you don't know whether this line fixed it, or which stretch of time you saved. Seeing only that real went from 0.346 to 0.114, it's easy to think the algorithm got faster. With sys and page-faults dropping together, what was saved is that stretch of the kernel filling pages.

Measure, fix, measure again; the three steps cycle. This article only went around once, and the fix was only the one reserve line. In a real project, one round often turns up a different hot spot, and the next round starts from the new numbers.

## What each measurement method sees

We measured the same pair of programs with four rulers, each measuring its own thing. time gives totals and also separates user mode from kernel mode, so you see at a glance which side the time is lost on. perf stat gives counters, all counted as integers, good for pinning down the three items page faults, instructions, and cycles. perf record samples and groups samples by function, answering which code is burning CPU. Callgrind counts instructions, deterministic and repeatable, good for comparing how much less the two versions compute.

Looking back, we lay the four measurement methods' numbers together, and none of them is all-powerful. perf stat sees page faults, and function names aren't in its table. perf record can give functions, but kernel samples are only 5.45% and have no symbol, so the bulk of sys can't be attributed to a function. Callgrind can count instructions clearly, and it can't see page faults. time sees a bit of everything, and nothing in detail. Their numbers have to confirm each other: time's sys against perf stat's page-faults, perf record's hot spot against Callgrind's Ir; when they line up, only then can we say where slow is slow.

The flame graphs and the concrete optimization further on are in volume six, Performance Optimization; the entry is [Performance Mindset and Correctness First][vol6-mindset].

## About reproducible output

Look at the three lines `real`, `user`, `sys`: they float on every run, and the sample counts and percentages float too; what's pasted is one actual run, and the method of measuring is unchanged. The perf stat run is another run, and it takes time itself, so for the same slow, the wall clocks in the `time` and `perf stat` outputs don't line up; 0.346 seconds and 0.454621448 seconds are both real, just two runs.

We list the tool versions: GCC 16.2.1, perf 7.3.1-1, Valgrind 3.25.1, gprof 2.47 (GNU Binutils 2.47), WSL2 kernel 6.18.33.2. Timing uses the shell's `time` keyword (the reason is above), and what's pasted is the shell's `real`, `user`, `sys` three lines.

In Callgrind's output, the process numbers and the `/tmp/prof` path, and the kernel addresses in the perf report, change on another computer. Printing formats like `nan CPUs` and `0.0 %` also follow the version and the machine, and they don't affect the three lines page-faults, instructions, and cpu-cycles.

## The accompanying examples

We put the accompanying programs under `code/examples/vol7/profiling/`: `slow.cpp`, `fast.cpp`, and `README.md`. The README has the build commands and the commands for the measurement methods, and every session pasted in the text comes from them, all actual runs. The two programs differ by one line in `repeat`; you can diff them, or comment that line out and build again to measure it yourself.

## References

- [perf-stat manual][perf-stat]: the sentence on perf stat's positioning comes from here.
- [perf-record manual][perf-record]: the sentence defining perf record comes from here.
- [gprof manual, Introduction][gprof]: the sentence on gprof's positioning comes from here.
- [Valgrind manual, Callgrind][callgrind]: Callgrind's positioning and the data collected by default come from here.

[advanced]: 02-advanced-debugging.md
[gdb]: 01-gdb-and-lldb.md
[intro-two]: ../chapter00-engineering-intro/02-from-code-to-delivery.md
[vol6-mindset]: ../../vol6-performance/ch00-performance-mindset/index.md
[perf-stat]: https://man7.org/linux/man-pages/man1/perf-stat.1.html
[perf-record]: https://man7.org/linux/man-pages/man1/perf-record.1.html
[gprof]: https://sourceware.org/binutils/docs/gprof/Introduction.html
[callgrind]: https://valgrind.org/docs/manual/cl-manual.html
