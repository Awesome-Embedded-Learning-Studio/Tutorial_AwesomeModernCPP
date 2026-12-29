---
title: "56 · How Close Is Our Framework to Everyday Use"
chapter: 9
order: 56
description: "Add a switch to hide completed tasks in the viewer. A selection on the wrong row, a Cancel button held down, and a changing percentage show us what Qt, Dear ImGui, and LVGL each have to offer."
tags: [host, cpp-modern, intermediate, 实战]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["55 · Writing a Build Task Viewer with Our Own Framework"]
related: ["31 · Press Add one, Release over Reset", "15 · Do We Need to Send the Same Picture Twice"]
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/09-integration/56-beyond-terminal.md
  source_hash: 99b6631a7ffe0f2e2ebeb432e50436ca29b1a6b73744fa95c65a6cc02c22ab0e
  translated_at: '2026-12-29T06:25:14+00:00'
  engine: anthropic
  token_count: 2593
---

# 56 · How Close Is Our Framework to Everyday Use

If you asked whether I'd use [the viewer we just wrote](./55-task-viewer.md) tomorrow to watch build progress in my own Linux terminal, I'd give it a try. Replace the simulated data with progress reports from the build program and let me browse the unfinished tasks, and this little window would suit me quite well.

But add a Cancel button to the end of each row and have it actually stop a running task, and I'd have to ask you to hold on a moment.

Let's add a few strokes to last time's sketch. Suppose we can now hide completed tasks. On the left is the list before we flip the switch and on the right is the list afterward. We number rows from 0, and for now the selection still remembers the original row number, 1.

```text
0   Compile   100%                 0   Link    60%   [Cancel]
1 > Link       60%   [Cancel]      1 > Test     0%   [Cancel]
2   Test        0%   [Cancel]
```

You were about to stop linking. How did testing end up selected?

Don't rush to subtract one from the row number. Turn the switch back off and add sorting by progress later. Are we going to invent a fresh set of additions and subtractions for the selection every time we add a way to arrange the list?

## Which table's row 1 are we talking about

Open `tasks.hpp` from the previous article. Of the three tasks, Compile, Link, and Test, would you delete the Compile record when you turn on the switch? I'd hate to lose it. I'll want to see it again when I turn the switch back off.

Since we're leaving the original table alone, all we need to write down is where the currently visible tasks sit in that table. With the switch off, write `0, 1, 2` on paper. Turn it on, cross out the initial 0, and you're left with `1, 2`. Point to row 0 in the sketch on the right, look up the number at index 0 in this little table, and you get 1. That's the index we need to find Link in the original table.

What happens when we press `↓`? Move between the two visible rows, select row 1, and go back to the original table for index 2. In the other direction, if you remember that the previous selection was 1 in the original table, after rearranging the list you look in `1, 2` to see where 1 is now. We need both lookups, and they go in exactly opposite directions.

Qt 6 has a class with a rather long name, `QSortFilterProxyModel`. We call the object holding the original data the **source model**. The object that sorts and filters it to give the view a different arrangement is a **proxy model**. In Qt, use `mapToSource` to get from a displayed row back to the data in the source model, and `mapFromSource` to find where a source item is currently displayed. Those few numbers you wrote on paper are already enough to explain why we need both directions. <RefLink :id="1" preview="Qt's sort/filter proxy maps indexes between the source model and the view without reordering the original data to match the display order." />

There's a proviso, though. The original table itself has to stay put. Suppose the build program adds a Generate headers task right before Compile. Even hanging on to index 1 in the original table won't get you back to Link anymore.

Qt has a kind of index you can keep for later, `QPersistentModelIndex`. For example, if the source model moves a group of rows and reports the move to the framework with `beginMoveRows` and `endMoveRows` as required by `QAbstractItemModel`, the framework has a chance to update persistent indexes along with it. If you quietly swap two rows in your own data storage, Qt can't guess what you've done. You still need to check `isValid()` before using the index. The corresponding record may have been deleted. <RefLink :id="2" preview="You can save a QPersistentModelIndex for later access. Qt recommends checking its validity before use." /><RefLink :id="3" preview="QAbstractItemModel::beginMoveRows describes how to maintain persistent indexes when moving rows." />

For a switch on our three fixed tasks, a table of indexes is enough. When we connect real build records, I'd ask the build program for an ID that stays the same from the moment a task is created until it finishes. Two builds can each have a task called Link. If the IDs start over for every build, we'll need to include which build it was, too. Open yesterday's records again the next day and a Qt model index can't answer that question for you, either.

## It was right here when I pressed it

Set the keyboard aside. Press and hold the mouse button over Cancel on the Link row in the picture on the left. Keep your hand still. Suppose the program automatically hides completed tasks just then, the screen changes to the picture on the right, and you release the button.

