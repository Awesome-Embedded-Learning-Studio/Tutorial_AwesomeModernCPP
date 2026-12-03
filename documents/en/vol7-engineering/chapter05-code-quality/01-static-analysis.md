---
title: "Static analysis: where the compiler stays quiet, clang-tidy keeps digging"
description: "A string_view bound to a temporary: g++ compiles it clean, the run happens to print the right result, and clang-tidy reports the dangling binding without running the program — how to read a warning, how to choose a check set, how to wire compile_commands.json into a CMake project, with every command and every line of output taken from a real run"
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
reading_time_minutes: 24
prerequisites:
  - "vol7 ch00 05: Modern CMake project structure — where directories go and how to split CMakeLists"
  - "vol7 ch04 05: Coverage and Embedded Testing"
  - "vol7 ch04 02: Catch2 Basics"
related:
  - "Coverage and Embedded Testing"
  - "Modern CMake project structure — where directories go and how to split CMakeLists"
  - "Catch2 Basics"
translation:
  source: documents/vol7-engineering/chapter05-code-quality/01-static-analysis.md
  source_hash: 78fba0ad8bdec824f8ea082e08f6d0ea2b29ffe1bf0885df1067b1fcd29dc09b
  translated_at: '2026-12-03T16:18:40+00:00'
  engine: deepseek-flash
  token_count: 8544
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# Static analysis: where the compiler stays quiet, clang-tidy keeps digging

The last article, [Coverage and Embedded Testing][prev], closed by leaving us a hands-on direction: if the project already runs tests, turn on `--coverage` and measure it — wherever the percentage lands and whatever the `#####` markers point at, that's where you start filling in.

That approach has a precondition: you need tests in hand. When the code was just written and there's no sign of a test yet, who catches the problems? This article brings in a different kind of tool: static analysis. It doesn't run the code, it reads the code's semantics directly, and wherever the compiler says nothing, it keeps digging.

The examples are under `code/examples/vol7/tidy/`; three small files carry several kinds of problems that static analysis can report, and we'll look at the first two in person. The first is a `std::string_view` bound to a temporary: g++ compiles it without a peep, this one run happens to print the right result, and clang-tidy reports the dangling binding without running the program. The other is a derived class missing `override`: the day the base class changes the signature, polymorphism quietly loses the connection and the compiler gives no hint at all. A narrowing conversion hides in `bugs.cpp`, saved as an exercise for you to work through.

The snippets quoted in the body match the examples word for word, the commands and output are transcribed as they ran, and the paths and counts that can vary are explained at the end. After this article you'll be able to run clang-tidy, read a warning line, pick a check set for your project, and wire it into a CMake project.

## The compiler staying quiet doesn't mean the code is fine

Let's open the scene with the first example. The file is `dangle.cpp`, one function plus one `main`, and the code for the dangling part is quoted in full there; for now we only look at what it does when it runs:

```terminal
$ g++ -std=c++20 dangle.cpp -o dangle && ./dangle
hello
[exit 0]
```

No compiler warnings, the run prints `hello`, exit code 0 — put all three together and this file looks healthy. So where's the problem?

`main` binds a temporary `std::string` to a `std::string_view`. Let's walk through what happens after the binding: when that line ends, the temporary is destroyed, and the memory `view` holds a pointer into has already been given back. This run printed `hello` purely because that block of memory hadn't been reused by anything else — luck. Change a compiler option, change the order of calls, and the same program might print garbage.

There's one more layer worth seeing inside that luck. When the temporary is destroyed, the character memory it managed goes back to the allocator, and the next allocation could take it. This time nobody came for it, so `view` still points at the same bytes and `hello` is intact. In another setting the reuse can happen at any moment, and then what gets printed is out of our hands.

Still not reassured, we compiled it again with `-Wall -Wextra` all on, and GCC 16.2.1 produced zero output, not a single word of warning.

If the loudest warning level behaves like this, we're even less willing to vouch for what hides in code compiled at the default level.

