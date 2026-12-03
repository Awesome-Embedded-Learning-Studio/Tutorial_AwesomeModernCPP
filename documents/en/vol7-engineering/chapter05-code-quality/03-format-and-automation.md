---
title: "Formatting and automation: leave layout to clang-format, leave checks to exit codes"
description: "Indentation by feel and spacing by mood leave half the lines in a diff with nothing to do with logic: the repo's .clang-format lines messy.cpp up in one pass, two runs in a row produce identical output, --dry-run --Werror turns 'not formatted' into exit code 1, .clang-tidy fixes the check set into the project, and a pre-commit hook gates things before the commit lands — every command and every line of output here comes from a real run"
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
  - "vol7 ch05 02: Sanitizer"
  - "vol7 ch05 01: Static analysis"
  - "vol7 ch00 05: Modern CMake project structure: how to lay out directories, how to split CMakeLists"
related:
  - "Sanitizer"
  - "Static analysis"
  - "Modern CMake project structure: how to lay out directories, how to split CMakeLists"
translation:
  source: documents/vol7-engineering/chapter05-code-quality/03-format-and-automation.md
  source_hash: 324a55419554df1dfd214f853a632c41816f45e4e84c73cca798c7aee886262e
  translated_at: 2026-12-03T16:19:44Z
  engine: deepseek-flash
  token_count: 8270
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# Formatting and automation: leave layout to clang-format, leave checks to exit codes

In the last article, [Sanitizer][prev], we mapped out how chapter 5 splits the work: static analysis looks for problems at the level of how the code is written, and Sanitizer looks for memory errors and undefined behavior that only show up at runtime. Both articles are about whether the code is correct, and there's a more basic layer neither of them touched: what the code looks like. Two people write the same logic, one indents with two spaces and one with four, one puts a space after commas and one doesn't, and half the lines in the diff have nothing to do with logic — they're pure layout differences.

We don't want to hand this layout layer over to feel and mood anymore. The examples are under `code/examples/vol7/format/`, `messy.cpp` is a piece of unformatted code, and there's a `.clang-format` at the repo root that's actually in use. The tool lays the formatting out according to the config, turns "not formatted" into a non-zero exit code, and then lets git gate things before the commit. That's the chain this article walks.

By the end you'll be able to lay code out with the repo's `.clang-format`, run the check with `--dry-run --Werror`, and put a local hook in place that gates commits for you; the `.clang-tidy` link makes the check set travel with the repo. CI is chapter 6 and we haven't gotten there yet — the local setup in front of you works today.

The snippets in the body match the examples word for word; the commands and output are transcribed as they ran; the paths and counts that can vary are laid out at the end. Four things show up in chain order: the formatting tool, the exit code, the `.clang-tidy` config, the git hook. Every link was measured; we don't paste anything we haven't run.

None of the examples get a build system; one file run by hand is enough. The engineering-level wiring is the same as what the first article said about clang-tidy: the config lives in the repo, the tool travels with the repo.

## Formatting differences are noise in the diff

Both tools from the previous two articles check "is it correct". clang-tidy reports dangling references, missing `override`, and wasted copies without running the program; Sanitizer runs and catches out-of-bounds and overflow. We've read both sets of reports. Let's move the camera: another kind of trouble, where the code is right but looks a mess.

"Lined up or not" is a separate check, and what it governs comes down to a few things over and over: how many spaces of indent, whether the brace at the end of a line attaches, the spaces around commas and operators, the order of includes, where long lines wrap. Any one of these on its own is neither right nor wrong; dumped into a diff they're layer after layer of red and green, and you have to filter them out yourself while reviewing.

Filtering costs something. We read a diff by scanning line by line; each noise line costs one more breath, the real logic lines are squeezed in among them, and once your eyes are tired it's easy to let something through. git's line-by-line comparison also gets lost when a whole block is reflowed — the two sides no longer line up and the content won't connect, which is even more confusing.

We've all seen formatting standards written up as documents in plenty of projects, and in most of them the document ends up in a corner nobody opens, and new code keeps getting written every which way. A standard only has teeth when it lives in a file a tool reads; people deal with the tool, not with the standard's clauses.

Where do the differences come from? We can count several sources: everyone's feel differs, editors' default formatting differs, code copied from another project still carries that project's style. Rely on people remembering an agreement and memory drifts; rely on verbal reminders in review and reminders get missed; and as the project grows, formatting files one by one by hand stops being feasible.

