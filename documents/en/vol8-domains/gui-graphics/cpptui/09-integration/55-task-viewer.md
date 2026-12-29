---
title: "55 · Writing a Build Task Viewer with Our Own Framework"
chapter: 9
order: 55
description: "Draw one row of progress each for compiling, linking, and testing, then select linking and shrink the window. We'll let the task viewer run independently and give it a test that can replay user actions."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["54 · Borrowing the Dashboard's Drawing Code for the Configurator"]
related: ["56 · How Close Is Our Framework to Everyday Use"]
current_status:
  title: Work in progress
  detail: This early draft was written with an LLM. We’re sharing it now to get feedback.
  variant: polishing
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/09-integration/55-task-viewer.md
  source_hash: 7558488e7f14fbbdef61fb5762d67dab0e1ce1d787ecc52a394b587333c6824f
  translated_at: '2026-12-29T06:25:14+00:00'
  engine: anthropic
  token_count: 2009
---

# 55 · Writing a Build Task Viewer with Our Own Framework

One command that's probably high on our list of most-typed commands lately is `cmake --build build`. Suppose one day the project grows and you shrink the build window to fit next to your editor, leaving just this much width. What would you still want to see?

I sketched these few lines on paper. The percentages are made-up sample data. For now we won't try to guess how much longer the compiler will be busy.

```text
  编译    100%
> 链接     60%
  测试      0%
```

I'd like to browse the tasks with the up and down arrows. With a wider window we could draw progress bars on the right or save that space for details of the selected task. But if I've just selected `链接` (Link) and I drag the window narrower and back again, I want it to stay on Link.

This time I'd like you to write a `Viewer` yourself. I've written the data and a little program that exercises it. There's no ready-made `Viewer` in the repository. Here's the fun part. After all those files we've written, we finally get to see how easy the framework is to use away from those original applications.

## Add a little program to the project that can run on its own

We'll work in `~/my-tui` and keep [the configurator's entry point](./54-reuse.md). We'll give the task viewer its own name later. Create `tasks.hpp` and put the following in it. The first half is just a table of tasks. In the second half, `check_viewer` records a user interaction.

```cpp
#pragma once
#include "app/run.hpp"
#include <array>

struct Task {
    std::string_view label;
    int percent;
};

inline constexpr std::array<Task, 3> tasks{{{"编译", 100}, {"链接", 60}, {"测试", 0}}};

template <class Viewer>
int check_viewer(Viewer& view) {
    tui::Size normal{68, 24};
    if (!view.frame(normal).plain().contains("> 编译")) return 1;
    if (!view.update({tui::Event::key, "\x1b[B"}, normal)) return 2;
    if (!view.frame(normal).plain().contains("> 链接")) return 3;
    tui::Size small{30, 8};
    view.update({tui::Event::resize}, small);
    auto text = view.frame(small).plain();
    if (!text.contains("> 链接") || !text.contains("60%")) return 4;
    if (view.update({tui::Event::key, "Q"}, small)) return 5;
    return 0;
}
```

You might wonder how we're already writing `view.frame` when we haven't even decided what `Viewer` looks like. We're using a function template here. Only when you pass in your own object does the compiler need to generate the corresponding checks for that type. <RefLink :id="1" preview="A function template is implicitly instantiated in a context that requires a definition." /> We don't have that object yet, so let's just have the program print the data we're going to display. Create `tasks_test.cpp` next to the header.

```cpp
#include "tasks.hpp"

#if __has_include("viewer.hpp")
#    include "viewer.hpp"
int main() {
    Viewer view;
    return check_viewer(view);
}
#else
int main() {
    for (auto task : tasks) std::cout << task.label << ' ' << task.percent << "%\n";
    std::cout << "仅展示模拟数据，请实现 viewer.hpp 再验收。\n";
    return 77;
}
#endif
```

`__has_include` is a preprocessing feature available since C++17. In our C++23 project we use it to check whether `viewer.hpp` can be found at compile time. If there's no such header, the lower `main`, the one that prints the data, is compiled in. If you create an empty file, the preprocessor will find it all right, but nobody will know what to make of `Viewer view` in the top half. So for now, leave the file missing. <RefLink :id="2" preview="__has_include uses the header search rules to check whether the specified file can be found. It doesn't check whether the file contains Viewer." />

Add these two lines to the end of `CMakeLists.txt`:

```cmake
add_executable(tasks_test tasks_test.cpp)
target_link_libraries(tasks_test PRIVATE base)
```

```bash
cmake -S . -B build
cmake --build build --target tasks_test
./build/tasks_test
```

![Without viewer.hpp the program lists Compile 100%, Link 60%, and Test 0%, then echo shows exit status 77](../images/terminal/tasks.png)

Check immediately with `echo $?` and you'll see an exit status of 77. That's a number we chose ourselves in the lower `main`. The repository's reference project also registers it with CTest using `SKIP_RETURN_CODE`, so if you run the reference project directly you'll see `graduation.viewer` marked as skipped. It didn't run your interface, so naturally it can't tell you whether the interface works. <RefLink :id="3" preview="CTest lets you specify a return code that marks a test as skipped." />

## Which data changes when we press the down arrow

Look at the sketch at the start. The `>` is on the second line. If we press Down again, which task's progress needs to change along with it?

None of them. The compiler doesn't even need to know you're watching it. I'd leave `tasks` available to everyone who wants to see build progress and keep the currently selected row number in `Viewer`. Suppose we open two windows side by side later, one looking at compilation and one at linking. We're reading the same progress data, but each window can manage its own selection. That's one part of what GUIs call **view state** that belongs to the individual window.