Why the full warning set can't see it either comes down to how the compiler processes code: one statement at a time. The line that binds `view` to the temporary is legal on its own — `string` to `string_view` is a conversion the standard defines. The `printf` line is legal on its own too — `data()` returns a pointer and `%s` prints through that pointer. The problem lives in the relationship between the two statements: planted at the binding, it blows up at the use, with the temporary's lifetime rules in between. A single-statement view can't see across statements; the compiler isn't failing at its job, that job was never its job.

On the same code, clang-tidy reports `bugprone-dangling-handle` at a glance, without running the program. Put the three facts side by side and the feeling of safety that comes from a clean compile collapses: the compiler catches syntax and type problems inside a single statement, and doesn't look at patterns that cross statements or functions.

Dangling is a matter of the binding and the use sitting two lines apart, a missing `override` is a matter between two classes, a copy by value is a matter between the loop variable and the loop body; this kind of problem is outside the compiler's remit, and static analysis takes over. What it reports after taking over, we'll spell out too: static analysis gives warnings, the build proceeds as usual, and whether to block on them or fix them is a human judgement. And precisely because it doesn't block the build, somebody has to own whether anyone looks at them and how they get decided — that's covered in "How to adjudicate a warning".

The tool we use in this article is clang-tidy, LLVM's analyzer, a close relative of the clangd in your editor. The CMakePresets article in chapter 1 mentioned it — it pulls the same `compile_commands.json` for completion and jump-to-definition. clang-tidy does a different shift: read semantics, report warnings, a check name at the end of each warning, and a fix-it hint when it can fix the code automatically.

Other independent analyzers in the same family include cppcheck; it isn't installed on our machine, so this article goes the clang-tidy route only.

## A dangling string_view: the first hands-on example

Here's `dangle.cpp` in full, 13 lines including blank lines, word for word what sits in the examples directory:

```cpp
#include <cstdio>
#include <string>
#include <string_view>

std::string make_greeting() {
    return "hello";
}

int main() {
    std::string_view view = make_greeting(); // 悬空：临时 string 语句末销毁
    std::printf("%s\n", view.data());
    return 0;
}
```

Read it statement by statement. `make_greeting()` returns a `std::string` by value, and the moment the function returns, that value is a temporary.

`view` is initialized from it, and `std::string` to `std::string_view` is unobstructed. Why the conversion is cheap, look at how `string_view` is built: it stores no characters itself, only a pointer to the characters plus a length, so the conversion copies the pointer and the length over, and the compiler doesn't bother to warn.

The trouble is in the lifetime. Let's lay out the timeline: the temporary lives only until the end of the statement and is then destroyed, so the pointer `view` kept points into memory that's already been given back. The next line prints through `view.data()`, which fetches exactly that memory.

The program never ran, so how does clang-tidy know it will dangle? Let's walk its chain of deduction: the binding statement creates a temporary, `view` is initialized from it, and the lifetime rules say the temporary dies at the end of the statement. Put the three steps together and the pointer `view` kept is used after the object is destroyed — dangling is right there on paper. The rules ran the program on its behalf.

We've already seen the result of that first run at the top; now let's bring clang-tidy out.

After `--checks` we write `-*` to turn every check off, then turn on the two groups `bugprone-*` and `clang-analyzer-*`. `clang-analyzer-*` is the group wrapping the clang static analyzer, and it comes from a different source than clang-tidy's own checks. Why we pick these groups is covered in detail in the check-set section:

```terminal
$ clang-tidy dangle.cpp --checks='-*,bugprone-*,clang-analyzer-*' -- -std=c++20
/tmp/tidydemo/dangle.cpp:10:29: warning: std::basic_string_view outlives its value [bugprone-dangling-handle]
/tmp/tidydemo/dangle.cpp:11:30: warning: result of a `data()` call may not be null terminated, provide size information to the callee to prevent potential issues [bugprone-suspicious-stringview-data-usage]
Suppressed 28 warnings (27 in non-user code, 1 with check filters).
```

Reading a warning line breaks into three parts. The start is the location, formatted as file, line, column: `/tmp/tidydemo/dangle.cpp:10:29` points at line 10, column 29, exactly the `make_greeting()` call.

The middle is the plain-language description, let's read that too: `std::basic_string_view outlives its value` — the string_view outlives its value.