Noise has another cost that lives in the history. git records which change each line belongs to, and a pure-formatting commit rewrites the blame on every line; a few months later, when you go back and ask "who changed this line", you hit the formatting pass, not the person who wrote the logic.

So we never wanted a person to handle this: layout goes to the tool, and what's left in the diff is the logic a human should review. The repo comes with its own worked example — under the example directory `code/examples/vol7/format/` there's `messy.cpp`, and we'll paste the whole thing, word for word with the example:

```cpp
// 一段没排版的代码：缩进乱、空格随意、一行塞太多
#include <cstdio>
#include <vector>
#include <string>
class Inventory{
public:
void add(const std::string& name,int count){items.push_back({name,count});total+=count;}
int total()const{return total;}
private:
std::vector<std::pair<std::string,int>> items;
int total=0;
};
int main(){
Inventory inv;
inv.add(std::string("apple"),3);
inv.add(std::string("banana"),7);
std::printf("total %d\n",inv.total());
return 0;
}
```

Reading it line by line, the logic makes sense: an `Inventory` class handles restocking and the total, and `main` takes in two items and prints the total. The problems are all in the layout: `class Inventory{` has the brace glued to the class name, `add`'s function body is all crammed onto one line, `public:` sits flush against the left margin with no indent, and the include order looks random. The comment on the first line explains what the file is, and it's the one part that is neatly laid out.

The same directory also has `messy.formatted.cpp`, the same code after formatting. The difference between the two files is the whole job the formatter does. The `.clang-format` at the repo root isn't decoration either — this tutorial repo's own C++ code is laid out by it, and we'll read it as a sample later.

## clang-format: config in, layout out

The tool that does the work is clang-format, from the same LLVM family as clang-tidy: one handles layout, one checks semantics, and the division of labor lines up neatly. Its job fits in one sentence: read the code in, hand the layout result back out according to the config. Installing the LLVM toolchain usually brings it along; our machine's version is 23.1.3 (LLVM), and the source is recorded in the reproducibility section at the end.

The example's README records three ways to run it: print straight to standard output, write back in place with `-i`, and check without changing anything with `--dry-run --Werror`. In this section we use the first; writing back in place with `-i` is recorded in the README, and the check-without-changing run is saved for the next section.

We feed `messy.cpp` to the tool as-is, and `--style=file` makes it read the `.clang-format` in the current directory:

```terminal
$ clang-format --style=file messy.cpp
// 一段没排版的代码：缩进乱、空格随意、一行塞太多
#include <cstdio>
#include <string>
#include <vector>
class Inventory {
  public:
    void add(const std::string& name, int count) {
        items.push_back({name, count});
        total += count;
    }
    int total() const { return total; }

  private:
    std::vector<std::pair<std::string, int>> items;
    int total = 0;
};
int main() {
    Inventory inv;
    inv.add(std::string("apple"), 3);
    inv.add(std::string("banana"), 7);
    std::printf("total %d\n", inv.total());
    return 0;
}
```

Let's read the output against the original file. The includes are reordered into alphabetical order: `cstdio`, `string`, `vector`. `class Inventory{` becomes `class Inventory {`, one space between the brace and the class name, with the class body on new lines and indented. `add`'s function body spreads from one crammed line into four, one statement each. `public:` and `private:` drop back to two spaces of indent, and the class members indent four. The `&` in `const std::string& name` stays glued to the type.

There's also a blank line inserted before `private:`, and we'll note that too. Not one word of logic moved; everything that moved was layout.

From this output we can see the tool moves spaces, newlines, and the order of lines; it doesn't touch identifiers, literals, or the words inside comments. Its territory is layout, semantics belongs to clang-tidy, and the two tools keep a clean split.

These changes aren't whatever the tool felt like; each one can be traced back to the config. Here's the head of the repo-root `.clang-format`:

```yaml
---
# .clang-format 配置文件
# 用于 clangd 格式化和代码检查
# 生成日期: 2026-02-15

# 基础风格: LLVM (简洁现代)
BasedOnStyle: LLVM

# 缩进设置
IndentWidth: 4
UseTab: Never
ColumnLimit: 100

# 大括号风格: 附加式 { 在语句末尾
BreakBeforeBraces: Attach

# 指针/引用星号位置: 左侧 (int* a)
PointerAlignment: Left
DerivePointerAlignment: false
```