Didn't we solve this when we [implemented pointer capture for buttons](../06-widgets/31-capture.md)? `Press` keeps `owner_` so subsequent motion and release events go to the original button. But suppose I take a shortcut and create just one button per screen position, changing its callback whenever I change the row. The button you're holding is still right where it was, only its job has changed to canceling Test. Check `contains` all you like. The mouse really is still inside the box.

So there's another question here: **which task does this button act on**?

In [our discussion of immediate and retained mode](../06-widgets/29-widget-state.md), you saw how to describe an interface frame by frame. Take Dear ImGui. If we write `ImGui::Button("取消")` twice in succession in the same scope of the same window, the two identical Cancel labels alone give the library no way to tell which button you're holding down. Dear ImGui calculates an ID from a widget's path and label and uses it to track the widget you're interacting with. When drawing each row you can add a level to the ID stack with `PushID` and pop it off with `PopID` when you're done with the row. <RefLink :id="4" preview="Dear ImGui's FAQ explains the ID stack using identically labeled buttons and loops. It also discusses the difference between keeping state by index and by object identity." />

Here's the interesting part. Pass the row number to `PushID` and the two Cancel buttons are already distinguishable within a single frame. But once the tasks change places, the ID for row 1 still belongs to row 1 in the next frame. I'd put the stable ID we just got from the build program in there so the ID follows the task. As for whether we can still cancel that task, we have to go back to the build program and ask whether it's already finished.

Back in our own CppTUI, I'd take a cautious approach. Record the task ID on press. If filtering or reordering moves the button, invalidate that press. On release, check again that the task still exists and can be canceled. Clicking one more time is hardly a chore. Stopping somebody else's build is rather more serious.

::: warning Cancel pointer capture before removing the button
Our [Press::cancel](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/ui/press.hpp) still needs to use `owner_` to reset `pressed` on the original button. If you're going to destroy the old button and rebuild the whole row, call `cancel()` while it's still alive. If you only remember to cancel after the button has been destroyed, you can no longer use that pointer to access the original object's members. <RefLink :id="5" preview="In C++23, after an object's lifetime ends, you can no longer access its non-static data members through the old pointer." />
:::

You can add something more useful than the final frame to [the replay program](./53-replay.md). Have Cancel just log task IDs in an initially empty list instead of stopping processes for now. Press and hold on Link, hide Compile, and release in the same spot. The list should still be empty. Now click properly at the new position. The list should contain only the ID for Link. Even if the percentages on screen don't budge after either interaction, you know who got the command.

## When 60% becomes 61%, how much did we redraw

You might say, “One 0 changed to a 1. Of course we only drew one cell.” I have a follow-up question. By “draw,” do you mean what `Viewer::frame` writes to the canvas or the string of bytes `Renderer::draw` finally hands to the terminal?

Let's reduce the task table to a single reading for now so the progress bar doesn't move along with it. Create `percent.cpp` in `~/my-tui`. We're still using our own `base/paint.hpp`.

```cpp
#include "base/paint.hpp"
#include <iostream>

int main() {
    tui::Renderer renderer;
    tui::Canvas frame(30, 8);
    frame.put(2, 1, "60%");
    renderer.draw(frame);
    frame.put(2, 1, "61%");
    auto changed = renderer.draw(frame);
    auto same = renderer.draw(frame);
    std::cout << changed.size() << ' ' << same.size() << '\n';
    return changed == "\x1b[2;4H\x1b[0m1\x1b[0m" && same.empty() ? 0 : 1;
}
```

This time we'll compile just this file and leave the viewer's build configuration alone. Run this in `~/my-tui`:

```bash
c++ -std=c++23 percent.cpp -o build/percent
./build/percent
echo $?
```

With GCC 16.2.1 and C++23, I got `15 0` on the first line, and the following `echo $?` printed 0 as well.

![Changing the percentage from 60 to 61 generates 15 bytes, repeating the picture generates 0 bytes, and the independent check also exits with status 0](../images/terminal/percent.png)

The first call to `draw` lets the renderer remember the original picture. I didn't even write out the string it returned. The next two numbers are the lengths of the strings we get by changing one digit and then drawing the same picture again, respectively. Count along the `return` line. Positioning at row 2, column 4 takes 6 bytes, setting the style and resetting it at the end take 4 bytes each, and there's a `1` in the middle. That adds up to exactly 15. The final `echo $?` separately checks whether the contents of both strings matched what we expected.