The location format is common across tools, worth a mention: clangd reports and CI logs all write file, line, column, and when you jump from a warning back to the code, that's the format most editors recognize.

Look separately at the check name: inside the square brackets is `bugprone-dangling-handle`, and that name is what you'll use to look up docs and talk to people about it later. The second warning is about `view.data()` on line 11: a `string_view` doesn't guarantee a `\0` at the end of `data()`, while `printf`'s `%s` depends on a `\0` to know where to stop.

Why the `\0` guarantee doesn't travel comes out of how `string_view` is built: it stores only a pointer and a length, and whether there's a `\0` at the end is neither stored nor cared about. `std::string` guarantees the trailing `\0`, but once converted to `string_view` that guarantee stays with the `string` and `view` can't carry it away. `%s` happens to rely on `\0` to decide where to stop, the two sides' expectations don't match, and clang-tidy has a separate check for exactly this usage.

Read the two together: one says `view` is bound to a temporary that won't outlive this statement, the other says there's no `\0` after `view.data()` to back up `printf`, and clang-tidy reported both for us. One covers the binding, one covers the use, and together they map the whole dangling story.

Let's read the `Suppressed 28 warnings` line at the end as well: clang-tidy held back 28 warnings without showing them, 27 of them in non-user code brought in by standard library headers like `<string>` and `<string_view>`, and the remaining one blocked by the check filter.

What actually surfaces in our own file is the two spots above. When you run it yourself the number will likely differ — it follows the headers, so no need to check your count against it. The path `/tmp/tidydemo` is the directory the author used for the experiments back then; yours will be your own path.

Now the facts from both the run and the static analysis are in, so let's say the thing that matters: a run depends on luck, static analysis depends on semantics. Printing `hello` happened because that block of memory wasn't reused this once; change how you run it and the result hangs in the air. clang-tidy doesn't touch luck — it knows from the semantics that the temporary dies at the end of the statement and `view` outlives it, and that pattern holds in any project it shows up in.

How do you fix it? Turn the temporary into a named local variable and you're done. We catch the return value in a `std::string`, have `view` watch that, and the local lives until `main` ends, so `view` has nothing to dangle from.

The warning points at the line; the direction of the fix is ours to choose. Once it's changed, rerun the same clang-tidy command and see whether the dangling warning is still there — that step is left for you.

## Making the connection the compiler can't see show up: override

The second example moves up to the class level. Here are the `Base` and `Circle` classes from `shapes.cpp`: `Circle::name` has the same name and signature as the base class function but no `override`, word for word as in the example:

```cpp
class Base {
  public:
    virtual ~Base() = default;
    virtual std::string name() const { return "base"; }
};

class Circle : public Base {
  public:
    std::string name() const { return "circle"; } // 缺 override
};
```

Let's check the behavior in front of us: the code runs, `Circle::name` does override `Base::name`, and calling `name()` through a `Base*` runs `Circle`'s body.

The problem is buried in the future, so push the calendar forward: one day the base class renames `name()` to `title()`, whoever does the rename updates the call sites too, everything compiles as usual, but `Circle::name` doesn't follow the rename and drops from an override to a brand-new function that happens to share a name. Polymorphism silently loses the connection, the call through `Base*` gets the base class implementation, and the program reports no error — the answer is just wrong.

Lay the post-rename situation out on paper: `Base` has `title()`, `Circle` still has `name()`, not a character of the signature changed and the body didn't change. But there's no `name()` virtual function left in the base class for it to override, so `Circle::name` becomes an independent new virtual function that doesn't recognize `title()` at all. Call `name()` directly on a `Circle` object and it still returns `circle`, which looks perfectly normal. The only thing broken is the connection in the middle: virtual dispatch through `Base*` can only find `title()`, so `Circle::name` never gets its turn again.

Why does the compiler stay quiet? The answer lies in the language rules: C++ doesn't require a derived class to override any particular base class virtual function, a missing one isn't an error, and the language lets it pass as legal code. clang-tidy takes a different stance — it checks against a list of good practice, missing `override` is on the list, and `modernize-use-override` is the check that reports it.