The first line, `BasedOnStyle: LLVM`, is the whole config's foundation: it takes the LLVM project's own style as the base, and every item not written in the config follows LLVM's defaults. The items after it are the project's own choices, and we'll read them one by one. `IndentWidth: 4` sets the indent to four spaces, `UseTab: Never` bans tabs, `ColumnLimit: 100` puts a cap on line width. `BreakBeforeBraces: Attach` fixes where the brace goes: attached style, `{` stays at the end of the statement's line. `PointerAlignment: Left` fixes which side `*` and `&` cling to — the type side — and `DerivePointerAlignment: false` turns off the habit of guessing the alignment from what a file currently looks like.

The changes in the output line up one for one with these items. The four-space member indent comes from `IndentWidth: 4`, the braces staying at the end of the line in `class Inventory {` and `int main() {` come from `BreakBeforeBraces: Attach`, and the `&` in `std::string& name` clinging to `std::string` comes from `PointerAlignment: Left`. Treat the output as a quiz on the config and trace each one back; you'll find them all.

`ColumnLimit: 100` doesn't show in this sample: after formatting, no line hits the cap, so the long-line wrapping it does isn't demonstrated. The cap governs big lines in big files — when a line of code runs past 100 columns the tool wraps it for you, and the wrap position follows the config too.

The include reordering traces back to a spot further down the config; we'll pull those lines out of the repo file too:

```yaml
# 包含块排序
SortIncludes: true
IncludeBlocks: Preserve
```

Let's put a plain-English line on those two: `SortIncludes` governs whether includes get reordered, and `IncludeBlocks: Preserve` says blocks separated by blank lines are kept as they are — the block order doesn't move, only the sorting inside a block.

Short functions trace back too. `int total() const { return total; }` stays entirely on one line, which matches `AllowShortFunctionsOnASingleLine: Inline` in the config — short functions defined inside a class are allowed on a single line. The blank line before `private:` has no separate item in the config; it comes from the default arrangement in the LLVM base. Writing only the differences in the config and letting the base handle the rest is the usual way this kind of file is written; the repo-root config is more complete, but the idea is the same.

There's somewhere to look up items that aren't written, too. The ClangFormatStyleOptions page in the references at the end lists every config option and every style's defaults; check the base's behavior against it, using the items written in the config as anchors and looking the rest up on that page.

The comment at the head of the config gives the date it was generated, 2026-02-15, and what it's for: formatting and code checking for clangd. When you hit the format shortcut in your editor, clangd reads exactly this config, pulling the same file the clang-format command line does, which is why the two don't fight over the result.

The config file goes into version control with the repo, and changing it goes through the same review as changing code. Which indent is better, whether braces should go on a new line — we won't weigh in on that kind of taste argument. This article takes exactly one position: one project, one config, and the whole project's layout is unified by it automatically.

The config can evolve in our hands, too. Today we set a four-space indent; if the project wants to change it someday, change the config, send it through review once, run `-i` over the whole project once, and it's all absorbed in one go; after that the diffs go back to looking clean. Change the style in one commit, not scattered through every day's code.

::: tip Changing the config doesn't re-layout old files
When you change the config file, you change the layout going forward; files already sitting in the repo won't straighten themselves out. After changing the config, run `clang-format -i` over the existing files and make the layout adjustment its own commit — don't mix it with logic changes, so the diff stays clean.
:::

One more thing we checked on purpose: run the same file through twice, and the two outputs don't differ by a single character. Formatting converges — a file that's been through once comes back as itself. Sounds obvious, but it's actually the bottom line for whether a formatter is worth trusting; if some other tool left things more crooked after a pass, it wouldn't be worth trusting. If you want to check it yourself, save the output and run it twice, compare, and you'll see.

## dry-run: turn "not formatted" into an exit code

Lined up is only half the story; the other half is "how do you know whether a file is lined up". We can't eyeball it line by line, and a project with dozens of files certainly can't be eyeballed. The tool has to give an answer a machine can read. clang-format's `--dry-run` does exactly that: no writing, just checking, reporting wherever it finds something that doesn't match the config. Add `--Werror` and the reports get promoted to errors, and the exit code turns non-zero.

Still-messy `messy.cpp`, we run it once:

