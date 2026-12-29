---
title: "Advanced Debugging"
description: "Six situations where the program won't hold still, and how to investigate each: a crash you arrive after, a variable changed somewhere you set no breakpoint, execution that overshot, threads waiting on a lock, a program that isn't on this machine, and a problem that only shows up in the release build. That means core, watch, record, thread stacks, gdbserver, and how much you can trust the stack and variables under -O2"
chapter: 7
order: 2
tags:
  - host
  - cpp-modern
  - advanced
  - 实战
difficulty: advanced
platform: host
cpp_standard: [20]
reading_time_minutes: 24
prerequisites:
  - "vol7 ch03 01: GDB and LLDB"
  - "vol7 ch00 04: CMakePresets.json — from the old cmake -D way to reproducible --preset builds"
related:
  - "GDB and LLDB"
  - "A C++ Project from Code to Delivery"
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol7-engineering/chapter03-debugging/02-advanced-debugging.md
  source_hash: 1aeeb04e9d5d4d017f9f4f64af34fec5efd69053f28990e349ae8691654eadcf
  translated_at: '2026-12-29T06:42:49+00:00'
  engine: anthropic
  token_count: 6772
---

# Advanced Debugging

## The last article only caught the scene live; this one catches it cold

Both programs in the last article, [GDB and LLDB][gdb-lldb], we ran sitting right in front of the debugger. `vowels` stopped in `is_vowel`, `crash` stopped at the moment it received SIGSEGV; the breakpoint hits, your eyes are on the scene, and you print whichever variable you want. The program is in your hands, the state is in front of you, and that kind of debugging relies on being there.

The scene isn't always that obedient. The program may already be dead, the process gone, with nothing left but a core file sitting on disk. A variable may have been changed somewhere we set no breakpoint, while the line we're watching does nothing at all. Execution may already have walked past the function we want to look at, and when we want to glance back, the function returned long ago. The process may look stuck in a pile of threads, neither crashing nor producing a result, and we don't know which thread to stop. Or it may just be that at one moment one thread is waiting for the lock another thread holds, while the program itself still runs to completion.

The four above are still on this machine. Two more go further out: the program runs on a board, in a container, or on someone else's computer, and `run` won't start. The customer has only the release build, the problem shows up there, and what we have is the Debug build.

The five new programs are all under `code/examples/vol7/debugging/advanced/`, and we've given each one a way to investigate it. `report` crashes on the fourth record, `total` in `watch` gets written in three places, `history` runs past the point, `threads` has two threads fighting over one lock, and `remote` is left for gdbserver. All five are built with `-g -O0`, no CMake, and the commands are in the README. The `vowels` and `crash` from the last article stay where they were, untouched.

More commands than last time, but the thinking is the same one: make the program stop, and look at the state inside. When a situation won't stop, change the approach to make it stop, or bring the state from the moment it stopped over to where you are. We start with the hardest one: the program is already dead, but the scene is still there.

## After a crash: keep the scene

`report` is the first program in this article; we look at its four records. The first three each carry three integers; the fourth record's `values` is a null pointer. `summarize` reads `r.values[i]` one by one, and the fourth record is where it goes wrong. Running it bare prints nothing at all; the process just exits.

A core file records the memory image of a running process along with its process state, and the register values are in there too. We mainly use it for one thing: post-mortem debugging of a program that crashed outside the debugger. A crash produces a core file automatically, unless the feature is turned off by the user. By rights `report`'s crash should have left one behind, but that's not what happens on this machine.

We look at this machine's core configuration:

```terminal
$ cat /proc/sys/kernel/core_pattern
|/usr/lib/systemd/systemd-coredump %P %u %g %s %t %c %h %d %F %I
```

The pipe symbol at the start says core is handed to the program behind the pipe on standard input, and no core file appears in the process's current directory. We check this machine: the pipe program is at `/usr/lib/systemd/systemd-coredump`, the socket is listening too, but the kernel log gives us `coredump: ... pipe failed`, and there's nothing in `coredumpctl`. Running `report` bare gives:

```terminal
$ ./report
[exit 139]
```

Exit code 139 is 128 plus 11, and 11 is the signal number for SIGSEGV. No core was left; we search with coredumpctl, and it says:

```terminal
$ coredumpctl list
No coredumps found.
```