The example's `main` has a line `Base* shape = new Circle()`; let's walk the mechanism through it: a derived object placed in a base pointer, and which `name()` the call reaches is decided by the object's actual type — that's what virtual functions are for. After the connection breaks the mechanism still runs, only the implementation `Circle` wrote never gets a turn, and a reader of the code sees nothing unusual.

The author actually acted this scene out in `/tmp`: the base class renamed from `name` to `title`, the call sites updated, `-Wall -Wextra` all on, zero compile warnings, the program didn't blow up — it just printed `base` instead of `circle`. And after adding `override` to `Circle::name` and doing the same rename again, the compiler refuses it outright:

```text
c.cpp:4:17: error: 'std::string Circle::name() const' marked 'override', but does not override
```

Let's read that error line too: line 4, column 17, and in plain words it's marked `override` but doesn't override anything. Let's also recognize the weight of errors versus warnings: a line starting with error stops the build, a line starting with warning only reminds, and that's where `override` earns its keep — it moves a disconnection that would only surface at runtime into compile time and blocks it on the spot.

The `override` keyword itself costs nothing. Here's the checklist it brings: a function marked `override` must find an overridable virtual function of the same name in a base class, or compilation fails. The disconnection turns from a runtime mystery into a compile-time error, and whoever changes the base class knows on the spot which derived classes need touching.

The fix is ready-made: write the declaration as `std::string name() const override`, done in one glance, and the compiler guards you whatever the base class does later. If you've written mocks you've already seen it — `FixedClock`'s `now()` in [Mock and Test Isolation][ch04-04] is marked `override`, and the trailing parentheses of gMock's `MOCK_METHOD` carry it too. That article is advanced; not having read it doesn't affect this section.

Static analysis works in the opposite direction: you didn't write `override`, and it reminds you to add it.

Here's clang-tidy's own output. This round turns on more groups — modernize, performance, bugprone all present — so the output has more than one spot; we'll read the main character and leave the rest for the check-set section:

```terminal
$ clang-tidy shapes.cpp --checks='-*,modernize-*,performance-*,bugprone-*' -- -std=c++20
/tmp/tidydemo/shapes.cpp:9:5: warning: function 'name' should be marked [[nodiscard]] [modernize-use-nodiscard]
/tmp/tidydemo/shapes.cpp:9:25: warning: use a trailing return type for this function [modernize-use-trailing-return-type]
/tmp/tidydemo/shapes.cpp:14:5: warning: function 'name' should be marked [[nodiscard]] [modernize-use-nodiscard]
/tmp/tidydemo/shapes.cpp:14:17: warning: annotate this function with 'override' or (rarely) 'final' [modernize-use-override]
/tmp/tidydemo/shapes.cpp:14:17: warning: use a trailing return type for this function [modernize-use-trailing-return-type]
/tmp/tidydemo/shapes.cpp:20:19: warning: loop variable is copied but only used as const reference; consider making it a const reference [performance-for-range-copy]
/tmp/tidydemo/shapes.cpp:29:5: warning: use a trailing return type for this function [modernize-use-trailing-return-type]
```

Line numbers count lines in the full file; what's quoted here is an excerpt. `14:17` is exactly the `Circle::name` line, and `annotate this function with 'override' or (rarely) 'final'` means mark this function `override`, or in rare cases `final`. `final` is seldom used — once marked, classes below can't override a virtual function of that name, and tutorial settings don't run into it much, so having the warning introduce it is enough. Reading it works the same as the dangling warning: location plus plain language plus check name.

The other spots in the same round — `[[nodiscard]]`, trailing return types — are style-preference suggestions, not the same weight as a lost connection. Reading these means learning to weigh them, and how to weigh them is covered in the check-set section.

## The invisible copy: range-for by value

Still `shapes.cpp`; let's bring out the `Collection` class, with a comment at the end of the `load` loop line marking the problem:

```cpp
class Collection {
  public:
    void load(const std::vector<std::string>& rows) {
        for (auto row : rows) { // 按值拷贝每个 string
            items_.push_back(row);
        }
    }

  private:
    std::vector<std::string> items_;
};
```

Read the `auto row` declaration: every turn of the loop copies one `std::string` from the container in full. Short strings are covered by the small buffer in the standard library implementation; longer ones cost a real heap allocation plus a memory copy.