```terminal
$ clang-format --style=file messy.cpp --dry-run --Werror
messy.cpp:2:1: error: code should be clang-formatted [-Wclang-format-violations]
#include <cstdio>
^
messy.cpp:5:16: error: code should be clang-formatted [-Wclang-format-violations]
class Inventory{
               ^
messy.cpp:5:17: error: code should be clang-formatted [-Wclang-format-violations]
class Inventory{

[exit 1]
```

The report format is the same as clang-tidy's warnings: file, line, column, plus a plain sentence — we read it the way the first article did. The check name `-Wclang-format-violations` puts the nature in the name: a clang-format violation. Note the `error:` at the front too; the first article covered the difference in weight between error and warning: error blocks the build, warning only reminds. Here the error is what `--Werror` looks like when it treats violations as errors, and what gets blocked is this check's exit code.

Let's trace the three reports back to the config one by one. Line 2, column 1 points at the first include; compared with the formatted output, the includes were reordered here, `vector` originally came before `string`, and `SortIncludes: true` requires alphabetical order, so the violation lands on this block's head.

The two on line 5 we'll check too; they anchor on `class Inventory{`, and column 16 is exactly the brace's column: the brace is glued to the class name where the config wants a space, and the class body is crammed onto one line where the config wants a new line and an indent.

What we pasted is an excerpt, not the whole thing (there are 32 violations in total); the three shown are enough to make the mechanism clear. `messy.cpp` doesn't move, so when you rerun it the line and column numbers shouldn't change — same reasoning as the first article's point about dangling warning positions: the source doesn't move, so the position doesn't move.

Let's look at the exit code on its own. It was captured separately, without going through a pipe; the 1 came back from the command itself. That number is for the machine to read: scripts and pipelines judge whether a step succeeded by the exit code. Chapter 4 ran ctest, whose summary line's 100% or failure list showed us at a glance where the tests stood, and in the [Sanitizer][prev] article ASan turns the process's exit result into 1 — the same number is what machines use to talk to each other.

We ran the other half of the comparison too. A formatted file through the same command prints nothing and exits 0. The first article's `dangle.cpp` passes the check too, exit code 0; it was written to the repo's formatting from the start, four-space indent, attached braces. The tool doesn't report just because a file exists; when you write to the config, passing is what should happen.

Let's put the same checker's two faces side by side: a messy file hands over a violation list plus exit code 1, a formatted file gives zero output plus exit code 0. "Lined up or not" now has an answer that doesn't need a human.

Passing isn't a look we picked for the demo. In a project, files written to the config should all produce zero output and exit code 0; a report is the exception. Carry that expectation into your daily work and the checker earns the right to be a gate.

One note on `--dry-run` not writing files. Checking and modifying are two separate actions; checking only answers "lined up or not", and whether and when to change things stays with the person. To write back in place you use `-i`, which the README records; after writing back, run the check again and the report should go to zero. All the demos in this article take the check-don't-change route, so formatted files can sit next to the originals for comparison.

The two switches each handle half, so let's look at them separately. `--dry-run` handles check-don't-change, `--Werror` handles treating violations as errors — the README's words are that with it, violations produce a non-zero exit code. We didn't test what `--dry-run` without `--Werror` looks like, so we won't paste it; used together they're the form that works as a checker.

Fixing things isn't hard either. The report only points at positions; the answer isn't in the report, it's in the tool's hands: run the command without dry-run to print the formatted result to standard output and fix along with it, or just write back with `-i`. Fixing layout is mechanical work; fixing a dangling reference needs a person to think. Two different things.

A project has more than one file; the same command run over each file in turn does it. We won't build a batch loop in this article — in the hook section git lists the files for us, and you'll see what the loop looks like then.

The exit code is a language machines can read; let's say this link's landing point once more: people read the report's text, scripts read the exit code, the same check serving two kinds of consumer. That the hook can gate automatically depends on it.

## .clang-tidy: fix the check set into the project

clang-format's config lives in `.clang-format`, and clang-tidy's check set has its own config file too: `.clang-tidy`. The first article covered the new clang-tidy's attitude — without `--checks` it outright refuses to work, reporting `no checks enabled.` — so every command in that article hung a `--checks` on to say what to turn on. `.clang-tidy` changes that situation; we put one in the directory where we run the command, with a single line inside:

```text
Checks: '-*,bugprone-dangling-handle'
```

Now we run clang-tidy again, without `--checks` on the command line, still on the first article's dangling `dangle.cpp`:

```terminal
$ clang-tidy dangle.cpp -- -std=c++20
/tmp/fmtdemo/dangle.cpp:10:29: warning: std::basic_string_view outlives its value [bugprone-dangling-handle]
```

The dangling warning comes out as-is, the same one as the narrow-set run in the first article — line, column, check name identical to the character. The check set isn't written on the command line; it comes from the `.clang-tidy` in the directory. Let's decode the config string too: `-*` turns off all checks, then `bugprone-dangling-handle` turns one back on; the glob syntax is exactly what follows `--checks` — comma-separated, minus turns off, the rest turn on. The first article broke down that syntax, and it's reused here as-is.

Is the source really in the config file? We proved it by deleting it. Once the file is gone, the same command goes back to the first article's error:

```text
Error: no checks enabled.
USAGE: clang-tidy [options] <source0> [... <sourceN>]
```

Let's lay out the division of labor between command-line arguments and config files. `--checks` answers "what does this one run use", follows your fingers, whatever you type is what you get. `.clang-tidy` answers "what does this project always run", follows the repo, is there after a clone, and everyone runs the same set.

There's another benefit, let's name it: commands get shorter. In the first article every clang-tidy carried a long `--checks` string; now the command line has only the file name, the check-set details are tucked into the file, and whoever types the command doesn't have to run the glob syntax through their head.

Checks alone is enough for our demo because the first article already covered the principles for picking a check set: look at the prefix for the origin, at the ratio for how worth-looking-at it is, and prefer narrow over broad. This article doesn't re-pick; it just moves the picked result into a file, and once it's in there it becomes part of the project, with changes going through review.

The first article's section on check sets said the chosen check combination should be fixed into the project config and not left to drift with people's memory. The landing spot is here: we write the narrow demo set into `.clang-tidy` (carrying only the one `bugprone-dangling-handle` check; the first article fixed the `bugprone-*` plus `clang-analyzer-*` combination, and a project configures it that way), and it goes into version control with the repo. A new colleague clones it, installs the tools, runs it, and gets exactly the project's set, without having to ask an old member what the check set is. The argument about scope gets settled once, when the config is merged; after that the tool enforces it for the whole project.

Let's put the two config files side by side. `.clang-format` governs layout, `.clang-tidy` governs the check set; both belong at the repo root, both go into version control, and they do the same kind of thing: the tool reads a file and doesn't ask a person. After this article, using formatting and static analysis no longer depends on anyone's memory.

Fixing configs into files is something we've seen more than once in volume seven. Compile arguments are fixed in compile_commands.json, which the first article just used; build profiles are fixed in [CMakePresets.json][presets]; and fixing the tools' own behavior is what this article's two config files do.

One boundary note: `.clang-tidy` can hold more than the Checks item, and how the tool finds the config file and how multiple directories each get their own configs weren't measured in this article; we only verified the working and non-working states in the demo directory. For deeper configuration, go by the official docs.

## git hook: gate before the commit

Config there, checker there, one link left: a person has to remember to run it. You forget to run the formatter, forget to pass dry-run, and messy files still slip into a commit. git's hook fills in the "remember" part: put a script named `pre-commit` under `.git/hooks/`, git runs it before every commit lands, and if the script's exit code is non-zero the commit is bounced right there.

We only meet the hook when committing; add, diff, log don't go through it, so in daily use you don't notice it — it steps out at the moment of the commit.

We installed a measured `pre-commit` in the demo's small repo, and here's the whole script:

```sh
#!/bin/sh
# 提交前检查所有待提交的 .cpp 是否符合 clang-format
for file in $(git diff --cached --name-only --diff-filter=ACM | grep '\.cpp$'); do
    clang-format --style=file --dry-run -Werror "$file"
done
```

Let's read the script. `git diff --cached --name-only --diff-filter=ACM` lists the added, copied, and modified files in the staging area; the pipe into `grep '\.cpp$'` keeps the ones ending in `.cpp`. The for loop hands each one to `clang-format --style=file --dry-run -Werror`, still the checker from the dry-run section, with the same arguments. The list order is alphabetical by path as git sorts it, so `dangle.cpp` comes before `messy.cpp`, regardless of the order you ran git add in.

