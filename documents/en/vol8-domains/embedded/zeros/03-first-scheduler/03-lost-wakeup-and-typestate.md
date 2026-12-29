---
title: "When a Task Sleeps Forever: Lost Wakeups, park_for, and a Builder Chain That Rejects Misuse at Compile Time"
description: "We reproduce the lost wakeup in the previous article's task_sleep by letting the timer expire after we arm it but before the task blocks. With park_for, both steps share a critical section. A typestate builder chain rejects skipped steps at compile time, friend declarations restrict writes to the TCB, and placement new becomes the only way to construct it. Once we fix a typo in an include path in the rewritten scheduler tests, all seven host test targets pass."
chapter: 3
order: 3
tags:
  - stm32f1
  - advanced
  - 嵌入式
  - 寄存器
  - cpp-modern
difficulty: advanced
platform: stm32f1
cpp_standard: [23]
reading_time_minutes: 24
prerequisites:
  - "The Most Urgent Task Runs First: Ready Bitmaps, Three Task States, and Task Selection"
  - "Fabricating a Birth Certificate at the Stack Top: PendSV, SVC, and the First Context Switch"
related:
  - "Who Owns the CPU: From Ready Bitmaps to Interrupt Wakeups"
current_status:
  title: The Lost-Wakeup Bug Is Behind Bars
  detail: The ZerOS chapter is being polished
  variant: polishing
  icon: 💤
translation:
  source: documents/vol8-domains/embedded/zeros/03-first-scheduler/03-lost-wakeup-and-typestate.md
  source_hash: 0c3b020a2dc02d1f84c9c3b2ec5fff4aad1c456f43a6d5805227a11e87a25c35
  translated_at: '2026-12-29T06:41:29+00:00'
  engine: anthropic
  token_count: 6617
---
# When a Task Sleeps Forever: Lost Wakeups, park_for, and a Builder Chain That Rejects Misuse at Compile Time

At the end of the previous article we saw what could go wrong with the example’s hand-written `task_sleep`. It sets the callback, arms the timer, and blocks the task in three separate steps, with no lock spanning them. If the timer expires after we arm it but before we block, the task falls asleep and nobody wakes it up. We hinted at this even earlier, in the article on task selection. Remember how `ready` only accepts tasks in the Blocked state? One of the wakeups it ignores is the one we actually need. We promised to reproduce that race and fix it. Today we'll do both and use the type system to rule out mistakes in how we use the API.

We'll tackle this in two parts. First we'll make the types express more of the rules: all the fields become private, and there's only one way to construct a task. Then we'll fix the bugs. `park_for` puts arming the timer and blocking the task in the same critical section, the first switch through SVC gets a `movs r0, #0`, and the host test stub gets the two empty functions we added by hand in the earlier article. We'll see each change in the code.

## Where the Race Arises: The Three Separate Steps in task_sleep

Let's go back to `task_sleep` in the previous article's `example/main.cpp`:

```cpp
void task_sleep(std::uint32_t ms) {
    auto cur = system_sched.current_task();
    cur->action.OnTime = wake;
    system_time.call_after_span(&cur->action, ms);
    system_sched.block(cur);
}
```

Here's a quick reminder of what each step does. Setting the callback attaches the wakeup action to the `TimeWaiter` embedded in the TCB. `call_after_span` registers the waiter with the time kernel and arms the hardware timer. Finally, `block` marks the task as Blocked and requests a switch. The trouble is that these are independent calls with no critical section spanning them. Once the timer is armed, nothing stops it from firing.

Let's walk through the worst possible timing. We've just armed the timer, but before we can call `block`, SysTick fires. `on_elapsed` finds the expired waiter and runs the `wake` callback, which calls `ready` to put the task back on the ready queue. Remember the check at the start of `ready` from the article on task selection:

```cpp
    void ready(base::BorrowedPtr<TCB> t) {
        irq::CriticalGuard guard{driver_};
        if (!t || t->state_ != TaskState::Blocked) {
            return;
        }
        push_back(t.get());
        ...
```

The task is still on the CPU, so its state is Running, not Blocked. `ready` returns immediately, silently dropping the wakeup. When the interrupt returns, `task_sleep` resumes at step three. `block` marks the task as Blocked, and it goes to sleep. The timer queue has already popped the expired entry, so nobody will call `ready` again. The task sleeps forever. Notice how the lost wakeup depends on `ready` being careful: it has to reject tasks that aren't asleep, or repeated wakeups would corrupt the queue. The bug is the gap between arming the timer and blocking the task.