Now you can write `viewer.hpp`. Include `tasks.hpp` at the top and define a `struct Viewer` we can instantiate simply by writing `Viewer view`. You don't need to inherit from any of the four original applications or take charge of the terminal yourself. Let's go back to the [event loop](../04-events/22-loop.md) and work backward from where it calls your code.

`view.frame(size)` needs to return a `tui::Canvas`. Start by drawing three rows of tasks in 68 columns and 24 rows, with `编译` (Compile) selected initially. We'll write it as `> 编译`, with a space after the greater-than sign. You can put the percentage together with `std::format("{}%", task.percent)`. I'd set aside four columns for the reading based on 100% and align 60% and 0% to the right. That way the percent sign won't get pushed right when a task's progress goes from 9 to 10.

When `view.update(event, size)` receives `"\x1b[B"`, move the selection down. For `"\x1b[A"`, move it up. Press Down again at the last row and would you rather stay there or wrap around? Either is fine. You can't just reuse [our earlier select](./52-portable.md), though. The 4 in it was the number of channels. Today's task table has only three rows. Return `true` after handling ordinary keys and `false` on `Q` to tell the event loop it can exit. When the window changes size, the main loop sends in the new dimensions and redraws afterward. It doesn't check the return value of `update` on that call.

There's another function `check_viewer` never asks about, `view.interval()`. None of the three progress values changes on its own yet, so just return `std::chrono::milliseconds{0}` and wait for new input before drawing again. If you forget to write it, you may have no trouble compiling the test on its own. Once you start the interactive interface with `tui::run`, though, the main loop will come asking for it.

As soon as I had the wide window drawing, I'd switch the canvas to 30 columns and 8 rows and try again. Feel free to drop the progress bars and keep the task names and percentages. Please don't reset the selection to the first row in `frame` whenever the window gets narrow. Otherwise one drag of the window will lose us the Link task we went to all that trouble to select.

## Connect the interface you wrote

After you add `viewer.hpp` for the first time, we need to make `tasks_test.cpp` compile again. It didn't include this file at all before, so an incremental build may still be using the program that just prints three lines. Run this in the project you've been building along with us:

```bash
cmake --build build --target tasks_test --clean-first
./build/tasks_test
echo $?
```

`--clean-first` cleans the build products first. We'll rebuild the other targets a little later. For subsequent edits to a header that's already included, a normal build is fine. `check_viewer` prints no explanation, so use the exit status to see where it stopped:

| Exit status | Where the program stopped |
| --- | --- |
| 1 | The initial picture didn't contain `> 编译`. Check the selection marker and the space in the middle. |
| 2 | As soon as we pressed `↓`, `update` requested an exit. |
| 3 | We pressed `↓`, but `> 链接` didn't appear on screen. |
| 4 | After shrinking to 30 columns and 8 rows, we couldn't find `> 链接`, `60%`, or both. |
| 5 | After we pressed `Q`, the program still wanted to keep running. |
| 0 | The whole sequence finished. Now you can try it in a terminal. |

To verify those checks, I gave the test a temporary `viewer.hpp` in `/tmp`. It returned 0 with normal selection changes and 3 when I deliberately ignored the down arrow. You can also try an experiment where you draw the percentages. Show the readings only when the width is at least 40 columns. Recompile and run, and by the checks above you should get 4. Put the readings back in the narrow window afterward.

::: warning The check can pass even with `60%` on the wrong row
`check_viewer` looks for `> 链接` and `60%` separately in the entire picture. If you draw the percentage next to `测试` (Test), both strings could still be present. You can split `text` into lines at the newline characters and look for `60%` on the line containing `> 链接`. If your narrow layout puts the reading in a footer of its own, check the footer instead. Switch tasks once and see whether the reading changes with it.
:::

Now create `viewer_main.cpp` so the task viewer and configurator can run independently in the same project.

```cpp
#include "viewer.hpp"

int main(int argc, char** argv) {
    Viewer view;
    return tui::run(view, argc, argv);
}
```

Append this to `CMakeLists.txt` as well:

```cmake
add_executable(viewer viewer_main.cpp)
target_link_libraries(viewer PRIVATE base)
```

```bash
cmake -S . -B build
cmake --build build --parallel 2
./build/viewer --plain 30 8
./build/viewer
```

The first run command draws just the startup frame, so you should still see Compile selected. Once the second command opens the interface, press `↓` to select Link and narrow the window to 30 columns and 8 rows. Can you still read its progress? Press `↑` to see whether 100% is back, then `Q` to exit.

Now you can even use a test we wrote earlier to check this new program. Have you added a single line about build tasks to that test so far?

```bash
./build/tty_test ./build/viewer
```

The accompanying [tasks.hpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/tasks.hpp) and [tasks_test.cpp](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/tasks_test.cpp) cover how this program selects tasks. That earlier [tty_test](./51-restore.md) doesn't even care how many rows it draws. All it cares about is whether the program gives you your terminal back on exit. `terminal.restore` in our original six CTest tests still gets `tui`, so this time you'll have to pass it the path to `viewer` yourself.

I'd like to give this program one more switch, “Hide completed tasks.” Take another look at the sketch at the start. You've selected Link and now the Compile row disappears. Which task does the row number we just stored in `Viewer` point to now? [Let's take this table to some other UI frameworks and ask](./56-beyond-terminal.md).

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="cppreference" title="Function template · Implicit instantiation" url="https://en.cppreference.com/w/cpp/language/function_template.html#Implicit_instantiation" />
  <ReferenceItem :id="2" author="cppreference" title="Source file inclusion · __has_include (C++17)" url="https://en.cppreference.com/w/cpp/preprocessor/include.html" />
  <ReferenceItem :id="3" author="Kitware" title="CTest · SKIP_RETURN_CODE" url="https://cmake.org/cmake/help/latest/prop_test/SKIP_RETURN_CODE.html" />
</ReferenceCard>