Expand a little on the difference between the small buffer and the heap. A short string's characters live inside the `string` object itself, so a copy moves the object and is quick. Once the string grows, the characters live in heap memory, and a copy has to request a new block and move the bytes over one by one. The two cases differ by orders of magnitude, and each loop turn is one copy, so once the count climbs the total stops being a small number.

The price of the copy is also set by the element type: if the container holds `int`, one loop turn moves a few bytes. If it holds a type that manages its own memory like `std::string`, one copy can drag in a heap allocation, and the heavier the element the wider the gap.

But the loop body does exactly one thing with `row`, and reading it bottoms out immediately: `push_back` files it into `items_`, pure read-only. Read-only work needs only a reference — switch `auto` to `const auto&` and the copy goes away entirely.

The day you write a loop that really does modify every element, by-value declaration is the right call, and what the tool reports is exactly the read-only-but-copied case.

On what grounds does the tool conclude read-only? Here's the basis: the loop body only reads `row`, never assigns to it, and never hands a non-const reference to it somewhere else, so const qualifies. Qualifying for const while taking by value means the copy is wasted, and `performance-for-range-copy` reports exactly this. The judgement follows the loop body's semantics; change the body and the judgement changes with it.

clang-tidy's report is the warning at `20:19` in the output above; let's read the sentence: `loop variable is copied but only used as const reference; consider making it a const reference` — the loop variable is copied but only used as a const reference, so consider making it one.

Taking one more look on behalf of human eyes: `auto` is convenient to write, and who stops to think about whether it copies. Static analysis judges by semantics, and an unnecessary copy of a read-only value gets reported. On a container of two elements we don't feel the cost. Switch to a log of thousands of lines, or a loop reading a file line by line, and every loop turn wastes memory bandwidth.

Performance problems often hide not in the algorithm but in the choice between `auto` and `const auto&`. This kind of spelling slips past us when reading code, and tests can't catch it either: tests check behavior, and copying twice versus referencing once behave the same.

Static analysis looks at the spelling itself, and that's where the division of labor with tests splits — we'll come back to it at the end.

## The check set needs choosing: turning everything on is noise

Every example above turned everything off with `-*` and then picked groups to enable. Why write it that way?

Newer clang-tidy has a temperament we've measured on our machine: without `--checks` it flatly refuses to work:

```terminal
$ clang-tidy dangle.cpp -- -std=c++20
Error: no checks enabled.
USAGE: clang-tidy [options] <source0> [... <sourceN>]
```

So every run has to state what's enabled with `--checks`, and `-*` becomes the opening move every time. Why pick? Turn all checks on at once and you'll see:

```terminal
$ clang-tidy dangle.cpp --checks='*' -- -std=c++20
/tmp/tidydemo/dangle.cpp:1:1: warning: system include cstdio not allowed [llvmlibc-restrict-system-libc-headers]
/tmp/tidydemo/dangle.cpp:2:1: warning: system include string not allowed [llvmlibc-restrict-system-libc-headers]
/tmp/tidydemo/dangle.cpp:3:1: warning: system include string_view not allowed [llvmlibc-restrict-system-libc-headers]
/tmp/tidydemo/dangle.cpp:5:1: warning: consider using 'std::string_view' to avoid unnecessary copying and allocations [modernize-use-string-view]
/tmp/tidydemo/dangle.cpp:5:13: warning: declaration must be enclosed within the 'LIBC_NAMESPACE_DECL' namespace [llvmlibc-implementation-in-namespace]
/tmp/tidydemo/dangle.cpp:5:13: warning: function 'make_greeting' can be made static or moved into an anonymous namespace to enforce internal linkage [misc-use-internal-linkage]
```

16 in total; we quote 6 here, enough to taste it. Those starting with `llvmlibc` are the rules of LLVM's own libc project — they block even `#include <cstdio>`, and functions have to be wrapped in its dedicated namespace. One starting with misc suggests moving the function into an anonymous namespace, and one starting with modernize suggests changing the return type to `string_view`.

Finish tasting: these rules are hard requirements inside LLVM's codebase, and moved into an ordinary project they're pure noise. Out of 16, the one that matters is still the dangling one; the rest are padding.