## Reproducing the Race: Make the Timer Expire in the Gap

On the board, hardware timing determines the size of that window, and whether we hit it is a matter of luck. On the host we can make the race deterministic. We put the call to `on_elapsed` between arming the timer and blocking the task, effectively choosing exactly when SysTick interrupts us.

Starting with the previous article's code, let's write a standalone reproducer, `lost_wakeup_repro.cpp`. It follows the same three steps as the example, with just one extra line in the gap: `tk.on_elapsed(5)`. A quick guide to the names: `tk` is an instance of the time kernel `Kernel`, `sched` is the scheduler wrapped around a test port, and `kWake` corresponds to the example's `wake` callback:

```cpp
    sched.add(&tcb);
    assert(sched.pick_next().get() == &tcb);

    // the hand-rolled task_sleep of the 0bf9461 example, three separate steps
    auto* cur = sched.current_task().get();
    cur->action.OnTime = kWake;          // step 1: set the reaction
    tk.call_after_span(&cur->action, 5); // step 2: arm the timer
    // ---- the window: on the board SysTick fires right here ----
    std::printf("-- tick 5 fires inside the window --\n");
    tk.on_elapsed(5);                    // wake runs: task is still Running
    std::printf("task state after the dropped wake: %d (Blocked=%d, Running=%d)\n",
                static_cast<int>(tcb.state_), static_cast<int>(TaskState::Blocked),
                static_cast<int>(TaskState::Running));
    // ---- end of window ----
    sched.block(cur);                    // step 3: block, now it sleeps

    // wait far past the deadline: nobody will ever call ready again
    for (int i = 0; i < 1000; ++i) tk.on_elapsed(1);
```

The `wake` callback is still the same skeleton as in the example. It uses `offsetof` to backtrack from the waiter to the TCB and calls `ready`. We discussed its trick in the previous article, so we won't repeat it here. After the task falls asleep, I let it idle for a thousand ticks, a number far exceeding the five-tick deadline. I want to see if anyone calls it. The compilation and running commands are two lines, and I compiled it directly with my local GCC 16.2.1:

```shell
g++ -std=c++23 -Iinclude lost_wakeup_repro.cpp -o /tmp/lost_wakeup_repro
/tmp/lost_wakeup_repro
```

The actual output is as follows, please read it carefully:

```text
-- tick 5 fires inside the window --
wake fired: ready() called
task state after the dropped wake: 1 (Blocked=2, Running=1)
after 1000 more ticks: state=2 (0=Ready 1=Running 2=Blocked)
LOST WAKEUP REPRODUCED: task sleeps forever
```

Read down the output. The wakeup fired and `ready` ran, but the task's state was 1, or Running, so the state check rejected the wakeup. Once `block` ran, the state became 2, or Blocked. A thousand ticks later it's still there. The task is asleep for good. Run this on your own machine and you can reproduce the hang by making the timer expire in that gap. That's the bug in the previous article's example. Let's fix it.

## park_for: Arm the Timer and Block Under One Lock

We need to close the gap between arming the timer and blocking the task. Let's add `park_for` to the time kernel in `include/ZerOS/kernel/clock/kernel.hpp`:

```cpp
    // Parking: arm AND block inside ONE guard. A wake slipping in between
    // the two steps would find the task un-blocked, drop it, and the task
    // sleeps forever — the order here IS the fix
    template <typename ParkBlock>
    void park_for(base::BorrowedPtr<TimeWaiter> task, Ticks::tick_t span,
                  TimeWaiter::OnTimeAction wake, ParkBlock&& block_now) {
        irq::CriticalGuard guard{lowlevel_driver_};
        enqueue_locked(task, span, wake);
        block_now(); // still under the very same lock
    }
```

The comment describes the whole race, right down to the outcome: `sleeps forever`. `park_for` takes four arguments: the waiter, the time span, the wakeup callback, and a callable, `block_now`, that blocks the task immediately. One `CriticalGuard` covers both steps. `enqueue_locked` arms the timer and `block_now()` blocks the task, `still under the very same lock`, as the comment says. Why does the gap disappear? Look at it from the interrupt's point of view. SysTick can't get into the critical section, so it can't fire between those steps. By the time we release the lock, both are complete. The interrupt sees either a sleeping task with a wakeup registered or a timer that hasn't been armed yet. That's what “the order here IS the fix” means: one lock covers both steps in that order, so the interrupt never sees a half-finished operation.

