---
title: "Fabricating a Birth Certificate at the Stack Top: PendSV, SVC, and the First Context Switch"
description: "Here's how ZerOS goes from a clock library to an RTOS: an eight-word hardware exception frame, fabricate_frame building a new task's initial context at the top of its stack with the Thumb bit set in xPSR, svc 0 triggering the first switch, EXC_RETURN 0xFFFFFFFD, and naked assembly saving and restoring r4-r11. We revisit the change from 0xF0 to 0xFF in init_time that puts SysTick and PendSV at the same priority, then cross-compile and watch tasks A and B print at intervals of 1000 and 700 ms in Renode."
chapter: 3
order: 2
tags:
  - stm32f1
  - advanced
  - 嵌入式
  - 寄存器
  - concepts
difficulty: advanced
platform: stm32f1
cpp_standard: [23]
reading_time_minutes: 26
prerequisites:
  - "The Right to Define a Second: Ticks, Wraparound Arithmetic, and Expiry Queues"
  - "The Most Urgent Task Runs First: Ready Bitmaps, Three Task States, and Task Selection"
related:
  - "Who Owns the CPU: From Ready Bitmaps to Interrupt Wakeups"
current_status:
  title: Guide to Fabricating a Birth Certificate
  detail: The ZerOS chapter is currently being polished
  variant: polishing
  icon: 🪄
translation:
  source: documents/vol8-domains/embedded/zeros/03-first-scheduler/02-pendsv-first-switch.md
  source_hash: 4abc3f61890a60e9232251d61459ae41490d5fc9cb352b6c94881f25b98aba9d
  translated_at: '2026-12-29T06:41:29+00:00'
  engine: anthropic
  token_count: 4679
---
# Fabricating a Birth Certificate at the Stack Top: PendSV, SVC, and the First Context Switch

## The Exception Frame: Eight Words for the Hardware, Eight for Us

On the Cortex-M3, each task has its own stack. The frame at the top records the CPU context and determines where execution resumes. We'll call it the skeleton from here on. The hardware pushes one half of that skeleton, and we push the other. Let's look at `include/ZerOS/arch/arm_cortex_m3/arch.hpp`:

```cpp
struct ExceptionFrame {
    std::uint32_t r0;
    std::uint32_t r1;
    std::uint32_t r2;
    std::uint32_t r3;
    std::uint32_t r12;
    std::uint32_t lr;
    std::uint32_t pc;
    std::uint32_t xpsr;
};

struct SoftwareFrame {
    std::uint32_t r4;
    std::uint32_t r5;
    std::uint32_t r6;
    std::uint32_t r7;
    std::uint32_t r8;
    std::uint32_t r9;
    std::uint32_t r10;
    std::uint32_t r11;
};

static_assert(sizeof(ExceptionFrame) == 8 * sizeof(std::uint32_t));
static_assert(sizeof(SoftwareFrame) == 8 * sizeof(std::uint32_t));
```

The ARMv7-M architecture defines the eight words of `ExceptionFrame`. On exception entry (including interrupts and `svc`), the hardware automatically pushes eight registers onto the current task's stack in order: r0, r1, r2, r3, r12, lr, pc, and xPSR. The handler can then work with that frame. On exception return the hardware pops the registers back off. The two `static_assert` checks at the end of the file guard the eight-word layouts. If someone changes the fields so the sizes no longer match, the firmware won't compile. We don't have to wait until runtime to find out.

The eight words of `SoftwareFrame` hold r4 through r11. The architecture specifies only the eight words the hardware pushes. Saving the remaining registers is up to us. Since r4 through r11 are callee-saved, a handler that modifies them must save and restore them itself. Our context switch code pushes those eight words at lower addresses than the hardware frame, because on exception return the hardware expects its own eight words at the top of the stack. We'll match the pushes and pops to their instructions in the assembly section.

## fabricate_frame: Fabricating a Fake Context at the Stack Top

A task that has never run has an empty stack, but the switch code expects a complete saved context at the top of every stack. So we have to fabricate that first context ourselves. Here's `fabricate_frame` from `src/arch/arm_cortex_m3/switch.cpp`:

```cpp
void fabricate_frame(ZerOS::sched::TCB& t) {
    auto* top = t.stack_view_.data() + t.stack_view_.size();
    auto* hw = reinterpret_cast<ExceptionFrame*>(top) - 1;
    auto* sw = reinterpret_cast<SoftwareFrame*>(hw) - 1;

    *sw = {}; // Clear, memset set bytes, we say class clean
    *hw = ExceptionFrame{
        .r0 = reinterpret_cast<std::uint32_t>(&t.task_wrapper_), // Task argument
        .r1 = 0x00000000,
        .r2 = 0x00000000,
        .r3 = 0x00000000,
        .r12 = 0x00000000,
        .lr = reinterpret_cast<std::uint32_t>(&Trap), // Trap on return
        .pc = reinterpret_cast<std::uint32_t>(&sched::UserTaskWrapper::InvokeUserTask), // Trampoline
        .xpsr = 0x01000000u,
    };

    t.stack_pointer_ = reinterpret_cast<std::uint32_t*>(sw);
}
```

Let's walk through the pointer arithmetic once. The stack's `span` runs from low addresses to high, with the top at `data() + size()`. To get `hw`, we step back one `ExceptionFrame` from the top, reserving the eight words immediately below it for the hardware frame. We step down again to `sw` for the software save area. Once we've filled in the fields, `stack_pointer_` holds the address of `sw`. The assembly that switches tasks can restore the whole context starting there.

Let's go through the purpose of each field in the fake context one by one.

`pc` is filled with `InvokeUserTask`, which is the point where the CPU starts executing after the exception return. Its home is in `include/ZerOS/kernel/sched/task_control_block.hpp`. Let's look at it:

```cpp
struct UserTaskWrapper {
    using UserTask = void (*)(void*);
    UserTask function;
    void* argument;

    // When Marking Static, it is free, plain ABI
    static void InvokeUserTask(UserTaskWrapper& wrapper) {
        if (wrapper.function) {
            wrapper.function(wrapper.argument);
        }
    }
};
```

It is made into a `static` member function, and the line in the comment "it is free, plain ABI" brings out the reason: when returning from an exception, the CPU directly inserts `pc` into the program counter and jumps, without going through any C++ calling convention. Therefore, the function's parameters must be received in the most ordinary ABI, and a reference in the shape of `this` (i.e., `wrapper`) is exactly suitable. If you make it a regular member function or a callable with captures, the first parameter is unclear, so the shape of Plain ABI is chosen here, and the trick of jumping directly is valid.

`lr` is filled with `Trap`, whose home is in `include/ZerOS/arch/arm_cortex_m3/trap.hpp`. Let's look at its shape:

```cpp
extern "C" [[noreturn]] inline void Trap() {
    while (1) {
        asm volatile("wfi");
    }
}
```

After `InvokeUserTask` runs the user function, it `returns`, and the return address is `lr`'s `Trap`, which falls into a `wfi` dead loop (waiting for an interrupt). The task function is not allowed to return, and if it returns, it falls into the trap. The name `Trap` brings out the intention, and you can see it clearly at a glance.

`r0` is filled with `&t.task_wrapper_`, and we put the user function and its parameters inside it, passing them as parameters to the jumpboard. The remaining r1, r2, r3, r12 are filled with zeros, and we use zero as the initial value, which is the cleanest choice.

The value we spent the most time on while writing this article was `xpsr = 0x01000000u`. The mask 0x01000000 selects the T bit (Thumb bit) in xPSR. The Cortex-M3 executes only Thumb instructions. On exception return the hardware checks the T bit, and if it's zero, we go straight into HardFault. Forget to set it and the fabricated context can look perfectly fine. We even switch to the new task, only to fault on the first instruction of `InvokeUserTask`. That's why we chose the “birth certificate” in the title: without the T bit, it's invalid.

::: warning
xPSR has other fields besides the Thumb bit (condition flags, interrupt numbers, etc.), and it is safe to set them all to zero when forging the frame. When returning from an exception, the hardware will take all the parts except IPSR as is, and the only check is the T bit. If you later do the same work on a core like M4 with FPU, the hardware frame will be longer, and the layout must follow the architecture manual's diagram, but the value of 0x01000000 itself is still correct.
:::

## start_scheduler: Arming and the First Switch, Never to Return

Now that we've built the context, how do we put it to work? We could just call the new task's function in C++, but then we'd still be running in the context of `main`, with its stack and registers. We'd never touch the task's own stack or get the switch we wanted. ZerOS starts the task through an exception instead. We'll see why after reading the code at the end of `switch.cpp`, starting with `spawn`:

```cpp
void spawn(ZerOS::sched::TCB& t) {
    fabricate_frame(t);
    system_sched.add(&t);
}
```

The declaration in the header file has Chinese comments, and the line for `spawn` says "forge frame + add". Let's look at the function body, which does exactly these two things: fabricate the context for the task and then hand it over to the scheduler to enqueue.

The second half of the ignition is `start_scheduler`, let's look at it:

```cpp
void start_scheduler(std::span<std::uint32_t> idle_stack) {
    auto idle = system_sched.fetch_idle_task();
    idle->task_wrapper_ = {+[](void*) {
                               for (;;) {
                                   asm volatile("wfi");
                               }
                           },
                           nullptr};
    idle->stack_view_ = idle_stack;
    fabricate_frame(*idle);

    *kShpr3 = (*kShpr3 & 0xFF00FFFFu) | (0xFFu << 16);
    asm volatile("dsb\nisb\nsvc 0");
    for (;;) {
    }
}
```

Its comment says "arm + first switch, never to return", and you can see it marked with `[[noreturn]]`. After the scheduler starts running, `main` can never return, and the empty loop at the end is actually unreachable, placed there to make the compiler feel at ease. The things in the function, we will go through in order: the idle task body is made into a `wfi` loop (let the CPU sleep when there is nothing to do), the stack is given to it, and a fake context is fabricated for idle. The priority of PendSV is written later, and we will talk about the foreshadowing section later. Finally, it falls on `svc 0`, and the first switch is ignited from here.

`svc` is the Supervisor Call instruction, which immediately triggers an SVC exception. The handling program for it is in the 11th slot of the vector table. You might ask, why isn't the first switch written as a direct function call, why go through an exception? Because the exception return is the only channel in our hands that can put "any context" into the CPU: when `svc` comes in, the hardware pushes the context of `main` (the context of `main` is not needed by us) onto the MSP. After the handler finishes its work, it does an exception return, and where it returns to, and which stack it uses, is all arranged by us in the handler. The stack left by `main` on the MSP is never touched again, the MSP is left for interrupts, and the tasks are moved to the PSP, and the division is completed in this one `svc 0`.

The entire handler is a piece of inline assembly, let's look at it:

```cpp
extern "C" [[gnu::naked]] void SVC_Handler() {
    asm volatile("cpsid   i\n"
                 "bl      context_switch\n"
                 "ldmia   r0!, {r4-r11}\n"
                 "msr     psp, r0\n"
                 "ldr     lr, =0xFFFFFFFD\n"
                 "cpsie   i\n"
                 "bx      lr\n");
}
```

`[[gnu::naked]]` tells the compiler not to generate a prologue and epilogue (stacking, restoring registers, etc.), because every byte on the stack is managed by the handler itself. If the compiler is unaware and also stacks, the layout will be completely messed up. Let's go through each line:

`cpsid i` disables interrupts so they can't interrupt the switch. `bl context_switch` calls the C++ code that picks the next task. On the way in, r0 holds the stack pointer to save. On the way out, it holds the next task's stack pointer. `ldmia r0!, {r4-r11}` pops the eight words in the software save area into r4 through r11 and advances r0 to the start of the hardware frame. `msr psp, r0` writes that pointer to the PSP, the stack pointer the task will use in Thread mode. `ldr lr, =0xFFFFFFFD` sets up the exception return: 0xFFFFFFFD tells the hardware to return to Thread mode using the PSP, with no FPU extension. `cpsie i` re-enables interrupts, then `bx lr` triggers the exception return. The hardware pops eight words from the stack pointed to by the PSP. Registers r0 through r3 and r12 get the initial values we prepared, pc points to `InvokeUserTask`, and our first task is running.

The C++ side's `context_switch` has only three lines, let's take a look:

```cpp
extern "C" std::uint32_t* context_switch(std::uint32_t* saved_sp) {
    if (saved_sp != nullptr) {
        system_sched.current_task()->stack_pointer_ = saved_sp;
    }
    return system_sched.pick_next()->stack_pointer_;
}
```