The group names are readable too: `bugprone` reports spelling that tends to cause trouble, `modernize` chases old spelling and suggests the new form, `performance` covers performance, `misc` collects things that don't fit elsewhere, and prefixes like `llvmlibc` and `fuchsia` are just project names — the dedicated rules of LLVM libc and the Fuchsia system respectively. When picking groups, read the prefix and you know who the rules were written for.

Turning everything on and using a narrow set each have a use, kept separate: everything-on is good for seeing what kinds of rules exist and how much ground clang-tidy covers in total. A narrow set is good for running every day, where every line it reports deserves a look. Demand the exploratory setting for daily use and the noise wears people down; take the daily setting exploring and you miss most of the rules.

Why newer versions simply default everything off is a matter of intent we won't guess at; what we do know is that running everything-on floods in LLVM's own rules wholesale, and the job of picking a check set lands with the project itself.

Here's how to read the `--checks` value: it's a string of wildcard rules (the tool calls this a glob), comma-separated, applied left to right, entries with `-` turn off what they match and those without turn on what they match, and `*` matches every check. So `-*` is everything off, and following it with `bugprone-*` turns on only that group.

What narrowing does, let's run it for you:

```terminal
$ clang-tidy dangle.cpp --checks='-*,bugprone-*' -- -std=c++20
/tmp/tidydemo/dangle.cpp:10:29: warning: std::basic_string_view outlives its value [bugprone-dangling-handle]
/tmp/tidydemo/dangle.cpp:11:30: warning: result of a `data()` call may not be null terminated, provide size information to the callee to prevent potential issues [bugprone-suspicious-stringview-data-usage]
```

The output comes back to the dangling warnings and we recognize them at a glance. The principle for picking groups follows the project: start with `bugprone-*` and `clang-analyzer-*`, since both groups report spelling that tends to cause trouble. Add `modernize-*` and `performance-*` to the team's taste. Specialized ones that serve a particular codebase, like `llvmlibc-*` and `fuchsia-*`, we generally don't turn on.

For what to keep and what to leave, we have two rulers. One is lineage: which project and which kind of rules the prefix points at, and only turn it on if it matches your platform and style. The other is ratio: after a group has been on for a few days, if the share of warnings worth looking at drops, turn it back off, narrow rather than wide. Measure with both rulers for every group you add, and the check set will hold up.

Once the combination is chosen, fix it in the project config so everyone runs the same set and the check set doesn't drift with people's memory. The narrow set used for the dangling example is the configured shape: start with `-*`, follow with the two groups `bugprone-*` and `clang-analyzer-*`; copy that, and append groups you want.

::: warning Put the star in the wrong place and everything is on
A bare `*` mixed into the glob string changes the meaning entirely. The author ran `-,*,bugprone-*` exactly as written: `-*` turned everything off, then the `*` in the middle put every check back, llvmlibc and fuchsia flooded back in, as busy as everything-on. When writing it, start with `-*` and put only group names you want after the commas; don't let a lone `*` slip in.

One more spelling the author tried: writing `-*` as a bare `-`, then following it with group names as usual. The output then gains a compiler-native dangling hint whose check name starts with `clang-diagnostic`, mixed in with clang-tidy's own warnings. For a clean run, write the full `-*`.
:::

## Wiring it into a CMake project: compile_commands.json

The commands so far were single-file with parameters handed over by hand after `--`; `-std=c++20` was passed manually. Once a project has many files, each with different include paths and macro definitions, passing them by hand stops being realistic.

CMake's proper route is to export the compile parameters to a JSON file, and we add one line to the CMakeLists:

```cmake
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
```

Add this line to the root CMakeLists and you're set; the root file of the skeleton in [Modern CMake project structure][structure] is exactly the right place for it.

After configure, the build tree gains a `build/compile_commands.json`; open it and see that every source file in the project has its full compile parameters recorded. It's generated by configure, not after the build finishes. If the build directory moves, remember to configure again so the database follows the new directory. clangd's completion and jump-to-definition pull the same file, so with this line in place the editor experience benefits too.