Let's look at the next function, `enqueue_locked` is a private function extracted from the original `call_after_span`. It sets the callback, writes the deadline, inserts the waiter into the queue, and updates the alarm. The original set of functions is intact, only renamed, and clearly marked that the caller must hold the lock:

```cpp
    // caller must hold the guard; wake is optional (nullptr keeps the born-with reaction)
    void enqueue_locked(base::BorrowedPtr<TimeWaiter> task, Ticks::tick_t span,
                        TimeWaiter::OnTimeAction wake) {
        if (wake != nullptr) {
            task->OnTime = wake;
        }

        // set the deadline
        task->deadline_ = clock_.current() + span;
        queue_.insert(task);
        update_alarm();
    }
```

The scheduler has a member function that ties the whole thing together. Let's look at `include/ZerOS/kernel/sched/scheduler.hpp`:

```cpp
    // Park the task on the clock: arm and block share ONE guard, so a
    // too-early wake always finds us already blocked — the wake then
    // lands, it never gets dropped. Hand-rolling this from call_after_span
    // + block reopens the gap (arm, wake, block, sleep forever).
    template <clock::TimeKeeper Time>
    void sleep_for(base::BorrowedPtr<TCB> t, Time& time, clock::Ticks::tick_t span,
                   clock::TimeWaiter::OnTimeAction wake) {
        time.park_for(&t->action, span, wake, [this, t] { block(t); });
    }
```

The comment `Hand-rolling this ... reopens the gap` warns anyone tempted to call `call_after_span` and `block` separately. The sequence it spells out, `arm, wake, block, sleep forever`, is exactly what we reproduced above. The lambda captures `this` and the task pointer. `park_for` invokes it as soon as it arms the timer, so the task blocks while we still hold the lock. The call chain ends in the arch layer, where a new free function `sleep_for` in `src/arch/arm_cortex_m3/switch.cpp` connects the two singletons:

```cpp
namespace {
void wake_from_sleep(base::BorrowedPtr<clock::TimeWaiter> waiter) {
    system_sched.ready(sched::TCB::owner_of(waiter));
}
} // namespace

void sleep_for(std::uint32_t ms) {
    system_sched.sleep_for(system_sched.current_task(), system_time, ms, wake_from_sleep);
}
```

`wake_from_sleep` is the official version of the `wake` in the example, and `owner_of` has also been upgraded to a static member of the TCB itself. We'll revisit it in the keyhole section. The entire three-step hand-rolled segment in the example is deleted, and the task body only has one line `sleep_for(1000)`.

::: warning
`park_for` closes the gap between arming the timer and blocking the task without changing how wakeups work. The wakeup callback still calls `ready`, and waking a task at the same priority just queues it without requesting a switch. We still calculate the deadline relative to the current time, so the source of jitter hasn't changed. Like FreeRTOS's `vTaskDelay`, we make the combined operation atomic. Here we make no promise to align it to an absolute time.
:::

The repository itself provides a regression test for this fix. We can find a test case in `test/test_sched.cpp` that specifically targets zero-deadline sleep:

```cpp
TEST_CASE("a zero-span sleep still wakes: no gap between arm and block", "[sched][time]") {
    // regression: hand-rolled sleep (arm, then block) loses a wake that
    // fires in between and the task sleeps forever. The compound must
    // not have that gap, not even for span 0.
```

The comment is honest: the hand-rolled version will crash even for a span of 0, and the composite version does not allow any window even for a span of 0. Zero deadline is the most extreme case, the shorter the deadline, the closer the deadline and the blocking are, the more likely the hand-rolled version is to crash, and the composite version is indifferent because there is no gap between the two steps that can be inserted. We will run this test case for it in the verification section.

## Builder Chain: Skipping a Step Won't Compile

With the race fixed, let's tackle a subtler problem: anyone can write to the TCB fields. In the previous example we set `tcb_a.task_priority_`, `tcb_a.name_`, and the other public fields one by one. If we got them out of order or skipped one, the compiler said nothing. We'd find out at runtime. Our solution has three layers. On the outside, we have a typestate builder chain. In the middle, placement new constructs the object. On the inside, `friend` declarations restrict who can write to the fields. Let's start with the builder chain in the new `include/ZerOS/kernel/sched/task.hpp`. Typestate means the type records how far we've got. Each step returns a new type, and only that type can take the next step. Skip one and we don't have the right type to continue, so the code won't compile. Here's what that looks like:

```cpp
#pragma once

// The task factory: the chain IS the contract. Skip a step and the rest
// of the chain simply does not exist — no comment can save you then.
//   named("blink").prio(1).stack(stack).entry(fn, arg).spawn_into(box)

#include "ZerOS/kernel/sched/task_control_block.hpp"
#include "ZerOS/kernel/sched/types.hpp"

#include <concepts>
#include <cstdint>
#include <span>

namespace ZerOS::task {

using sched::TaskPriority_t;

// stages: each struct is what the chain knows so far, nothing more
struct Named {
    const char* name;
};
struct Priorized {
    const char* name;
    TaskPriority_t prio;
};
struct Stacked {
    const char* name;
    TaskPriority_t prio;
    std::span<std::uint32_t> stack;
};
```

The comment `the chain IS the contract` is the declaration of the entire design: the chain itself is the contract, and the comment cannot save the person who skips the step. Let's look at the three-stage structures, which compile the fact that the chain knows what it knows so far into the type's body: Named has only a name, Priorized adds priority, and Stacked adds the stack. Every step the chain moves forward, the type gains a member, and the type becomes our progress bar.

The transfer functions are the real checkpoints. Let's look at the body of `TaskBuilder`:

```cpp
template <typename Stage>
struct TaskBuilder {
    Stage stage;

    explicit TaskBuilder(Stage filled) : stage(filled) {}

    // one road per stage: asking for a step from the wrong spot is a
    // compile error, exactly the point of this whole dance
    TaskBuilder<Priorized> prio(TaskPriority_t value) && requires std::same_as<Stage, Named> {
        return TaskBuilder<Priorized>{Priorized{stage.name, value}};
    }

    TaskBuilder<Stacked> stack(std::span<std::uint32_t> body) && requires std::same_as<Stage, Priorized> {
        return TaskBuilder<Stacked>{Stacked{stage.name, stage.prio, body}};
    }

    // entry carries its argument with it: "an arg without an entry"
    // is not a state the chain can be in
    sched::TCBCreator entry(sched::UserTaskWrapper::UserTask function, void* argument) &&
        requires std::same_as<Stage, Stacked> {
        return sched::TCBCreator{
            .name = stage.name,
            .prio = stage.prio,
            .stack = stage.stack,
            .run = {function, argument},
        };
    }
};

// the road starts here
[[nodiscard]] inline TaskBuilder<Named> named(const char* name) {
    return TaskBuilder<Named>{Named{name}};
}

} // namespace ZerOS::task
```

Each transfer function has two gates. Let's explain the logic of the gates. The `&&` qualifier requires the caller to take a right value, and the chain can only proceed along the path of the return value. Left values stored in intermediate variables cannot call them. Constraints such as `requires std::same_as<Stage, Named>` write the fact that a function is only allowed to start from a certain stage into the compile-time. `prio` only recognizes Named, `stack` only recognizes Priorized, and `entry` only recognizes Stacked. Skipping steps results in a hard compile error, and the comment `an arg without an entry is not a state the chain can be in` explains why `entry` takes the parameter together: the function and the parameter are a pair, and if they are split, the chain is in a state that should not exist.

What the error looks like, I have compiled a real small experiment, `named("a")` after directly pointing to `stack`, skipping `prio`:

```cpp
int main() {
    alignas(8) static std::uint32_t stack[64] = {};
    static ZerOS::sched::TCBStorage storage{};
    // skips prio(): straight from named() to stack()
    auto& t = ZerOS::task::named("a").stack(stack).entry(+[](void*){}, nullptr).spawn_into(storage);
    (void)t;
    return 0;
}
```

The original error message from GCC 16.2.1 is as follows, let's read it together:

```text
/tmp/skip_step.cpp:8:44: error: no matching function for call to 'ZerOS::task::TaskBuilder<ZerOS::task::Named>::stack(uint32_t [64])'
    8 |     auto& t = ZerOS::task::named("a").stack(stack).entry(+[](void*){}, nullptr).spawn_into(storage);
      |               ~~~~~~~~~~~~~~~~~~~~~~~~~~~~~^~~~~~~
  • there is 1 candidate
In file included from /tmp/skip_step.cpp:2:
  • candidate 1: 'ZerOS::task::TaskBuilder<ZerOS::task::Stacked> ZerOS::task::TaskBuilder<Stage>::stack(std::span<unsigned int>) && requires  same_as<Stage, ZerOS::task::Priorized> [with Stage = ZerOS::task::Named]'
      include/ZerOS/kernel/sched/task.hpp:44:26:
```