Let's look at the failing case: whichever file reports, clang-format's exit code is 1, and whether that non-zero value fails the commit depends on which file comes last: in this article's demo the messy file comes after the clean one, the script ends with it, and the commit is rejected. If the clean file came last, the script would end with exit code 0 and the violating file would slip through. To close that hole the hook script has to explicitly record the failure and then exit; that's one more line of writing, and what we measured is the simplest version — this limitation is stated as it is. git takes the non-zero exit code and bounces the commit. The loop's temperament is worth a look too: a checker error doesn't break the loop, so committing several files prints every file's errors, and you fix them all together after one pass; git only looks at the script's exit code at the end. When there's no `.cpp` in the staging area the loop never runs, the script exits 0, and the commit goes through as usual — this hook only cares about `.cpp`.

One word on the `--style=file` in the hook: it's the same switch the earlier sections use; point it at a config and it checks by that config, and the checking standard doesn't change just because the entry point did.

The demo repo is a separate little repo in `/tmp`, `init`ed once, holding two files: `messy.cpp` is another messy file, and `dangle.cpp` is taken from the first article's example directory `code/examples/vol7/tidy/`. We stage both and commit:

```terminal
$ git add messy.cpp dangle.cpp && git commit -m "add code"
[commit exit 1]
```

The commit was rejected. Everything the hook printed was clang-format reports; here's an excerpt:

```text
messy.cpp:1:16: error: code should be clang-formatted [-Wclang-format-violations]
messy.cpp:1:17: error: code should be clang-formatted [-Wclang-format-violations]
messy.cpp:2:8: error: code should be clang-formatted [-Wclang-format-violations]
messy.cpp:3:34: error: code should be clang-formatted [-Wclang-format-violations]
messy.cpp:3:44: error: code should be clang-formatted [-Wclang-format-violations]
```

We checked the five reports and they all come from `messy.cpp`. The line and column numbers don't match the dry-run pass, which is no surprise: the demo repo's `messy.cpp` is a separate messy file, not the one in the example directory, and different files naturally have different line numbers. The hook doesn't add its own message either — whatever the checker reports is what the committer sees. A look at the history shows the commit didn't come in:

```text
1947daf init
```

We format the messy file and commit again, and this time it goes through:

```text
[commit exit 0]
 2 files changed, 17 insertions(+)
 create mode 100644 dangle.cpp
 create mode 100644 messy.cpp
```

Look at the history again, and both files came in:

```text
25d732a add code: formatted
1947daf init
```

What's the difference between rejected and let through? Put the two commits side by side: not one word of the code's logic moved, only the layout. The checker recognizes that layout layer; whether the logic is correct is none of its business — that's the previous two articles' tools.

The chain comes full circle here; let's string it together: the config sets the layout, dry-run produces the exit code, the hook uses the exit code to block the commit. A messy file can't get into the history on the author's own machine, and never makes it as far as a reviewer frowning at it.

The hook's limitation goes out in the open. `.git/hooks/` is inside the `.git` directory, `.git` doesn't go into version control, and a clone won't bring the hook along — every colleague has to install it themselves, and for anyone who doesn't, this layer of gating is a dead letter. A local hook is insurance you give yourself; it covers you, not others.

The layer everyone has to pass is CI, where commits go to the remote for a unified check and nobody can get around it. How CI does it belongs to chapter 6, which will be updated as planned; just remember the direction. The script's own installation steps (where to put it, giving it execute permission) are covered more fully in git's own docs; this article only demonstrates what it looks like when it runs.

::: warning The hook only checks .cpp
If what you put in the staging area is a header or a CMake file, this hook doesn't check a single character and lets it straight through. To cover other file types, widen the grep pattern in the script; after changing it, try it with a messy file, see whether the commit gets rejected, and only hand it to daily use once you've confirmed it blocks.
:::

## The three articles together

Chapter 5's three articles are all in place now; let's gather the division of labor. [Static Analysis][analysis] governs problems at the level of how you write: dangling, missing `override`, wasted copies — reported without running. Sanitizer governs runtime: out-of-bounds memory, signed overflow — only visible when it actually runs. This article governs handing style unification and checking actions to the machine: layout no longer by feel, checks no longer by memory.

Put the three on the same layer and they're doing the same kind of work: taking mechanical judgments out of people's hands. Dangling or not, out of bounds or not, lined up or not — the standard is written clearly, and a clearly written judgment goes to the tool. The part that needs a human stays with humans: whether to act on a warning is the judgment method the first article covered, and which style to pick is a one-time decision when the config is merged.