This machine's `ulimit -c` is 0, and raising it looks like it should be enough. We tried:

```terminal
$ ulimit -c unlimited
$ ./report
[exit 139]
$ coredumpctl list
No coredumps found.
```

We didn't find a core file in the current directory either. `ulimit -c unlimited` doesn't always help, and the reason lies in the pipe form of core_pattern.

Let's look at core's default name: core or core.pid, written into the process's current directory. `ulimit -c` changes RLIMIT_CORE; when core_pattern starts with a pipe symbol, the kernel hands core to the program behind the pipe on standard input, and this limit is ignored. On a systemd machine core usually ends up in /var/lib/systemd/coredump/, viewed with `coredumpctl list` and retrieved with `coredumpctl dump <pid> -o core`. This machine's pipe didn't catch it, so neither route produces anything. The pipe program existing doesn't mean core can be written; here we're the example. In a controlled environment you can change core_pattern, or turn off systemd's takeover, and this article won't go into that.

Not getting it on the machine doesn't mean the route is closed. We run the program to the crash inside GDB and have it write the scene to a file. `-batch` makes GDB exit once it's done, and `-ex` executes the commands after it in order; every session in this article is written that way:

```terminal
$ gdb -q -batch -ex run -ex 'generate-core-file /tmp/adv2/report.core' ./report
[Thread debugging using libthread_db enabled]
Using host libthread_db library "/usr/lib/libthread_db.so.1".

Program received signal SIGSEGV, Segmentation fault.
0x0000555555555176 in summarize (r=...) at report.cpp:12
12	        sum += r.values[i];
Saved corefile /tmp/adv2/report.core
```

We look at how big the file is:

```terminal
$ ls -lh /tmp/adv2/report.core
-rw-r--r-- 1 charliechen charliechen 1.6M Nov 28 19:20 /tmp/adv2/report.core
```

A 1.6M scene. The program is dead, but the memory and registers are all in the file. We start another GDB with the executable and the core file on the command line:

```terminal
$ gdb -q -batch -ex bt -ex 'frame 0' -ex 'print i' -ex 'print r.name' -ex 'frame 1' -ex 'print total' -ex 'print rows[3].name' ./report /tmp/adv2/report.core
[New LWP 693651 (id 1)]
[Thread debugging using libthread_db enabled]
Using host libthread_db library "/usr/lib/libthread_db.so.1".
Core was generated by `/tmp/adv2/report'.
Program terminated with signal SIGSEGV, Segmentation fault.
#0  0x0000555555555176 in summarize (r=...) at report.cpp:12
12	        sum += r.values[i];
#1  0x000055555555524c in main () at report.cpp:28
#0  0x0000555555555176 in summarize (r=...) at report.cpp:12
12	        sum += r.values[i];
$1 = 0
$2 = 0x555555556015 "delta"
#1  0x000055555555524c in main () at report.cpp:28
28	        total += summarize(rows[i]);
$3 = 27
$4 = 0x555555556015 "delta"
```

We look at GDB's report: it starts with `[New LWP ...]`; LWP is the kernel's number for the thread, and the id in parentheses is GDB's own thread number. Then which program generated the core, and which signal it received. `bt` has only two levels: `summarize` at line 12, `main` at line 28. The `r=...` in the output is a struct parameter, and GDB hasn't expanded its members one by one.

`main`'s four records sit in the `rows` array, and `rows[3]` is the fourth one, delta. We use `frame 0` to switch to the crashing level; `print i` gives 0, `print r.name` gives `"delta"`. `i` is the loop index inside `summarize`, stopped at 0, which means it crashed on the first round of the fourth record. `r` is the record passed in, and its name is delta. `frame 1` switches back to main; `print total` gives 27, and `print rows[3].name` also gives `"delta"`.

27 is the sum of the three added up before the crash. Let's add the numbers ourselves: alpha's three numbers are 1, 2, 3, which makes 6. beta is 4, 5, 6, which makes 15. gamma is 1, 2, 3 again, which makes 6. 6 plus 15 plus 6 is 27. Then it's delta's turn; `values` is a null pointer, and `summarize` crashes when it reads `r.values[0]`. The core lets us ask these numbers after the program is dead.

A core is a snapshot from the moment of the crash. What we get is only memory and registers; it can't give us earlier history: how total was added up round after round, who touched what before delta, none of that is in the core. The next two sections handle that gap.

## Who changed the variable: watchpoint

We look at watch.cpp; `total` is a global variable. `main` writes it twice, line 10 writes 1, line 11 writes 2. `audit` writes it once more, putting its parameter `v` in. Put a breakpoint only in `main` and you'll see the first two writes but not the third, because the third happens inside `audit`, and main's source has no such line. The key part of the source is this:

```cpp
int total = 0;