The error explains the reason itself: the only candidate has the constraint `same_as<Stage, Priorized>`, and the Stage you are currently holding is exactly the shape of the Named type. Skipping steps is no longer a deep runtime bug, it is a first-eye-seeable compile error, which is exactly what "letting bad usage not compile" means.

The legal way is in `example/main.cpp`, let's look at the birth section after the revision:

```cpp
// zero storage, meaning comes only from the factory chain
constinit ZerOS::sched::TCBStorage tcb_a{};
constinit ZerOS::sched::TCBStorage tcb_b{};

    auto& a =
        ZerOS::task::named("a").prio(1).stack(stack_a).entry(task_a, nullptr).spawn_into(tcb_a);
    auto& b =
        ZerOS::task::named("b").prio(1).stack(stack_b).entry(task_b, nullptr).spawn_into(tcb_b);
```

The previous station's method of assigning each field individually is gone, and now each line reads like the resume of the task: what's the name, how urgent, where is the stack, and what to do. `TCBStorage` is a new type, it is the stage of the birth ceremony, let's look at it.

## Birth Ceremony: Placement new and Four Checks

The stage of the birth ceremony `TCBStorage`, its definition and guards are all in `task_control_block.hpp`. Birth must have a place to land, and the old way of declaring a TCB and filling in the fields one by one leaves room for half-finished states: the name is there, but the stack is not yet complete. If the scheduler takes such a half-finished product, an accident is buried. The answer from the repository is to separate the birth location and the birth procedures. The location is a piece of meaningless raw bytes, and the procedures are handled by the factory. The half-finished product does not exist in the design. Let's look together:

```cpp
// Meaning-free RAM: zero it, park it. The only pen that writes meaning
// into it is TCBCreator::spawn_into, so a half-built task is not a thing.
struct TCBStorage {
    alignas(alignof(TCB)) std::byte bytes[sizeof(TCB)];
};
```

`TCBStorage` is a piece of raw bytes. Let's look at the comment, it's very straightforward: `meaning-free RAM`, zeroed out and left as is. The bytes themselves have no meaning, the meaning must be written by a qualified pen, and the pen that writes the meaning is the following `TCBCreator`:

```cpp
// The factory's final word: every field is in, now it may write a TCB.
// The chain fills it, spawn_into spends it.
class TCBCreator {
  public:
    // The one legal pen: fresh zero bits + meaning, hands back the handle
    TCB& spawn_into(TCBStorage& storage) const {
        auto& tcb = *new (storage.bytes) TCB{}; // private birth, but we hold the pen
        tcb.name_ = name;
        tcb.task_priority_ = prio;
        tcb.task_wrapper_ = run;
        tcb.stack_view_ = stack;
        return tcb;
    }

    // filled by the builder chain, nothing to hide in a receipt
    const char* name{};
    TaskPriority_t prio{};
    std::span<std::uint32_t> stack{};
    UserTaskWrapper run{};
};
```

That line in `spawn_into`, `new (storage.bytes) TCB{}` is placement new (the new usage that constructs an object at a given address without allocating memory), its role in this set of code is the birth ceremony: the object is formally constructed, not pieced together by assignment. Why must we do it this way? Because the fields of TCB are about to be fully private, and TCB has embedded members and alignment requirements. We store raw bytes and construct them on site when needed, the alignment is handled by `alignas(alignof(TCB))`, and the birth is handled by the constructor, both legs are complete.

At the end of the file, there is a group of `static_assert`, let's look at them all:

```cpp
static_assert(std::is_trivially_copyable_v<TCB>);
static_assert(std::is_trivially_destructible_v<TCB>);
static_assert(sizeof(TCBStorage) == sizeof(TCB));
static_assert(alignof(TCBStorage) == alignof(TCB));
```

