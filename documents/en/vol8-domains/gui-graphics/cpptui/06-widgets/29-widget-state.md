---
title: "29 · If We Redraw Every Frame, Why Keep the Button Around"
description: "We'll try two ways of writing TinyScope's four switches to see who remembers the check marks, how we recognize the same button again, and what any of this has to do with redrawing the whole screen."
chapter: 6
order: 29
tags: [host, cpp-modern, intermediate, 回调机制]
difficulty: intermediate
platform: host
cpp_standard: [23]
prerequisites: ["24 · Why the Channel Stays Off When the Highlight Moves Away"]
related: ["30 · Who Owns the Buttons and Who Owns the Count"]
translation:
  source: documents/vol8-domains/gui-graphics/cpptui/06-widgets/29-widget-state.md
  source_hash: f63a9fc6f596b4f4176b98e157fd01618d1586960484094045a91a0717e7df28
  translated_at: '2026-12-29T06:05:22+00:00'
  engine: anthropic
  token_count: 1355
---

# 29 · If We Redraw Every Frame, Why Keep the Button Around

The TinyScope we just finished has four switches you can click. I'd like to rename one of them. Could you find the MOSI switch for me so we can call `setText` on it?

If you've searched the whole project and can't find that function, you're right on track. Forget the function. I didn't even write you a `CheckBox`.

So what on earth were we clicking the other day? Look at the screenshot below. An `x` is missing on the left, a waveform is gone on the right, and even the number at the very top has changed. If you handed me a pen and asked me to circle that switch in the screenshot, how big a circle should I draw?

![With MOSI off, the box on the left is empty, the right side says the channel is off, and the title now shows 3/4 channels](../images/terminal/scope-off.png)

Go back to [Why Is the Channel Still Off After the Highlight Moves Away](../05-scope/24-channels.md) and look at the loop in `Scope::frame`. Whether we draw an `x` for channel `i` depends on `enabled[i]`. The text that follows comes from `names[i]`. On a mouse press, we work out which channel you clicked from the coordinates and change `enabled` directly. To rename MOSI, just find that table of names.

That leaves me in a bit of a bind. I'm about to spend quite a few pages writing a `Button` for a counter that's a good deal simpler than a logic analyzer, complete with a container just for its buttons. If you're wondering how we got along so well without any of that before, I owe you an explanation.

## Suppose we need another switch just like it

Let's add a menu to the logic analyzer and put a second set of channel switches in it. If you turn off MOSI on the left and then open the menu, MOSI should be unchecked there too.

Here's one approach I could write in no time. Make two checkboxes, one on each side, and let each remember whether it's checked. When the one on the left changes, have it notify the one on the right to change too. If you use the space bar, there's a keyboard path to handle as well. Oh, and reading a configuration file can change the setting too. Just thinking about having to track down two checkboxes every time we read the configuration puts me off writing it.

How about letting the channel keep its own `enabled` flag and having the UI ask it what to display? Let's try out two imaginary interfaces. Don't add any code to the project yet.

```text
When creating the panel:
    leftSwitch = panel.addSwitch("MOSI")
    leftSwitch.onToggle(changeChannel)

When the channel changes:
    leftSwitch.showChecked(channel.enabled)
    If the menu already exists, update its switch too
```

We create the switch once. From then on the application can find it to change the text, temporarily disable clicks, or ask it to take the next keystroke. Only when we close the panel do we dispose of the whole group of widgets. That's a common way to use a **retained-mode** UI. In Qt Widgets, for example, parent and child widgets can form a long-lived tree of objects. You can also use data binding with widgets like these and let the library keep them in sync rather than writing assignments all over the place. <RefLink :id="1" preview="In Qt's object tree, a parent manages the lifetimes of its children." />

What would the other interface look like?

```text
When describing this frame:
    If switch("panel/MOSI", channel.enabled) reports a click, change the channel
    If the menu is visible:
        If switch("menu/MOSI", channel.enabled) reports a click, change the channel
```

Right where you write the menu, you can see what it displays and what a click does. If the menu isn't open, we can even skip the second call this time around. The application doesn't need a member variable to hold on to the menu widget either. This interface is closer to an **immediate-mode** GUI, often abbreviated to IMGUI. Dear ImGui is one particular library. Its maintainer even wrote an article warning readers how easy it is to misunderstand the name. <RefLink :id="2" preview="IMGUI refers to the API: literally the interface between the application and the UI system." />

I do have a bone to pick with those few lines of pseudocode, though. Suppose we've finished drawing the panel by the time we get to the click on the menu switch. The menu turns the channel off. Will the panel we just drew change all by itself?

Of course not. We have to request another redraw, or finish processing input first and then let both places read the same result. In TinyScope, we've already put the code that toggles the switches in `update`. By the time we get to `frame`, the count in the title and the individual waveforms all see the same updated data. I'm rather fond of that arrangement. As for which camp TinyScope belongs to, we haven't even factored out a general-purpose switch interface yet. There's no hurry to pin a label on it.

## Hold the mouse button down a moment

Let's deliberately stretch a click over two frames. In the first, you press the mouse button over MOSI on the left and the program draws the switch highlighted. In the second, the menu opens and the pointer rests on the switch in the menu, also called MOSI.

If the name “MOSI” is all the library has to go on, how can it tell which one you pressed? That's why I included “panel/” and “menu/” in the pseudocode. Both switches read the same channel, but you can only be pressing one of them. Even if the application doesn't keep widget objects around, the UI library can still remember a stable ID and use it to recognize the same widget in the next frame. Thinking of using row numbers? Try inserting a row at the very top and see if the number you saved still points to the right one.

There's another easy mix-up here. Look at the [previous frame we saved for the renderer](../03-canvas/15-delta.md). Does any cell in it remember which widget we just pressed? No. Swap in the renderer that sends the entire screen every time and the program still has to remember that. Conversely, even if a button lives from startup to shutdown, we're free to draw it afresh every time and let the renderer decide which cells are worth sending.

## So I'm keeping the counter's buttons around

TinyScope has just four switches, all the same shape. A table lookup by channel number seems plenty to me. In the counter, though, clicking the first button should add one and clicking the second should reset the count. Later we'll add a button in the middle. You'll be able to Tab to it, activate it with Enter, and change your mind after pressing it by dragging the pointer off it.

I'd rather the code that dispatches mouse events didn't have to know what “Add one” means. Let's give each button a position and an action of its own. Click it with the mouse and we look up that action. Select it with the keyboard and press Enter and we look up the very same action. If we rearrange the buttons later, each action goes along with its button.

But suppose the container holding the buttons has already been destroyed and we still have a button's address when you release the mouse. What happens then? Let's work out how long each object needs to live, starting with [Who Owns the Buttons and Who Owns the Count](./30-ownership.md).

<ReferenceCard title="Two ways to write a UI">
  <ReferenceItem :id="1" author="Qt Project" title="Object Trees &amp; Ownership" url="https://doc.qt.io/qt-6.8/objecttrees.html" />
  <ReferenceItem :id="2" author="Omar Cornut et al." title="About the IMGUI paradigm" chapter="Half of a definition" url="https://github.com/ocornut/imgui/wiki/About-the-IMGUI-paradigm" />
</ReferenceCard>