A non-null argument means a task is running, so we save its stack pointer in its TCB. If the argument is null, there's nothing to save and we go straight to `pick_next`, which we covered in the article on task selection. There's a catch: on the `svc 0` path, nothing clears r0 before we enter `context_switch`. At this point `current_` is still null. If r0 happens to contain a nonzero value, dereferencing `current_task()` writes to an invalid address. That's undefined behavior. We got lucky on our run: the value left in r0 by `main` didn't cause trouble. I should mention that I did add a step to clear r0 later.

The handler for PendSV is the same skeleton as SVC, with the additional "save" part. Let's compare them:

```cpp
extern "C" [[gnu::naked]] void PendSV_Handler() {
    asm volatile("cpsid   i\n"
                 "mrs     r0, psp\n"
                 "cbz     r0, 1f\n"
                 "stmdb   r0!, {r4-r11}\n"
                 "1:\n"
                 "bl      context_switch\n"
                 "ldmia   r0!, {r4-r11}\n"
                 "msr     psp, r0\n"
                 "ldr     lr, =0xFFFFFFFD\n"
                 "cpsie   i\n"
                 "bx      lr\n");
}
```

PendSV is switched out from the task (the task runs on the PSP), so it needs to `mrs r0, psp` to get the current task's stack pointer, and push r4 to r11 into it using `stmdb r0!, {r4-r11}` (`db` means decrement before, and after pushing, the pointer exactly falls on the software save area, continuing the layout we mentioned earlier). `cbz r0, 1f` is a fallback insurance: if the PSP is zero, it means no task is running, and it skips the save step and directly selects the next one. The following five lines are exactly the same as SVC. If you read the two handlers side by side, the symmetry of save and restore is clearly visible.

In the future, when a task voluntarily yields the CPU, or sleeps until it is awakened, or a more urgent task becomes ready, we will see the path of PendSV. The scheduling API itself never directly switches from the calling context, it only records a switch request. The real work is done by PendSV. How is the request recorded? It's written in the following line:

```cpp
void CortexM3SwitchPort::request_switch() {
    *kIcsr = (1u << 28); // Set the PendSV intrs
}
```

ICSR stands for Interrupt Control and Status Register. Its address is 0xE000ED04, and bit 28 is PENDSVSET. Writing 1 to that bit makes PendSV pending. It doesn't switch tasks immediately. If we request a switch from an ISR, the switch waits until the ISR returns and PendSV gets its turn. We'll see this deferred switch in action in the article on interrupt wakeups. For now, that's the mechanism to remember.

## Fulfilling the Foreshadowing: Why SysTick and PendSV Are on the Same Priority Level

Now we can answer the question from the previous section. Back then `init_time` set the SysTick priority to 0xF0. Let's go back to `src/arch/arm_cortex_m3/time_kernel_cm3.cpp` and see what changed in `init_time`:

```cpp
void ZerOS::arch::cortex_m3::init_time(std::uint32_t cycles_per_tick) {
    // same level with PendSV
    *kScbShpr3 = (*kScbShpr3 & 0x00FFFFFFu) | (0xFFu << 24);
    *kSystRvr = cycles_per_tick - 1;
    *kSystCvr = 0;
    *kSystCsr = kSystEnable | kSystTickInt | kSystClkSource;
}
```