void audit(int v) {
    total = v;
}

int main() {
    total = 1;
    total = 2;
    audit(0);
    std::printf("total %d\n", total);
}
```

Reading the source, of course we can see `audit` is called at line 12 with the argument 0. But that's only known after reading it. As programs grow, the number of places that write a global variable can be dozens; setting a breakpoint at each one isn't realistic, and reading the source is easy to miss something in.

A watchpoint does exactly this: it stops the moment the expression's value changes, without you guessing in advance which line will change it. We put a watch on `total` and let it run:

```terminal
$ gdb -q -batch -ex 'break main' -ex run -ex 'watch total' -ex continue -ex continue -ex continue -ex bt -ex 'info watchpoints' ./watch
Breakpoint 1 at 0x1150: file watch.cpp, line 10.
[Thread debugging using libthread_db enabled]
Using host libthread_db library "/usr/lib/libthread_db.so.1".

Breakpoint 1, main () at watch.cpp:10
10	    total = 1;
Hardware watchpoint 2: total

Hardware watchpoint 2: total

Old value = 0
New value = 1
main () at watch.cpp:11
11	    total = 2;

Hardware watchpoint 2: total

Old value = 1
New value = 2
main () at watch.cpp:12
12	    audit(0);

Hardware watchpoint 2: total

Old value = 2
New value = 0
audit (v=0) at watch.cpp:7
7	}
#0  audit (v=0) at watch.cpp:7
#1  0x000055555555516e in main () at watch.cpp:12
Num     Type           Disp Enb Address            What
2       hw watchpoint  keep y                      total
	breakpoint already hit 3 times
```

We go line by line. `break main` stops the program at main's line 10, before `total = 1` has executed. `watch total` puts the watch on, GDB gives it number 2, because breakpoint 1 already took number 1. This machine gives a Hardware watchpoint, and the Type column of `info watchpoints` says `hw watchpoint`.

On the first `continue`, we see total go from 0 to 1, stopping at main's line 11. Line 10's assignment has finished executing; GDB reports the next line. On the second `continue`, 1 becomes 2, stopping at main's line 12. On the third `continue`, 2 becomes 0, and the stop location is `audit (v=0) at watch.cpp:7`, audit's closing brace.

Line 7 is the line the function passes through before returning; the assignment finished on line 6, so don't read line 7 as the assignment line. GDB reports the source line where it stopped. A hardware watchpoint reports at the moment the write happens. A software watchpoint is much slower and reports the next statement after the change.

We use `bt` to lay out where the third write came from: #0 is audit's line 7, #1 is main's line 12, the call site of `audit(0)`. The third write happens inside audit, called from main, and that call relation is on the stack. The last line of `info watchpoints`, `breakpoint already hit 3 times`, counts all three.

Watchpoints are useful for multiple threads too, provided they're hardware watchpoints. The manual says that in a multithreaded program, a hardware watchpoint detects each thread's changes to the watched expression; whoever changes the same variable, it stops. A software watchpoint in multiple threads only follows the current thread, so don't count on it.

Put a watch on, continue, and GDB stops as soon as the value moves. Where it stops is the neighborhood where the change happened; we don't have to try breakpoint after breakpoint, or guess which line changed it.

## Overshot: record walks backwards

We look at history.cpp; three `add` calls bring `total` up to 12. The program only realizes at printf that it wants to look back, but `add` has already returned and total's intermediate values are gone. The key part of the source:

```cpp
int total = 0;

void add(int v) {
    total += v;
}