What the file looks like, one sentence: a JSON array with one entry per source file in the project, strictly speaking one entry per translation unit. A translation unit is a `.cpp` plus all the headers it expands, the complete unit the compiler processes in one go.

Each entry records which directory the compile command runs in, what the full command is, and where the source file is. clang-tidy finds it with `-p` and pulls parameters per entry, which is the same as carrying each file's real compile environment along for us.

Why the parameters are indispensable comes from how clang-tidy works: it too parses the source file from the top, which needs to find the headers and to follow the same macro definitions used at compile time. Missing include paths mean headers can't be found and the whole analysis comes up empty. Macro definitions that don't match the build put `#ifdef` down a different branch, and it's already analyzing a different program. The database records the parameters as they were, the analysis tool takes them wholesale, and the project it sees is the same one the compiler sees, so the report matches the real build.

The database is generated by CMake; don't edit it by hand. Reconfiguring refreshes it and hand edits get overwritten, so change parameters back in the CMakeLists.

As for what goes after `-p`, one note: just the build directory, no path to the database file needed; clang-tidy finds `compile_commands.json` in that directory itself, so writing `build` in the command sends it looking under `build/`.

On the clang-tidy side we point `-p` at the build directory and it reads the compile parameters itself, with no `--` needed afterward:

```text
build/compile_commands.json
$ clang-tidy -p build --checks='-*,bugprone-dangling-handle' dangle.cpp
/tmp/tidydemo/dangle.cpp:10:29: warning: std::basic_string_view outlives its value [bugprone-dangling-handle]
```

The dangling warning comes out as before, this time running with the full compile parameters. To wrap up: single file with parameters after `--` is enough for a one-off check of one file. The proper project route is `-p`.

Batch checking is covered by `-p` too. clang-tidy's usage hint says `<source0> [... <sourceN>]`, so the command line already accepts multiple source files at once, taking parameters per entry from the database and running several files one after another in a single command. We didn't run the batch here; it takes the same shape as the single file, and output we haven't run we don't quote.

## How to adjudicate a warning

Is every line the tool reports worth fixing? The first thing to accept when you get warnings is that they don't all need fixing: static analysis produces false positives, and there's also the "the rule is fine, it just doesn't apply to this project" case — the `llvmlibc` spots in the check-set section are a ready example.

Adjudicate one by one: fix the ones that are genuinely problems, and for the ones judged not to fix, leave the reason behind in the commit message or review description, so reviewers don't have to guess why a warning was left alone.

The decisions fall into two kinds. One is the tool being wrong — the warning doesn't match the code, and this kind may vanish on a version change. The other is the rule being fine but not accepted by this project; keeping those only means they make their presence felt every day, so just turn them off in the check set.

The two kinds end up in different places, but both deserve a sentence on why, so that half a year later anyone looking back doesn't have to re-investigate.

What a false positive actually looks like, we don't have one on hand — it varies with the tool version. When you hit one, follow the same process: read the context around the line the warning points at, check the semantics against the language rules, and if it doesn't check out leave a reason for not fixing; if it does, change the code.

A "don't fix" decision isn't one person's call. The reason goes into the review description, reviewers can see it and raise disagreement on the spot. If the same warning shows up again some day, the record shows whether it's been through this before and the argument doesn't have to be rebuilt from scratch. Tools get upgraded every so often and old false positives may disappear on their own, so rerun the warnings judged not to fix and overturn the ones that should be.

Adjudication and the check set interlock. For what's judged "the rule is fine, it doesn't apply here", remove it from the `--checks` string and the source of the daily nagging is cut off. The removal gets a reason too, going through the same review, so someone reviewing later can see whether it moved and why.

Let's also lay out the relationship with chapter 4. From [Catch2 Basics][ch04-02] onward, tests check behavior: you feed input in and see whether the result is right. Static analysis checks the spelling: dangling, a missing `override`, a copy by value — all problems visible before running.

The two tools don't replace each other, so use both: run clang-tidy alongside filling in tests, and both directions are covered.

The dangling example makes the complementarity most concrete; one more look: give `dangle.cpp` a test that passes when the output is `hello`, and the luck doesn't decrease — the test passes along with it. Static analysis doesn't touch luck: it reads the binding statement and reports.