Add chapter 4's tests and we've got a full circle of the things in a project that should be machine-run: whether behavior is right goes to tests, whether the way it's written has problems goes to static analysis, whether something goes wrong at runtime goes to Sanitizer, whether the layout is lined up goes to this article. Four lines each checking their own thing, together standing guard over the code for us.

Chapter 6, as planned, moves this set of checks into the pipeline; the local hook is voluntary insurance, CI is the gate everyone shares, and we'll expand on it there. Our daily rhythm can go like this: format a file after writing it, let the hook gate the commit, keep the check set traveling with `.clang-tidy` — none of the three costs memory, and once the habit is natural, formatting differences disappearing from diffs becomes the project's default state.

If you want to get hands-on, the path is plain too: put the example directory's two files side by side and read them, run formatting and dry-run with the repo config, and feel out the correspondence between config and exit code. Then put a `.clang-format` in your own project root and have the command line and the editor read the same config. If there's a git repo, install a minimal `pre-commit` the way the hook section shows; installation follows git's own docs, and how to verify it once installed is walked through in the body.

Once these three are in place, new files are in the same layout from the moment they're written, and the diffs we review have only logic left; the guarding is handed to the config and the exit code.

## On reproducible output

The commands and output pasted here come from one measured run: WSL2, clang-format 23.1.3 (LLVM), the repo-root `.clang-format` as config, 2026-11-30. The hook section used the local git; the tidy section's demo directory is `/tmp/fmtdemo`, and the hook's demo repo is also a separate one in `/tmp` — neither is the example directory. We're recording the environment as it was; when you run it, the paths are yours.

The formatting output follows two things: the tool version and the config file. Upgrade the tool or change config items and the output may shift; if yours differs from the body here and there, that's not a mistake on your part. Check it the way the previous two articles did, against structure: includes sorted alphabetically, class bodies on new lines with indent, braces attached at line ends — these are written in the config, and as long as the version doesn't change them, they don't change.

`messy.formatted.cpp` in the examples is the archive of that formatting output; read it against the body and it should match character for character — if it doesn't, check the version and the config.

The exit code only has two values, 0 and 1, and follows whether the file is lined up. The version affects the report text and the line and column numbers, not the exit code itself. Rerun the `messy.cpp` and `messy.formatted.cpp` pair and the reported positions should line up; when they don't, check whether the config on your machine is the same file as the repo root's.

A word on the basis for the two screens of hook output. The five error lines are an excerpt of git commit's output, not the whole thing; they're the error lines from messy.cpp. When a commit is rejected, git hands the hook's output back to the committer as-is, and how much you see follows how many violations there are.

How the config file is found by the tool, and whether subdirectories need their own copy, weren't measured in this article; for more, go by the official docs. The hook demo's output is excerpted from that measured run, git's version follows the machine, and the hook mechanism itself is quite stable.

## The accompanying example

The examples are under `code/examples/vol7/format/`; let's go over the four files:

- `messy.cpp`: the unformatted original, pasted in full in the body; the dry-run error excerpt (the body pasted three, there are more in total) comes from it.
- `messy.formatted.cpp`: the archive of the same code after formatting, character for character identical to the output pasted in the body.
- `dot-clang-format.example`: an archived copy of the repo-root `.clang-format`; file names starting with a dot don't show on the web page, so it's stored under a changed name here.
- `README.md`: one line each for the three ways to run — format, write back in place, check only — and it also says where `--style=file` looks for the config.

If you want to walk through it yourself, go into the example directory and run the commands from the README, comparing the output against `messy.formatted.cpp`. There's also a small change to try: set `IndentWidth` in `.clang-format` to 2 and rerun; the indent follows, and the correspondence between config items and output is even clearer.

## References

- [clang-format official docs][clang-format-docs]: the descriptions of `--style=file`, `--dry-run`, `-Werror`, `-i` and the other command-line arguments come from here.
- [ClangFormatStyleOptions][clang-format-style-options]: the complete option table for `.clang-format`; `BasedOnStyle`'s base mechanism and every option's default are here. For items the repo config doesn't expand on, this page is the authority.

[prev]: 02-sanitizer.md
[analysis]: 01-static-analysis.md
[presets]: ../chapter01-cmake-fundamentals/04-cmake-presets.md
[clang-format-docs]: https://clang.llvm.org/docs/ClangFormat.html
[clang-format-style-options]: https://clang.llvm.org/docs/ClangFormatStyleOptions.html