int main() {
    add(3);
    add(4);
    add(5);
    std::printf("total %d\n", total);
}
```

With `print` we can only see the present. To look once more at `v` inside `add(5)`, the program has to run again, with the breakpoints set again and the location guessed again. And if this stretch runs slowly, or there's a random input earlier on, a rerun may not even reproduce it.

`record` makes GDB record the execution, and then walk backwards. Let's look at the manual: `record` without arguments uses the full method, and GDB records and replays with its own software, which supports reverse execution. The session looks like this:

```terminal
$ gdb -q -batch -ex 'break main' -ex run -ex 'record full' -ex 'break history.cpp:13' -ex continue -ex 'print total' -ex reverse-step -ex 'print v' -ex 'bt 2' -ex reverse-continue ./history
Breakpoint 1 at 0x1158: file history.cpp, line 10.
[Thread debugging using libthread_db enabled]
Using host libthread_db library "/usr/lib/libthread_db.so.1".

Breakpoint 1, main () at history.cpp:10
10	    add(3);
Breakpoint 2 at 0x555555555176: file history.cpp, line 13.

Breakpoint 2, main () at history.cpp:13
13	    std::printf("total %d\n", total);
$1 = 12
add (v=5) at history.cpp:7
7	}
$2 = 5
#0  add (v=5) at history.cpp:7
#1  0x0000555555555176 in main () at history.cpp:12

Breakpoint 1, main () at history.cpp:10
10	    add(3);
```

We let the program stop before the first `add`, `record full` starts recording, then we set a breakpoint on the printf line and continue over there. `print total` gives 12; all three adds are done.

We use `reverse-step` to go back one source line, to `add (v=5) at history.cpp:7`, which is the closing brace of the last `add`. `print v` gives 5, and `bt 2` gives two levels: #0 is add's line 7, #1 is main's line 12. Finally `reverse-continue` runs backwards and stops at breakpoint one, `main () at history.cpp:10`, with main about to execute `add(3)`. Reverse execution stops at breakpoints just like forward execution; the manual is clear about that.

But `record` has places it can't cover, and we need to know its limits. It only remembers the instructions it supports, and how far back it can go is limited by the range of instructions recorded in the execution log. When recording reaches into libc, GDB reports this:

```terminal
$ gdb -q -batch -ex 'break main' -ex run -ex 'record full' -ex 'break history.cpp:13' -ex continue -ex 'watch total' -ex continue ./history
Breakpoint 1 at 0x1158: file history.cpp, line 10.
[Thread debugging using libthread_db enabled]
Using host libthread_db library "/usr/lib/libthread_db.so.1".

Breakpoint 1, main () at history.cpp:10
10	    add(3);
Breakpoint 2 at 0x555555555176: file history.cpp, line 13.

Breakpoint 2, main () at history.cpp:13
13	    std::printf("total %d\n", total);
Hardware watchpoint 3: total
Process record does not support instruction bound.
Process record does not support instruction 0x62 at address 0x7ffff7990104.
Process record: failed to record execution log.

Program stopped.
0x00007ffff7990104 in ?? () from /usr/lib/libc.so.6
```

In the output we see that `bound` and `0x62` are instructions GDB can't record, and recording breaks on the next one. The log already recorded is still there; `info record` reports 936 entries, and `reverse-continue` can still walk back along the log to the earlier breakpoint, stopping at main's line 13. A forward `continue` repeats the same error, and the program doesn't move on. `record stop` clears the log, and only then does `continue` let the program run to the end and print total 12. `record` only covers the instructions it supports; it isn't every machine and every stretch of code that can walk backwards.

On the LLDB side we didn't test it; this article won't go into it, and the command comparison is in the last article.

When walking backwards, we set the breakpoint on the result where things went wrong, and then trace back to which call put the value that way.

## Two threads: who's waiting for whom

We look at threads.cpp; it starts two threads, both of which go into `bump`. Both threads enter `bump` and report in, wait for the main thread to set `go` to true, and then race for the lock together. Whichever thread gets the lock sleeps 100 milliseconds inside it, and the other one just reaches `lock` and waits. The two atomics `ready` and `go` are scaffolding; their job is to make both threads start at the same time, so we can see clearly and steadily who's waiting on the lock. The thread that gets the lock adds to `shared` three times, and the other waits on `lock`. The program itself runs to completion; after the two joins, printf prints `shared 6`. Who holds it and who's waiting at the moment we stop is what we want to see. The key part of the source:

```cpp
std::mutex m;
std::atomic<int> ready = 0;
std::atomic<bool> go = false;
int shared = 0;