Warnings piling up over time are the real trouble, and having seen everything-on we know the scale: today you pick 2 lines out of 16 to look at, and by the day it reaches dozens, noise drowns the signal and people start ignoring warnings.

Narrow the check set so every warning is worth a look, and the tool holds up. Wiring clang-tidy into CI as a gate belongs to chapter 6 and isn't covered here.

## The division of labor with the two articles ahead

This article's scope is problems visible before running. Two more articles follow in chapter 5 — see the [chapter index][ch05-index] for the list, and for now it's enough to remember the direction as planned: "Sanitizer" is dynamic checking, where the program actually runs and memory errors and undefined behavior are caught at runtime. The other covers formatting and automation, stringing this chapter's tools into a process the machine guards for us.

Spelling goes to static analysis, runtime goes to Sanitizer, and with chapter 4's tests covering behavior, the three together cover their shares.

If you want the whole leak-finding setup in place in the project, here's an order that works: run clang-tidy on the code you have with the starter combination from the check-set section, and take the resulting warnings through the adjudication process. For modules with no tests yet, fill them in the way chapter 4 lays out. Once both are turning, schedule the planned Sanitizer into the routine later. The order isn't absolute; a project with neither started can begin from either end.

## On reproducing the output

The commands and output quoted come from one measured run on the author's machine: WSL2, clang-tidy 23.1.3 (LLVM), g++ is GCC 16.2.1. The number of warnings and which check names get reported follow the clang-tidy version and also how `--checks` is written; on a different version your counts may not match.

When you line the text up against your output, here's how: check names follow the source, so any name the text reported that you also get counts as a match. Counts move with the version, the check set, and the headers together; a mismatch doesn't mean you ran it wrong.

The parts that don't change — count them off: the dangling warnings sit at line 10 column 29 and line 11 column 30 of `dangle.cpp`, and if the source doesn't move they don't move. In `shapes.cpp` the `override` warning is at line 14 column 17 and the range-for copy warning at line 20 column 19. The 28 in `Suppressed 28 warnings` doesn't need matching: 27 come from headers and a different header set gives a different number, and the remaining one was blocked by the filter.

The paths are from back then. `/tmp/tidydemo` is the directory holding the experiment files, `build` is the build tree under it, and when you run it you'll have your own paths.

The compile-time error for `override` comes from a temporary verification file; here's where it came from: a few lines only, never added to the examples directory.

One word on how the two command forms differ. In the `-p` form the compile parameters are supplied by compile_commands.json.

## The accompanying example

The examples are under `code/examples/vol7/tidy/`; let's go through the four files:

- `dangle.cpp`: the dangling `string_view`; compiled and run directly, it happens to print `hello` this time, and static analysis reports it without running.
- `shapes.cpp`: `Circle::name` missing `override`, and `load`'s range-for copying by value; both excerpts were quoted in the body.
- `bugs.cpp`: a narrowing conversion stuffing 300 into a `char`; `bugprone-narrowing-conversions` reports it, the body doesn't go into it, and it's left for you to practice on.
- `README.md`: one clang-tidy command for each of the three files, and the check names they produce match the body.

If you want to walk through it yourself, go into the examples directory and run the commands in the README; the check names that come out match what the body quoted.

To see the difference between the narrow set and everything-on, swap the `--checks` value to the two spellings from the check-set section and rerun the same command.

## References

- [clang-tidy official docs][clang-tidy-docs]: the glob semantics of `--checks` and how `-p` connects to compile_commands.json come from here.
- [clang-tidy checks list][clang-tidy-checks]: every check name the body reported has a documentation page here.

[prev]: ../chapter04-testing/05-coverage-and-embedded-testing.md
[ch04-04]: ../chapter04-testing/04-mock-and-isolation.md
[ch04-02]: ../chapter04-testing/02-catch2-basics.md
[structure]: ../chapter01-cmake-fundamentals/05-modern-project-structure.md
[ch05-index]: index.md
[clang-tidy-docs]: https://clang.llvm.org/extra/clang-tidy/
[clang-tidy-checks]: https://clang.llvm.org/extra/clang-tidy/checks/list.html