In `start_scheduler`, the line for PendSV is `0xFFu << 16`, and the line for SysTick is `0xFFu << 24`. Let's compare them, writing to the same register SHPR3's two bytes: PendSV's priority field is in bits 16 to 23, and SysTick's is in bits 24 to 31 (PendSV and SysTick's two kernel exception numbers are 14 and 15, and SHPR3 is exactly for them). Both are written with 0xFF, and the comment line "same level with PendSV" explains the intention.

You may ask why both must be 0xFF and why they must be on the same level. The Cortex-M3's standard is that the smaller the value, the more urgent it is, and 0xFF is the lowest level. We will explain it from both ends.

We give PendSV the lowest priority so it waits its turn. A switch involves pushing and popping registers and changing the stack pointer, all on the assumption that we've finished saving the old task's context. If PendSV ran at high priority and a USART interrupt came in halfway through a switch, the interrupt would use the MSP for its own frame, leaving the task's stack alone. But it would see r4 through r11 in the middle of a switch. If it also called the scheduling API, it could pend another PendSV, leaving it unclear which task the context belonged to. With PendSV at the lowest priority, all the hardware interrupts can finish before the switch gets its turn.

SysTick is on the same level as it because the timer's heartbeat cannot intrude into the switch. Imagine this scene: PendSV has just popped r4 to r11, the PSP has already been switched to the new task's stack, and the exception return has not been executed yet. In this narrow gap, SysTick comes in. It will run `SysTick_Handler`'s `on_elapsed`, which will modify the time queue. Its stack and the register state it sees are part of an unfinished half-finished context. If the two interrupts are not on the same level, the more urgent one can cut in, but in this scenario, both are the kernel's own heartbeat, and the matter of who is more urgent or slower should not be decided by them. Two exceptions on the same level cannot interrupt each other, and when one is running, the other can only queue up. After the running one exits, the tail chain (the hardware processes the queued exceptions in one go, without fully entering and exiting the stack) passes, and the intermediate state of the switch is thus protected. The question left at the previous station, our answer is right here: the timer's heartbeat is on the same level, and the reason has nothing to do with the judgment of who is more important, but lies in the fact that exceptions on the same level cannot interrupt each other.

## Board Demo: Two Tasks Taking Turns to Wake Up

Let's see the switch in action. With just one task we'd never see a handoff, and we want to compare the output with a known schedule. So we'll use two tasks running at different intervals. In `example/main.cpp`, two tasks replace the single ticker. We'll look at the setup in two parts, starting with the static declarations for the stacks and TCBs:

```cpp
alignas(8) constinit std::uint32_t stack_a[64] = {};
alignas(8) constinit std::uint32_t stack_b[64] = {};
alignas(8) constinit std::uint32_t idle_stack[32] = {};

constinit ZerOS::sched::TCB tcb_a{};
constinit ZerOS::sched::TCB tcb_b{};
```

The stack and TCB are all static objects with `constinit`, and we continue the zero-heap discipline.

After the stack and TCB are ready, the two task bodies that actually do the work come on stage. Let's look at them:

```cpp
void task_a(void*) {
    for (;;) {
        ZerOS::board::print("A\r\n");
        task_sleep(1000);
    }
}

void task_b(void*) {
    for (;;) {
        ZerOS::board::print("B\r\n");
        task_sleep(700);
    }
}
```

The two task bodies are symmetrical, both doing a loop of printing a letter and then sleeping. A sleeps for 1000ms, and B sleeps for 700ms, so the printed rhythm is inevitably staggered.

`task_sleep` is handcrafted in the example, and we'll take it out separately because the main character of the next article is hidden inside:

```cpp
ZerOS::sched::TCB* owner_of(ZerOS::base::BorrowedPtr<ZerOS::clock::TimeWaiter> w) {
    return reinterpret_cast<ZerOS::sched::TCB*>(
        reinterpret_cast<std::byte*>(w.get()) - offsetof(ZerOS::sched::TCB, action));
}

void wake(ZerOS::base::BorrowedPtr<ZerOS::clock::TimeWaiter> w) {
    system_sched.ready(owner_of(w));
}

void task_sleep(std::uint32_t ms) {
    auto cur = system_sched.current_task();
    cur->action.OnTime = wake;
    system_time.call_after_span(&cur->action, ms);
    system_sched.block(cur);
}
```

The idea of sleep is to leverage: the TCB already has an embedded `TimeWaiter` (a friend from the previous station), and we hang it in the time kernel. When it's time, the callback `wake` puts the task back into the ready queue. `owner_of` is a trick to infer the owning object from the member, subtracting the offset of the embedded member from its address to get the TCB's own address, and `offsetof` calculates this offset at compile time.

The final actions of `main` are the following lines, let's look at them together:

```cpp
    tcb_a.task_priority_ = 1;
    tcb_a.name_ = "a";
    tcb_a.task_wrapper_ = {task_a, nullptr};
    tcb_a.stack_view_ = stack_a;

    tcb_b.task_priority_ = 1;
    tcb_b.name_ = "b";
    tcb_b.task_wrapper_ = {task_b, nullptr};
    tcb_b.stack_view_ = stack_b;

    ZerOS::arch::cortex_m3::spawn(tcb_a);
    ZerOS::arch::cortex_m3::spawn(tcb_b);

    ZerOS::arch::cortex_m3::init_time(SystemCoreClock / 1000);
    ZerOS::arch::cortex_m3::start_scheduler(idle_stack);
```

The two tasks are on the same level (both have priority 1), `spawn` fabricates the frame for us and enqueues the task, the time base is set to 1kHz, and then `start_scheduler` ignites the fire. When the `svc 0` exception rings, the task_a at the head of the queue comes to life, prints a letter, and sleeps for 1000ms. The scheduler then selects task_b, which prints a letter and goes to sleep for 700ms, and whoever wakes up is the one who gets to run next. The stack of `main` is never used again, and the CPU alternates between the two tasks and idle.

## Acceptance

Let's build the firmware:

```shell
cmake -B build -DCMAKE_TOOLCHAIN_FILE=cmake/arch/arm-none-eabi.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Here's the actual size report from our build:

```text
   FLASH:        1680 B        64 KB      2.56%
     RAM:         944 B        20 KB      4.61%
   text	   data	    bss	    dec	    hex
    1488	     192	    752	   2432	    980
```

The scheduler, switching layer, and dual-task demo are all included. Let's look at the numbers: flash uses 1680 bytes, RAM takes up 944 bytes (the stack and TCB's home are in bss, 752 bytes are mainly their cost), which is still far from the budget number D12 set in the board package comments, with the budget line drawn at 6KB of core flash and 1KB of RAM.

We then ran the firmware in Renode for 8 seconds. We ran into the same issue as in the ticker article: our local Renode 1.17.0 still didn't recognize the `I2C.STM32F4_I2C` type in `bluepill.repl`. Commenting out both the i2c1 and i2c2 nodes got the simulation running. The demo doesn't use I2C, so this didn't affect its behavior. Here's the actual serial output:

```text
[INFO] usart1: [host: 0.17s (+0.17s)|virt: 0s (+0s)]
[INFO] usart1: [host: 0.17s (+0.81ms)|virt: 0s (+0s)] ZerOS multi-task demo @ Blue Pill
[INFO] usart1: [host: 0.18s (+13.96ms)|virt: 19.12µs (+19.12µs)] A
[INFO] usart1: [host:  0.19s (+0.66ms)|virt:  20.74µs (+1.62µs)] B
[INFO] usart1: [host:   0.83s (+0.64s)|virt:       0.7s (+0.7s)] B
[INFO] usart1: [host:    1.13s (+0.3s)|virt:         1s (+0.3s)] A
[INFO] usart1: [host:    1.53s (+0.4s)|virt:       1.4s (+0.4s)] B
[INFO] usart1: [host:    2.13s (+0.6s)|virt:         2s (+0.6s)] A
[INFO] usart1: [host: 2.23s (+99.71ms)|virt:      2.1s (+100ms)] B
[INFO] usart1: [host:    2.93s (+0.7s)|virt:       2.8s (+0.7s)] B
[INFO] usart1: [host:    3.13s (+0.2s)|virt:         3s (+0.2s)] A
[INFO] usart1: [host:    3.63s (+0.5s)|virt:       3.5s (+0.5s)] B
[INFO] usart1: [host:    4.13s (+0.5s)|virt:         4s (+0.4s)] A
[INFO] usart1: [host:    4.33s (+0.2s)|virt:       4.2s (+0.2s)] B
[INFO] usart1: [host:    5.03s (+0.7s)|virt:       4.9s (+0.7s)] B
[INFO] usart1: [host:    5.13s (+0.1s)|virt:        5s (+100ms)] A
```

You can see the part of virt, and the acceptance facts we want are all there: B's rhythm is one line every 0.7 seconds, A's rhythm is one line every 1 second, B's number of lines is denser than A's (the cycle ratio is 700 to 1000), and the staggered pattern perfectly matches the overlapping pattern of the two cycles. At 19 microseconds after boot, A printed the first letter, and at 21 microseconds, B followed, which is exactly the trace of the first switch: `svc 0` selected the task at the head of the queue, it printed the letter and went to sleep, and the scheduler immediately switched to the second one.

## Next Article

The switch works, but look back at `task_sleep`. It makes three separate calls: set the callback, arm the timer with `call_after_span`, and put the task to sleep with `block`. No lock spans those steps. If the timer expires after we arm it but before we block, `wake` sees that the task isn't Blocked yet and discards the wakeup. The task then calls `block` and goes to sleep with nobody left to wake it. We'll fix that next.