void bump() {
    ready.fetch_add(1);
    while (!go.load()) {
    }
    std::lock_guard<std::mutex> lock(m);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    for (int i = 0; i < 3; ++i) {
        shared += 1;
    }
}

int main() {
    std::thread t1(bump);
    std::thread t2(bump);
    while (ready.load() < 2) {
    }
    go.store(true);
    t1.join();
    t2.join();
    std::printf("shared %d\n", shared);
}
```

To make the two threads stop, we set a breakpoint on `shared += 1`. The moment breakpoint one hits, GDB stops all threads. Who holds the lock and who's waiting is visible at a glance. We run it:

```terminal
$ gdb -q -batch -ex 'break threads.cpp:19' -ex run -ex 'info threads' -ex 'thread apply all bt 4' ./threads
Breakpoint 1 at 0x12ae: file threads.cpp, line 19.
[Thread debugging using libthread_db enabled]
Using host libthread_db library "/usr/lib/libthread_db.so.1".
[New Thread 0x7ffff77ff6c0 (LWP 765913) (id 2)]
[New Thread 0x7ffff6ffe6c0 (LWP 765914) (id 3)]
[Switching to thread 3 (Thread 0x7ffff6ffe6c0 (LWP 765914))]

Thread 3 "threads" hit Breakpoint 1, bump () at threads.cpp:19
19	        shared += 1;
  Id   Target Id                                    Frame
  1    Thread 0x7ffff7f65780 (LWP 765908) "threads" 0x00007ffff78a08f2 in ?? () from /usr/lib/libc.so.6
  2    Thread 0x7ffff77ff6c0 (LWP 765913) "threads" 0x00007ffff7894e9e in ?? () from /usr/lib/libc.so.6
* 3    Thread 0x7ffff6ffe6c0 (LWP 765914) "threads" bump () at threads.cpp:19

Thread 3 (Thread 0x7ffff6ffe6c0 (LWP 765914) "threads"):
#0  bump () at threads.cpp:19
#1  0x00005555555563a7 in std::__invoke_impl<void, void (*)()> (__f=@0x55555556d188: 0x555555555219 <bump()>) at /usr/include/c++/16/bits/invoke.h:63
#2  0x000055555555636d in std::__invoke<void (*)()> (__fn=@0x55555556d188: 0x555555555219 <bump()>) at /usr/include/c++/16/bits/invoke.h:98
#3  0x0000555555556328 in std::thread::_Invoker<std::tuple<void (*)()> >::_M_invoke<0ul> (this=0x55555556d188) at /usr/include/c++/16/bits/std_thread.h:303

Thread 2 (Thread 0x7ffff77ff6c0 (LWP 765913) "threads"):
#0  0x00007ffff7894e9e in ?? () from /usr/lib/libc.so.6
#1  0x00007ffff789b984 in pthread_mutex_lock () from /usr/lib/libc.so.6
#2  0x0000555555555704 in __gthread_mutex_lock (__mutex=0x55555555a0c0 <m>) at /usr/include/c++/16/x86_64-pc-linux-gnu/bits/gthr-default.h:795
#3  std::mutex::lock (this=0x55555555a0c0 <m>) at /usr/include/c++/16/bits/std_mutex.h:116