But open [Renderer::draw](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/code/volumn_codes/vol8-labs/cpptui/ch09-integration/base/paint.hpp) and you'll see that even when the second number was 0, those two nested loops still visited 30 × 8 positions. Back in the actual [event loop](../04-events/22-loop.md), when it's time to redraw, we first have to ask `view.frame(size)` for an entire canvas as well. Our [differential rendering](../03-canvas/15-delta.md) saves bytes on output. Whether we need to draw the unchanged parts onto the canvas from scratch is a separate thing we can change.

Let's switch devices. Suppose you want to put build progress on a little LCD on your desk, drive it with a microcontroller, and draw with LVGL 9.2.2. What if memory won't hold two full-screen pictures?

LVGL's `LV_DISPLAY_RENDER_MODE_PARTIAL` allows a draw buffer smaller than the entire screen. When the contents of a region are out of date and need redrawing, the framework can divide the area to refresh into chunks that fit. The `flush_cb` you write for your display receives the coordinates and pixel data for each such area. If you use DMA to have the hardware transfer the data to the screen, with the default completion notification mechanism you must wait until the driver is done using the buffer before calling `lv_display_flush_ready` to tell LVGL it can reuse it. Notify it as soon as you start the transfer and the next chunk may overwrite pixels you haven't finished sending. <RefLink :id="6" preview="The LVGL 9.2.2 display interface describes partial rendering, flushing in chunks, and when the draw buffer can be reused." />

For the same change from `0` to `1`, LVGL might redraw the entire label area, and we might scan the whole canvas to find one cell. I wouldn't add a full partial-redraw system to the terminal version just because I saw those 15 bytes. If the table ever starts lagging when I scroll, I'll measure separately how long it takes to build the canvas, compare cells, and write to the terminal. If we're spending all our time waiting for the terminal to accept data, tinkering with the layout code probably won't help much.

## What I'd change first

Back to our opening question. I'd happily use this framework to write a read-only viewer for myself. To hook it up to the builds we run every day, I'd first give the tasks identities and then give build progress a way in. Look at `app/loop.hpp`. Right now `poll` waits only on standard input. Even if the build program is working flat out next door, we don't have a single event specifically to tell `Viewer` that linking has gone from 60% to 61%.

If the build program can report progress through a pipe, I'd have the loop wait on both the keyboard and that pipe. Once we've read a complete progress message, update the data by task ID and ask the viewer to redraw. As for `frame`, let it stick to reading the table it has in front of it. If we put the wait for the next progress report inside `frame` and the linker falls silent for a while, even pressing `Q` will leave you waiting along with it.

For a desktop tool with several sortable, filterable tables, I'd start with Qt's models and views. If the program already has a frame-by-frame drawing loop and I want to attach an interactive debug window alongside it, I'd try Dear ImGui. On a board where we have to manage LCD refreshes and buffers ourselves, I'd first see whether we could get LVGL's display driver working. And when I'm connected to a remote Linux computer typing build commands, I'd rather browse these few lines of progress in the terminal window I'm already using.

Remember [the very first line we printed in an empty directory](../01-terminal/02-first-line.md)? `通道  3/4` (Channels 3/4). Change it to `任务  1/3` (Tasks 1/3) and now it's your turn to ask me a question. Does the 1 mean one task is complete or that I've selected the first one?

All right, let's spare it two more cells. Write `已完成  1/3` (Completed 1/3) and leave it to the `>` to tell you what's selected.

<ReferenceCard title="References">
  <ReferenceItem :id="1" author="The Qt Company" title="Qt 6 · QSortFilterProxyModel" url="https://doc.qt.io/qt-6/qsortfilterproxymodel.html" />
  <ReferenceItem :id="2" author="The Qt Company" title="Qt 6 · QPersistentModelIndex" url="https://doc.qt.io/qt-6/qpersistentmodelindex.html" />
  <ReferenceItem :id="3" author="The Qt Company" title="Qt 6 · QAbstractItemModel::beginMoveRows" url="https://doc.qt.io/qt-6/qabstractitemmodel.html#beginMoveRows" />
  <ReferenceItem :id="4" author="Omar Cornut and the Dear ImGui contributors" title="Dear ImGui v1.91.9b · FAQ, About the ID Stack system" url="https://github.com/ocornut/imgui/blob/v1.91.9b/docs/FAQ.md#q-about-the-id-stack-system" />
  <ReferenceItem :id="5" author="cppreference" title="Lifetime · Access outside of lifetime" url="https://en.cppreference.com/w/cpp/language/lifetime.html#Access_outside_of_lifetime" />
  <ReferenceItem :id="6" author="LVGL" title="LVGL v9.2.2 · Display interface" url="https://github.com/lvgl/lvgl/blob/v9.2.2/docs/porting/display.rst" />
</ReferenceCard>