Let's look at what each one is checking. The first two correspond to the reality of PendSV: the assembly for switching takes the TCB in the original bytes, the saving and restoring of the stack pointer never goes through the destructor, so the TCB must be trivially copyable and trivially destructible. If either of these is broken, the premise of the assembly path is also broken. The last two check that the size of the storage and the body are aligned, `spawn_into` constructs into the bytes, and no misalignment is allowed. It's interesting that the adjacent comment in the repository admits half a truth: the default construction of TCB is not trivial (libstdc++'s span default construction initializes its own members), but it doesn't matter, because the birth only goes through `spawn_into`'s placement new, and the zero bytes themselves are never used as TCB. Behind each assertion is a piece of assembly that would explode, or a misaligned construction.

## Friend Keyhole: Write Permission Reclaimed by Three Keys

Now let's look at the encapsulation itself, TCB has changed from a public structure to a locked house:

```cpp
class TCB : public base::SelfNode<TCB> {
  public:
    using StackPointer_t = std::uint32_t*;

    // Wait... who owns this waiter? The node sleeps inside its owner,
    // waking walks the road back from node to TCB
    [[nodiscard]] static TCB* owner_of(base::BorrowedPtr<clock::TimeWaiter> waiter) {
        #pragma GCC diagnostic push
        #pragma GCC diagnostic ignored "-Winvalid-offsetof"
        return reinterpret_cast<TCB*>(
            reinterpret_cast<std::byte*>(waiter.get()) - offsetof(TCB, action));
        #pragma GCC diagnostic pop
    }

  private:
    // Locked fields: walkers talk to the scheduler or the creator chain.
    // Naked mechanics (the PendSV road, whitebox tests) pass through TCBKeys.
    // A comment contract cannot stop anyone, the type system can.
    template <typename> friend struct Scheduler;
    friend class TCBCreator;
    friend struct zeros_impl::TCBKeys;

    // Birth stays public (the triviality contract needs it) but a born TCB
    // holds zero bits and no pen: only the three names above can write it.
    // Everyone else gets a TCBStorage and hands it to the factory chain.

    StackPointer_t stack_pointer_{}; // always be the first
    TaskPriority_t task_priority_{};
    TaskState state_{};

    const char* name_{}; // Constant name's for debugings

    clock::TimeWaiter action{};
    UserTaskWrapper task_wrapper_{};
    std::span<std::uint32_t> stack_view_{};
};
```

The comment `A comment contract cannot stop anyone, the type system can` is the sentence I most want you to take away from this article: comments cannot stop anyone, but the type system can. All fields are private, and the write permission is only given to three friends. Let's go through the division of the three keys: `Scheduler` template manages the runtime state transition, `TCBCreator` manages the birth, and `zeros_impl::TCBKeys` manages the raw mechanism. `owner_of` has been upgraded from the black magic in the example to a public static member, since it's read-only, it's convenient to put it in the open for everyone to use, and the person who writes the `offsetof` trick no longer needs to `reinterpret_cast` themselves.

`TCBKeys` is the keyhole for the raw mechanism, let's look at its preview in the namespace:

```cpp
namespace zeros_impl {
struct TCBKeys; // the keyhole, declared early so the lock knows its guard
}
```

The entire body of `TCBKeys` is as follows, let's continue:

```cpp
namespace zeros_impl {
// The keyhole for naked mechanics: the PendSV path and the whitebox tests.
// If you are neither, you are just walking by, please use the scheduler.
struct TCBKeys {
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Winvalid-offsetof"
    static_assert(offsetof(TCB, stack_pointer_) == sizeof(base::SelfNode<TCB>),
                  "stack_pointer_ must stay immediately after the SelfNode base");
    #pragma GCC diagnostic pop

    static TCB::StackPointer_t& sp(TCB& t) { return t.stack_pointer_; }
    static UserTaskWrapper& wrapper(TCB& t) { return t.task_wrapper_; }
    static std::span<std::uint32_t>& stack_view(TCB& t) { return t.stack_view_; }
    static TaskPriority_t prio(TCB& t) { return t.task_priority_; }
    static TaskState state(TCB& t) { return t.state_; }
    static void set_state(TCB& t, TaskState s) { t.state_ = s; }
    static const char* name(TCB& t) { return t.name_; }
};
} // namespace zeros_impl
```

The comment clearly writes the access: the path of PendSV and the white-box testing, everyone else is considered as passing by, and the passers-by are asked to take the regular path of the scheduler. The `static_assert` that guards the stack pointer layout from the arbitration article has been moved into the keyhole, and the position of the gate is placed with the person who uses the gate. The original raw field access in `switch.cpp` has all been changed to the shape of the keyhole. Let's compare the changes in `fabricate_frame` and `context_switch`:

```cpp
void fabricate_frame(ZerOS::sched::TCB& t) {
    auto view = sched::zeros_impl::TCBKeys::stack_view(t);
    auto* top = view.data() + view.size();
    auto* hw = reinterpret_cast<ExceptionFrame*>(top) - 1;
    auto* sw = reinterpret_cast<SoftwareFrame*>(hw) - 1;
    ...
    TCBKeys::sp(t) = reinterpret_cast<std::uint32_t*>(sw);
}

extern "C" std::uint32_t* context_switch(std::uint32_t* saved_sp) {
    if (saved_sp != nullptr) {
        TCBKeys::sp(*system_sched.current_task()) = saved_sp;
    }
    return TCBKeys::sp(*system_sched.pick_next());
}
```

The assembly path still works on raw bytes, and the C++ encapsulation has not slowed it down by a finger, and the application code can no longer touch `stack_pointer_`. The boundary of encapsulation and the boundary of performance each have their own place, which is a rare two-way writing method in embedded C++. When we write our own kernel in the future, it's worth learning from.

The privatization of the fields has also extended to both ends, let's look at both ends. One end is `SelfNode`'s `next_`, which has also been privatized in `include/ZerOS/base/self_list.hpp`, and the comment is quite fierce: `a stray hand wiring nodes behind our back is how ready queues die quietly`, whoever wires the links behind our back, the ready queue dies quietly. The right to move the chain is reclaimed by `SelfList` itself, even the test code has to be changed, the white-box peeking `CHECK(a.next_ == nullptr)` in `test_self_list.cpp` has been deleted, replaced with the comment `the drain below proves re-insertion lands it back in order`, the issue of whether the linked list is normal is now proven by the assertion of behavior, and we no longer peek into its insides. The other end is the privatization of `TimeWaiter`, its `deadline_` and `OnTime` are also hidden, and the friend is only given to `Kernel` and `TimerQueue`, leaving only a read-only `deadline()` accessor outside, and the parallelism of the comment is written into the code: `reading is free for diagnosis, writing is not`.

We've also changed how we express compile-time constraints. We used to put the concept on the template parameter, `template <Switchable Driver> struct Scheduler`. When a driver didn't meet the requirements, we'd get a whole page of diagnostics tracing the failed constraints. In the new version we move the check off the parameter and into a `static_assert` inside the class:

```cpp
template <typename Driver> struct Scheduler {
    // the picker only rides a Switchable driver
    static_assert(Switchable<Driver>, "Scheduler wants a Switchable driver");
```

The time kernel is the same approach, let's compare the two places: `Kernel`'s parameter has changed from `TimePortable Driver` to `static_assert(TimePortable<Driver>, "Kernel wants a TimePortable driver")`. The constraints are still the same constraints, but the error has changed, one line of human language has replaced a page of stack, and the explanation power of the API itself has also become an object of design. The accompanying `TimeKeeper` concept has solidified the ability of the time kernel to promise the scheduler: `park_for` and `current`, missing either one, `Scheduler`'s `sleep_for` will not compile.

Here's the fix we mentioned in the previous article. On the first switch through SVC, nothing cleared r0, so `context_switch` treated whatever value happened to be there as a stack pointer. We were lucky it didn't crash. In this version, `SVC_Handler` gets one extra line:

```cpp
extern "C" [[gnu::naked]] void SVC_Handler() {
    asm volatile("cpsid   i\n"
                 "movs    r0, #0\n" // first switch ever: nobody is running, nobody to save
                 "bl      context_switch\n"
                 "ldmia   r0!, {r4-r11}\n"
                 "msr     psp, r0\n"
                 "ldr     lr, =0xFFFFFFFD\n"
                 "cpsie   i\n"
                 "bx      lr\n");
}
```

`movs r0, #0` passes an explicit `nullptr`, just as the comment says: `nobody is running, nobody to save`. One instruction removes the undefined behavior we saw on the first switch in the previous article.

## Confession: The Rewritten Test Won't Compile Again

There's one more snag to report. We've rewritten `test_sched.cpp` so the tests now create tasks through the same factory as the application. Here's `Rig`, the fixture these tests share:

```cpp
// tasks are built the legal way: the same factory road the app walks
struct Rig {
    ZerOS::sched::TCBStorage storage{};
    TCB& tcb;

    explicit Rig(TaskPriority_t prio, const char* name)
        : tcb(named(name).prio(prio).stack(std::span<std::uint32_t>{})
                          .entry(kNoopEntry, nullptr)
                          .spawn_into(storage)) {}
};
```

After all the fields are privatized, the test takes the state and changes the state through `TCBKeys`, and the comment at the top of the file says `whitebox key, tests only`. The `HostSwitchPort` that couldn't compile in the arbitration article this time comes with `lock` and `unlock`, and we don't need to add them anymore.

But when we set up the host build with the same three commands as before, it stopped halfway through:

```text
test/test_sched.cpp:8:10: fatal error: ZerOS/task.hpp: No such file or directory
    8 | #include "ZerOS/task.hpp"
      |          ^~~~~~~~~~~~~~~~
compilation terminated.
make[3]: *** [test/CMakeFiles/test_sched.dir/build.make:79: test/CMakeFiles/test_sched.dir/test_sched.cpp.o] Error 1
```

A look at the source explains why. Line 8 of the new test includes `ZerOS/task.hpp`, but there's no such file in the repository. The builder chain lives in `include/ZerOS/kernel/sched/task.hpp`. The fix takes one line:

```diff
-#include "ZerOS/task.hpp"
+#include "ZerOS/kernel/sched/task.hpp"
```

It's much like what happened in the article on task selection. The type checks, race fix, and task construction code are all in place, but the rewritten tests themselves won't compile. Let's correct that include, rebuild, and run the full test suite:

```shell
cmake -B build-host -DZEROS_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build-host
ctest --test-dir build-host --output-on-failure
```

On my machine, it's GCC 16.2.1 plus CMake 4.4.4, and all seven test targets passed:

```text
100% tests passed out of 7

Total Test time (real) =   0.12 sec
```

The test results for the scheduler are out, and we look at them after the rewrite: it gives ten test cases and forty-five assertions, one more regression test case for zero-deadline sleep than the nine test cases and forty-two assertions in the arbitration article, and the original sleep test cases have also been rewritten to use the factory path:

```text
All tests passed (45 assertions in 10 test cases)
```

## Acceptance

Let's gather the verifiable facts and sort them out, totaling three, and I will present them to you one by one.

First, reproduce the task that sleeps forever. Start with the code from the previous article, write the reproducer as shown above, and put `on_elapsed` between arming the timer and blocking the task. The wakeup runs while the task is still Running, and a thousand ticks later it's still Blocked. The four lines of output should match ours exactly. Now move `tk.on_elapsed(5)` after `block`. The program prints `task woke up` instead. Changing the timing hides the very same bug, which is why it's so hard to catch.

Second, check what the types enforce. In the diagnostic from our skipped-step experiment above, the candidate line with `same_as<Stage, Priorized>` tells us exactly which constraint failed. Try the private-member check, too. With the new headers, write `t.action.OnTime = nullptr` and GCC reports `'...TCB::action' is private within this context`. Only the three key holders can write to those fields. Follow the factory chain correctly and the task is created as usual. We ran the full `named("a").prio(1).stack(...).entry(...).spawn_into(storage)` chain on the host.

Third, all seven `ctest` targets pass after the include fix. The scheduler tests have 45 assertions in 10 cases. The zero-span sleep regression test checks the lost-wakeup fix: it passes, confirming that the combined sleep operation closes the gap in this test. One thing we didn't rerun here is the two-task timing demo in Renode. This step leaves the behavioral semantics unchanged, so we expect the same interleaved output as in the previous article. That's a prediction, not a measurement. To check it, rerun the commands from that article.

## Next Article

The type shell is complete, but the scheduler still owes the application a face. When the task wants to sleep, it still has to go through the free function of the arch layer, and there is no proper entry to block. The next article talks about balancing the priority of interrupts, and then let the interrupt knock on the task's door. It gives the application a public face of "the current task", and sequentially positions `ThisTask::sleep_for`, `yield`, and `block`, then connects the first real interrupt wake-up chain. USART1 receives a byte, and the sleeping task is called back. Along the way, there is also a hard lesson waiting for us: the NVIC priority value must be greater than the BASEPRI of the critical section, the default 0 will tear open all critical sections, and we will change 0x80 back to 0 on site, and watch the queue being torn apart. We'll see you there.