Thread 1 (Thread 0x7ffff7f65780 (LWP 765908) "threads"):
#0  0x00007ffff78a08f2 in ?? () from /usr/lib/libc.so.6
#1  0x00007ffff7894c79 in ?? () from /usr/lib/libc.so.6
#2  0x00007ffff7899e8d in ?? () from /usr/lib/libc.so.6
#3  0x00007ffff7cea8e4 in std::thread::join() () from /usr/lib/libstdc++.so.6
```

In the output we see `[New Thread ...]`; this is GDB's notice when it detects a new thread, and the two lines correspond to the two std::threads. The thread numbers are made up by GDB, and they don't necessarily line up one-to-one with `t1` and `t2` in the source, so don't go looking for them in the source.

We type `info threads`, and it lists three threads with the star to the left of number 3. Whenever GDB takes control, one thread is always the current one, and the star marks it. Thread 3 is the one the breakpoint just hit and it's current, so the star is there. `thread apply all bt 4` runs the same `bt 4` for every thread, and each thread prints at most four stack levels.

We look at thread 2's stack. The innermost is an address in libc; above it is `pthread_mutex_lock`, then `__gthread_mutex_lock (__mutex=0x55555555a0c0 <m>)`, then `std::mutex::lock (this=0x55555555a0c0 <m>)`. From the libc address all the way up to `std::mutex::lock`, level after level, which means thread 2 is waiting for the lock `m`. Thread 3 is stopped at bump's line 19, `shared += 1`; it holds the lock inside the loop. Thread 1 is on `std::thread::join()`, waiting for `t1` to finish; `t2`'s join hasn't come up yet.

Who holds it and who's waiting, we read it clearly from the stacks: thread 3 holds it, thread 2 waits on `lock`, thread 1 waits on `join`.

## Debugger and program apart: gdbserver

We look at remote.cpp. When it really comes to the board, the program runs on the board, in a container, or on someone else's computer, and GDB is on the development machine; `run` won't start, because the executable GDB wants to launch isn't here. remote.cpp is a small loop of ten accumulations; `total` goes from 0 to 55.

We start gdbserver on the target side:

```terminal
$ gdbserver :1235 ./remote
Process ./remote created; pid = 691950
Listening on port 1235
```

It starts the program, takes port 1235, and waits for GDB to connect. On the development side we connect like this:

```terminal
$ gdb -q -batch -ex 'set sysroot /' -ex 'target remote :1235' -ex 'break main' -ex continue -ex 'break remote.cpp:6' -ex continue -ex 'print i' -ex 'print total' -ex 'info inferiors' ./remote
0x00007ffff7fdf7e0 in ?? () from /lib64/ld-linux-x86-64.so.2
Breakpoint 1 at 0x555555555141: file remote.cpp, line 4.

Breakpoint 1, main () at remote.cpp:4
4	    int total = 0;
Breakpoint 2 at 0x555555555151: file remote.cpp, line 6.

Breakpoint 2, main () at remote.cpp:6
6	        total += i;
$1 = 1
$2 = 0
  Num  Description       Connection           Executable
* 1    process 691950    1 (remote :1235)     /tmp/adv2/remote
```

In this session both ends are on the same computer, and the loopback address connects to the other end too; pointing `set sysroot /` at `/` is enough. When it really comes to the board, we swap `./remote` for the program built for the board, keep a copy with symbols on the development machine, point `sysroot` at the board's library directory, swap GDB for the cross version, and the commands stay the same. `target remote :1235` connects over; the host is omitted before the colon, and the manual says this host part is currently ignored.

Once connected, we see GDB stopped at an address in the dynamic linker ld-linux; that's the entry before the program has reached main. `break main`, `continue`, and it stops at main's line 4. Then `break remote.cpp:6`, `continue`, and it stops on the `total += i` line. `print i` gives 1, `print total` gives 0: the first loop round hasn't done the addition yet. `info inferiors` shows `1 (remote :1235)`, which says it's connected remotely.

The target side's log gains a line after we connect:

```text
Process ./remote created; pid = 691950
Listening on port 1235
Remote debugging from host ::1, port 45188
```

gdbserver is a control program; we use it to let the program connect through `target remote` to GDB on another computer, without linking a debug stub into the program. The symbol table stays in GDB on the development machine; gdbserver doesn't need the program's symbol table, and the program on the target can be stripped to save space. It's much smaller than GDB and easier to port. When developing for a real-time system, it's more convenient to put as much work as possible on another computer.

We connect in this order: start gdbserver on the target, then `target remote` on the development side. The program is already on the target, so don't use `load`.

::: warning Don't put gdbserver on the public internet
The manual says gdbserver has no built-in security mechanism. Whatever privileges the target runs under, the GDB that connects gets those privileges, so we don't expose it to the public internet.
:::

Attaching to a process already running on this machine is another route: `gdb -p <pid>` can attach directly, provided we have permission to send it a signal. This machine's `/proc/sys/kernel/yama/ptrace_scope` is 1; in testing `gdb -p` was blocked, and GDB reports `ptrace: Operation not permitted.`, followed by `No stack.`. ptrace_scope mode 1 requires the target process to have a pre-established relationship with the caller; by default only one's own descendants satisfy it, and on top of that there are the usual permission checks. This is a kernel restriction, nothing to do with GDB. This article doesn't include a local attach session; it treats the gdbserver end as the main line.

The connection between debugger and program can cross machines. We separate the two ends, and that's what makes it work: gdbserver on the target, GDB on the development machine holding the symbol table and connecting over, with breakpoints and variable inspection the same as locally.

## Only the release build has the problem: the stack under -O2

We have the Debug build; the customer has only Release, and the two sides see different scenes. The same report.cpp, built again with `-O2 -g` (`-O2` is optimization level 2), and the crash scene changes:

```terminal
$ g++ -std=c++20 -O2 -g -Wall -o report-o2 report.cpp
$ gdb -q -batch -ex run -ex bt -ex 'frame 0' -ex 'print i' -ex 'print r.name' -ex 'frame 1' -ex 'print total' ./report-o2
[Thread debugging using libthread_db enabled]
Using host libthread_db library "/usr/lib/libthread_db.so.1".

Program received signal SIGSEGV, Segmentation fault.
main () at report.cpp:28
28	        total += summarize(rows[i]);
#0  main () at report.cpp:28
#0  main () at report.cpp:28
28	        total += summarize(rows[i]);
$1 = 3
No symbol "r" in current context.
No frame at level 1.
$2 = 27
```

We look at the result: the program still receives SIGSEGV, stopping at main's line 28, not summarize's line 12. `bt` has only one level, #0 main. The call to `summarize` was inlined into main, and the stack no longer has a summarize level. The crashing instruction is in main, and the source line marks the line that calls `summarize`. The symbol table can still be queried for a separate copy of summarize's code; GCC still generates it for externally linked functions, and the crash scene runs the inlined code, with the separate copy in the symbol table not involved.

We look at `print i` next; it gives 3, main's loop index stopped at 3, which is the fourth record. `print r.name` reports `No symbol "r" in current context.`: `r` is summarize's parameter, and after inlining the name is gone. `frame 1` reports `No frame at level 1.`: the stack has only one level. `print total` gives 27; the sum of the three added up before the crash is still there.

Variables may be optimized away, with neither name nor value left for the debugger. The manual's point is this: the optimizer rearranged the code, and what the debugger shows us is what's actually there; don't be too surprised when the execution path doesn't match the source. A variable that's defined but unused, GDB can't see it at all, because the compiler optimized it away.

We go back to the -O0 Debug build to reproduce. When we must investigate against a release build, at least include `-g`. In chapter 1's [CMakePresets.json][presets], the release preset is `-O3 -DNDEBUG` (optimization level 3, with `-D` defining NDEBUG, turning assert off). report.cpp has no assert, so NDEBUG doesn't affect the comparison. The same report.cpp built with -O3, and this time the scene is the same as with -O2: `bt` has one level, `print i` gives 3, `print r.name` reports `No symbol "r" in current context.`, `print total` gives 27. A higher optimization level doesn't mean the stack is necessarily shallower; how much of a variable survives depends on how the compiler arranges things. When `bt` shows only one level, don't rush to say the crash was in the wrong function; look at who the stopping line calls.

Cores are affected too, and not only in the number of levels. The core we generated earlier came from the -O0 build; generate another core from an -O2 build and look: summarize appears in `bt` as an inlined frame, `info frame` says inlined into frame 1, the variable `r` reports `value has been optimized out`, and main's total is still there. What optimization changes is what we can get; the number of levels doesn't necessarily drop with it.

What we can still check in a release build is which line it stopped on, who it called, and how many levels the stack has. When the variable names are gone, follow the call relation upward.

## Wrapping up

Six situations, six responses; we pick by the symptom in front of us:

- The program crashed and the process is gone: look at the core.
- A value changed where no breakpoint was set: put on a watchpoint.
- You overshot and want to look back: walk backwards with record.
- Two threads fight over one lock: look at the thread stacks and find who holds it and who's waiting.
- The program isn't on this machine: separate the debugger from the program with gdbserver.
- Only the release build has the problem, and the stack has one level and no variable names: read it under that premise.

The third article in this chapter introduces profiling. For a closer look, start with [Performance Mindset and Correctness First][vol6-mindset] in Volume 6, Performance Optimization. The diagram in [A C++ Project from Code to Delivery][intro-two] groups debugging and profiling together. Sometimes a program gives the wrong result, and sometimes it simply takes too long. We've covered the first case here. We'll tackle the second in the next article. See the [chapter overview][ch03-index] for the full list of articles.

## About reproducible output

As in the last article, the process numbers, breakpoint addresses, LWPs in `[New Thread ...]`, paths, and the order of the `$` numbers in a session may differ from run to run. core_pattern and ptrace_scope go with the machine; change computers and the behavior when saving a core or connecting gdbserver may differ too. We tested on WSL2, GDB 18.1, kernel 6.18.33.2.

In the sessions shown, we left out the debuginfod notices, the `.reg-xstate` warnings, and the duplicate frame headers in the core sessions; they don't affect the lines we want to look at. The thread numbers and who wins the lock may change; the other one waiting on `pthread_mutex_lock` when we stop is how this example is drawn. The rest of the lines, the breakpoint reports, the watchpoint's Old value and New value, the thread stacks, and the `$` numbers in the core, should be the same as long as the source is unchanged.

## The accompanying examples

The five programs are under `code/examples/vol7/debugging/advanced/`, and the README has the build command for each. We list them in the order they appear in the text:

- report.cpp: four records, the fourth one's values is a null pointer; for the core and -O2 sections.
- watch.cpp: total written in three places; for the watchpoint section.
- history.cpp: three adds bring total to 12; for the record section.
- threads.cpp: two threads fight over one lock; for the thread stack section.
- remote.cpp: ten accumulations; for the gdbserver section.

We build all five programs with `-g -O0`, and the commands are in the README. The -O2 and -O3 builds are built separately, both using only report.cpp. Every session in the text comes from them, and all of them came from actual runs.

## References

- [GDB manual, Core File Generation][gdb-core]: the definition of a core file and `generate-core-file` come from here.
- [GDB manual, Set Watchpoints][gdb-watch]: the purpose of watchpoints, the difference between hardware and software, and the line about multiple threads come from here.
- [GDB manual, Reverse Execution][gdb-reverse] and [Process Record and Replay][gdb-record]: the explanations of record and reverse execution come from here.
- [GDB manual, Threads][gdb-threads]: `info threads`, `thread apply all`, and the explanation of the current thread come from here.
- [GDB manual, Server][gdb-server]: gdbserver's positioning, division of labor, security, and connection steps come from here.
- [GDB manual, Attach][gdb-attach]: attach's permission requirements come from here.
- [GDB manual, Optimized Code][gdb-optimized]: the explanation of debugging optimized builds comes from here.
- [core(5) manual][core5]: core_pattern, pipes, and systemd's approach come from here.
- [Yama documentation][yama]: the original sentence in ptrace_scope mode 1 comes from here.
- [cppreference, assert][cpp-assert]: the sentence that assert does nothing once NDEBUG is defined comes from here.

[gdb-lldb]: 01-gdb-and-lldb.md
[vol6-mindset]: ../../vol6-performance/ch00-performance-mindset/index.md
[cpp-assert]: https://en.cppreference.com/w/cpp/error/assert
[ch03-index]: index.md
[presets]: ../chapter01-cmake-fundamentals/04-cmake-presets.md
[intro-two]: ../chapter00-engineering-intro/03-from-code-to-delivery.md
[gdb-core]: https://sourceware.org/gdb/current/onlinedocs/gdb.html/Core-File-Generation.html
[gdb-watch]: https://sourceware.org/gdb/current/onlinedocs/gdb.html/Set-Watchpoints.html
[gdb-reverse]: https://sourceware.org/gdb/current/onlinedocs/gdb.html/Reverse-Execution.html
[gdb-record]: https://sourceware.org/gdb/current/onlinedocs/gdb.html/Process-Record-and-Replay.html
[gdb-threads]: https://sourceware.org/gdb/current/onlinedocs/gdb.html/Threads.html
[gdb-server]: https://sourceware.org/gdb/current/onlinedocs/gdb.html/Server.html
[gdb-attach]: https://sourceware.org/gdb/current/onlinedocs/gdb.html/Attach.html
[gdb-optimized]: https://sourceware.org/gdb/current/onlinedocs/gdb.html/Optimized-Code.html
[core5]: https://man7.org/linux/man-pages/man5/core.5.html
[yama]: https://www.kernel.org/doc/html/latest/admin-guide/LSM/Yama.html
