---
title: "The Same Heartbeat in QEMU: Second Board Zero-Change, Thin Port Realized"
description: "We bring ZerOS to a second board, QEMU's mps2-an385, without changing a line of kernel code. Both boards share the CMSIS-free arch layer. We compare the four-register CMSDK UART layout with the STM32 USART and see why the SRAM code region has no Flash wait states. The run-mps2-heartbeat target prints the heartbeat on QEMU's serial port. A line-by-line comparison of the two main.cpp files shows only the header comments and the demo name differ."
chapter: 9
order: 1
tags:
  - stm32f1
  - intermediate
  - 嵌入式
  - CMake
  - 工具链
difficulty: intermediate
platform: stm32f1
cpp_standard: [23]
reading_time_minutes: 20
prerequisites:
  - "Forging a Birth Certificate on the Stack Top: PendSV, SVC, and the First Context Switch"
related:
  - "Run for Five Seconds, Say Your Line: CI Smoke Testing, Include Firewall, and Volume Gate"
  - "Removing the Heartbeat for Experiment: NO_TICK, Zombie Tasks, and Patch-Driven Probes"
current_status:
  title: Second Board Zero-Change Deployment
  detail: ZerOS's chapter is currently being polished
  variant: polishing
  icon: 🖥
translation:
  source: documents/vol8-domains/embedded/zeros/09-second-board-and-release/01-qemu-mps2-second-board.md
  source_hash: e0b1bc0707f60282c2cf5e5b4de8a5d99da6f65410a1058651cfebd40aee0cd5
  translated_at: '2026-12-29T06:40:51+00:00'
  engine: anthropic
  token_count: 3258
---
# The Same Heartbeat in QEMU: Second Board Zero-Change, Thin Port Realized

The previous stop ended on a real development board. Let's briefly recap the three articles:

- 《Welding a Stopwatch into Silicon: Clock Tree Climbs to 72MHz, Measuring the First Context Switch》climbed the clock tree to 72MHz and measured the first context switch with DWT.
- 《Textbook Loses to Prefetch Buffer: .ramfunc Reversal and an Honest Experiment Notebook》showed that even a textbook can lose to a prefetch buffer.
- 《Removing the Heartbeat for Experiment: NO_TICK, Zombie Tasks, and Patch-Driven Probes》closed the performance line.

The silicon story has come to a temporary end. Now, we return to an earlier promise: bringing the same ZerOS to the second board.

Meet a board we've never seen or touched: QEMU's mps2-an385. It is a Cortex-M3 development board model that comes with QEMU, corresponding to Arm's MPS2+ evaluation board. However, we have never touched the real board, and it doesn't come with any vendor libraries. The register layout is entirely determined by the simulator. We chose it as the second board precisely because of its cleanliness: the Cortex-M3 core is neatly laid out, and no vendor's boot code has followed.

We've been waiting to try a second board ever since we removed CMSIS. In "Comments Write Lowest, Silicon Judges Highest: Removing CMSIS's Priority Shift," we took the vendor library out of the port. The idea was simple: the thinner the port, the easier it should be to change boards. Now we can check that claim for ourselves. We'll build the firmware, read QEMU's serial log, and compare the two `main.cpp` files line by line rather than taking the comments at their word.

## The Kernel Didn't Change a Single Line, Only One Addition

Here's what changes in `src/CMakeLists.txt`:

```diff
 if(NOT ZEROS_BUILD_TESTS) # boards only exist for the cross build
     add_subdirectory(board/stm32f103_bluepill)
+    add_subdirectory(board/mps2_an385)
 endif()
```

We haven't changed a single byte under `include/ZerOS/kernel/` or `src/arch/arm_cortex_m3/`. The entire new board package lives in `src/board/mps2_an385/`. Here's the list of common sources from the demo registration file:

```cmake
# Everything a demo links besides its own main.cpp: the Arm bridge (same
# arch sources as bluepill) plus board startup code and UART
set(ZEROS_DEMO_COMMON_SOURCES
    ${CMAKE_SOURCE_DIR}/src/arch/arm_cortex_m3/fault.cpp
    ${CMAKE_SOURCE_DIR}/src/arch/arm_cortex_m3/launch.cpp
    ${CMAKE_SOURCE_DIR}/src/arch/arm_cortex_m3/system.cpp
    ${CMAKE_SOURCE_DIR}/src/arch/arm_cortex_m3/this_task.cpp
    ${CMAKE_SOURCE_DIR}/src/arch/arm_cortex_m3/time_kernel_cm3.cpp
    ${CMAKE_SOURCE_DIR}/src/arch/arm_cortex_m3/switch.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../uart.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../startup.cpp
)
```

Counting the list above, the bluepill demo also links to the same set of arch files. In the board package's own `CMakeLists.txt`, the author left a self-evaluation:

```cmake
# Both boards use the same src/arch/arm_cortex_m3/ code. The thin port pays off here.
```

Whether the benefits have been realized, comments don't count. Let's look ahead to the build and run. However, there is a check that has stood guard for us: the include firewall discussed in 《Run for Five Seconds, Say Your Line: CI Smoke Testing, Include Firewall, and Volume Gate》, which blocks any board or vendor names that appear in the kernel header files. We can't find "mps2" or "qemu" in `include/ZerOS/kernel/`, and if we do, that would be a problem.

## CMSDK UART: Another Look at the Serial Port

The serial port is the most changed when switching boards. UART0 on the mps2 board uses CMSDK APB UART. CMSDK is a set of standard peripheral templates defined by Arm for Cortex-M systems, and APB UART is one of them. Let's look at its `uart.cpp` in three parts. The device's home is at 0x40004000, and the first part recognizes the register's address:

```cpp
namespace {
// CMSDK APB UART registers (word-aligned, with offsets as indices)
auto* const kData    = reinterpret_cast<volatile std::uint32_t*>(0x40004000);
auto* const kState   = reinterpret_cast<volatile std::uint32_t*>(0x40004004);
auto* const kCtrl    = reinterpret_cast<volatile std::uint32_t*>(0x40004008);
auto* const kBaudDiv = reinterpret_cast<volatile std::uint32_t*>(0x40004010);

constexpr std::uint32_t kStateTxBufferFull = (1u << 0);
constexpr std::uint32_t kCtrlTxEnable      = (1u << 0);
} // namespace
```

If you've seen the bluepill's USART, you can immediately see the depth of the difference. STM32's USART is asleep on power-up, and we need to enable the clock gate and configure the pin multiplexing. Its status bits are hidden in SR, and the enable bits are hidden in CR1. Each register family has its own home. CMSDK APB UART has a different look: four registers—DATA, STATE, CTRL, BAUDDIV—are aligned and lined up. Before sending, check the TXBF bit in STATE. If it's empty, write a byte to DATA, and that's it.

After recognizing the address, let's look at the initialization:

```cpp
void uart0_init() {
    // No pins or clock gates to configure. QEMU's UART needs only a divisor and enable bit.
    *kBaudDiv = 1;          // Full speed: QEMU passes data straight to chardev without throttling
    *kCtrl = kCtrlTxEnable; // TXEN (add RXEN and NVIC setup when wiring up RX interrupts)
}
```

The two lines in `uart0_init` cover the entire initialization: we just need to write 1 to BAUDDIV. QEMU's model directly passes through the character device, and the frequency division doesn't take on the task of throttling. Then, we set TXEN in CTRL to enable sending. The register model and base address are explained in the comments: they are taken from QEMU 11.0.3's info qtree, and the device's name is cmsdk-apb-uart. The author recognizes the land given by the simulator and doesn't recognize any assumptions from the manual. In its world, the final judgment is QEMU itself. When we write the QEMU board package, this habit is worth remembering. If something can't be found in the manual, the simulator's check command is the manual.

How does one byte get sent out? Let's look at `uart0_putc`:

```cpp
void uart0_putc(char c) {
    while ((*kState & kStateTxBufferFull) != 0) {
    }
    *kData = static_cast<std::uint8_t>(c);
}
```

Sending itself is polling. We are busy waiting for TXBF to clear before writing. The comments state its scope of use, and it is present in tasks, ISRs, and the final scene of a will. Polling takes up CPU time, which is its cost. The benefit is that it doesn't depend on any interrupt, and the final few words can still be printed out in the event of a fault. The will mechanism installed in 《The Chip's Last Will: HardFault Scene, Stack Canary, and Zero Allocation Log》 relies precisely on such a channel.

How does the channel connect to the kernel? Let's look at the end of the file:

```cpp
namespace {
// the channel body: everything log::print produces lands here, byte-polled
bool channel_body(const char* s) {
    while (*s != '\0') {
        uart0_putc(*s++);
    }
    return true;
}
} // namespace

void register_uart_channel() {
    ZerOS::log::RegisterGlobalChannel(&channel_body);
}
```

The kernel's log only recognizes channels registered via `RegisterGlobalChannel`. Whether the channel is backed by STM32's USART or CMSDK's UART, the kernel has no concept of the hardware behind it, and it shouldn't. When we stopped the UART abstraction at the channel registration and didn't move it into the kernel, the reason was here: once the abstraction enters the kernel, we'll have to change one part for one board today, and another part for another board tomorrow. In the end, the kernel becomes a place for storing board-level details.

## Memory as Code Area: No Waiting for Flash

The second major change is in the memory map. Let's look at the beginning of `link.ld`:

```ld
/* mps2_an385 linker script for QEMU mps2-an385 (generic Cortex-M3 board model, no hardware)
 * Memory map from QEMU 11.0.3 info mtree (the emulator has the final say):
 *   0x00000000  ssram1  4MB (code in SRAM, no Flash wait states, writes take effect immediately)
 *   0x20000000  ssram23 4MB (data) */

ENTRY(reset_handler)

MEMORY
{
    CODE (rx)  : ORIGIN = 0x00000000, LENGTH = 4M
    RAM  (rwx) : ORIGIN = 0x20000000, LENGTH = 4M
}
```

The CODE area on the bluepill side is a real Flash, and fetching instructions requires calculating wait cycles according to the manual's table. We counted those cycles in the previous stop. The mps2-an385 has no real Flash. QEMU makes the code area into memory-type SRAM, and the CPU fetches instructions from it with zero wait. Therefore, there is a reversed thing worth noting: we keep the `.ramfunc` segment, but the comment clearly states the reason it is not enabled on this board:

```ld
        /* Optional RAM hot path, as on bluepill. It measured slower on the F103.
         * This board's code region has no wait states, so there's even less reason to enable it. */
```

In 《Textbook Loses to Prefetch Buffer: .ramfunc Reversal and an Honest Experiment Notebook》, we tested that moving the hot path into RAM is actually a negative optimization on F103. On the zero-wait code area, there is even less reason to move. The performance test results have reversed the board-level design, and we welcome this flow.

The four-part countermeasure from the linking phase has also been moved over. Let's take a look; it is isomorphic to bluepill:

```ld
PROVIDE(__cxa_atexit = ASSERT(0, "global destructors banned"));
PROVIDE(_Znwj = ASSERT(0, "heap new banned"));
PROVIDE(_Znwm = ASSERT(0, "heap new banned"));
PROVIDE(__cxa_throw = ASSERT(0, "exceptions banned"));
```

Let's recite the meaning of the four-part countermeasure: whoever introduces global destructors, heap new, or exceptions in the code, the build is immediately blocked at the linking stage. The length assertion of `.init_array` follows, and the global construction at runtime is also blocked. The four refusals of freestanding C++ on bare metal, we count them on this new board, and we still find the same four clean lines.

The startup code `startup.cpp` is an isomorphic version of bluepill, but it has no vendor library available. The vector table has to be written by us, the copying of `.data` and zeroing of `.bss` also have to be written by us, and even `memset` has to be provided by us (`-nostdlib` world doesn't have anyone else to prepare it for us). I'll pick out two details for you to see. The first is the filling method of the peripheral interrupt slot, where slots 16 to 47 of the vector table are all filled with `fault_handler` as a fallback. The comment says that fallback printing is better than a lockup caused by `nullptr`. If any peripheral accidentally triggers, we'll see a line `[FAULT] halted` instead of a silent crash. The second is next to the HardFault filling method, where the comment says that QEMU directly routes unmapped accesses to the BusFault slot, which is the simulator's own path. When we troubleshoot out-of-bounds access on QEMU, the first thing we should look at is the BusFault slot.

The small agreement for running demos on QEMU, let's look at `sim/qemu/run-qemu.cmake`:

```cmake
# The demo loops forever. Exit code 124 from timeout is expected, other errors are failures.

execute_process(
    COMMAND timeout ${QEMU_SECONDS} qemu-system-arm -M mps2-an385 -cpu cortex-m3
            -nographic -monitor none -serial mon:stdio -kernel ${QEMU_ELF}
    WORKING_DIRECTORY ${QEMU_ROOT}
    RESULT_VARIABLE rc
)
if(rc EQUAL 124)
    message(STATUS "(timeout - normal exit for a resident demo)")
elseif(NOT rc EQUAL 0)
    message(FATAL_ERROR "qemu exited with ${rc}")
endif()
```

The demo's main body is a dead loop, an endless loop that never ends. When the timeout is reached, it is terminated, and the exit code 124 is the timeout's own signal. The script recognizes it and we treat it as a normal ending. The `-M mps2-an385` selects the board, `-cpu cortex-m3` selects the core, `-nographic` removes the display, and the serial port is directed to our terminal, from which our output comes.

## Fixing CI Log Filtering Along the Way

While adding the second board, we also fixed log filtering in three places in `scripts/ci.sh`. Here's how the host check used to work:

```bash
-    cmake -B "$HOST_DIR" -DZEROS_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Debug >/dev/null
-    cmake --build "$HOST_DIR" -j"$NCPU" 2>&1 | grep -E 'error|warning' && fail "host build" || true
+    # logs are printed unconditionally — success or failure, full output
+    cmake -B "$HOST_DIR" -DZEROS_BUILD_TESTS=ON -DCMAKE_BUILD_TYPE=Debug
+    cmake --build "$HOST_DIR" -j"$NCPU" || fail "host build"
```

The size check had a similar line. The comment explains why it had to go: grep hid real error messages and treated plain warnings as failures. Filtering kept hundreds of lines of build output out of the log, but when a build failed it stripped away the context, leaving us with fragments. Now we print the full log on both success and failure and use the actual exit code to decide whether the build passed. That fixes the problem we pointed out in "Run for Five Seconds, Say Your Line." The third change is in the smoke test. Renode's output used to go to /dev/null, so we couldn't see anything. With that redirection gone, the demo output goes straight to the log.

## On the Machine: Build the mps2 Target, See the Heartbeat in the Serial Port

Now let's run it. The repository provides targets for both steps, building and running:

```shell
cmake -B build -DCMAKE_TOOLCHAIN_FILE=cmake/arch/arm-none-eabi.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build --target zeros-mps2-demo-heartbeat
cmake --build build --target run-mps2-heartbeat
```

The first target I ran compiled the firmware, and the linker immediately reported the memory usage:

```text
Memory region         Used Size  Region Size  %age Used
            CODE:        3928 B         4 MB      0.09%
             RAM:        2588 B         4 MB      0.06%
size report: demo-heartbeat (mps2)
   text	   data	    bss	    dec	    hex
   3440	    488	   2100	   6028	   178c
```

4MB of land, the firmware used less than 4KB, the numbers gave us enough courage. The bluepill's heartbeat reported flash 3812 and RAM 2460 in the CI's size check, and the mps2 version's 3928 and 2588 are close in scale. However, I'll be honest, my build includes Release, and the CI's version doesn't. These two sets of numbers can only be used as references for scale, and we won't do byte-by-byte comparisons.

The second target connects the build and run together: after compiling, it directly enters QEMU, simulates for five seconds, and the output is directly passed to the terminal. Let's look at the real serial port:

```text
ZerOS demo: heartbeat (mps2)
Hello! ZerOS
A heartbeat example!
Hello! ZerOS
A heartbeat example!
Hello! ZerOS
A heartbeat example!
Hello! ZerOS
A heartbeat example!
Hello! ZerOS
A heartbeat example!
Hello! ZerOS
A heartbeat example!
Hello! ZerOS
A heartbeat example!
Hello! ZerOS
A heartbeat example!
Hello! ZerOS
A heartbeat example!
Hello! ZerOS
A heartbeat example!
qemu-system-arm: terminating on signal 15 from pid 173443 (timeout)
-- (timeout - normal exit for a resident demo)
[100%] Built target run-mps2-heartbeat
```

In QEMU's serial port, the heartbeat is exactly the same as on the bluepill board. The first line of the startup banner, then the two tasks take turns speaking, and ten pairs are said in five seconds. We've counted the rhythm: the two tasks have the same priority (prio 1), each sleeps for 500ms, and after speaking, the next one takes over. The interval between each line is 500ms, and ten pairs are made in five seconds. The end is signaled by timeout's signal 15, and the script's 124 code didn't have any unexpected branches. CMake reported a normal completion, and the overall exit code of the target fell on 0.

We're also worth checking the startup ceremony. The `demo_setup.hpp` setup is the same as bluepill's, and the comment clearly states the only differences are the UART number and the main frequency:

```cpp
inline void setup(const char* name) {
    board::clock_init();  // Fixed at 25 MHz. This no-op keeps the setup sequence identical.
    board::uart0_init();
    board::register_uart_channel(); // this board talks over UART0
    log::print("\r\nZerOS demo: {}\r\n", name);
    arch::cortex_m3::install_default_testaments(); // obligations, explicitly
    arch::cortex_m3::init_time(25'000'000 / 1000);  // 1kHz tick @25MHz
}
```

On the bluepill side, the `clock_init` needs to climb the clock tree, and we have to manually configure each step of HSE into PLL, and 72MHz is configured step by step. On this QEMU, the power-on is 25MHz, and `clock_init` left an empty operation. The shape of the startup ceremony remains unchanged, but the content is reduced to a single line. The calculation of the time base follows the main frequency. We calculate 25,000,000 divided by 1000, one beat per millisecond, the same division as on the 72MHz side, but the numbers are different. The heartbeat's 500ms comes from here.

## Line-by-Line Diff: What's the Difference Between the Two main.cpp Files

The final confrontation is at the application layer. We've taken one version of the heartbeat `main.cpp` from the bluepill and one from the mps2, and we've put them together for a diff:

```diff
--- src/board/stm32f103_bluepill/example/heartbeat/main.cpp
+++ src/board/mps2_an385/example/heartbeat/main.cpp
@@ -1,7 +1,8 @@
 /**
  * @file main.cpp
  * @author CharlieChen114514 (725610365@qq.com)
- * @brief All right, your bootstrap example
+ * @brief   All right, your bootstrap example — mps2_an385/QEMU port
+ *          (与 bluepill/heartbeat 同源零改:demo_setup 同名同形)
  * @version 0.1
  * @date 2026-09-06
  *
@@ -32,7 +33,7 @@
 }

 int main() {
-    ZerOS::demo::setup("heartbeat");
+    ZerOS::demo::setup("heartbeat (mps2)");

     auto shape = ZerOS::task::named("HeartBeat").prio(1).words(64);
```

The result of the diff is only the Doxygen comment at the file header, the name string of `setup()`, and a newline added at the end of the file. The rest of the body is exactly the same: two `HeartBeatPackage` packages, the heartbeat task body, the task factory `task::named("HeartBeat").prio(1).words(64)`, two `launch` calls, and `start_scheduler`, all are still the same as before. The self-evaluation in the comments says zero changes, and we've verified it with the diff, proving that the self-evaluation didn't exaggerate. We've changed a board, changed a type of serial port, changed the memory map, and the application code didn't change a single line. This sentence was our expectation for a thin port before, and now it's a diff we've held in our hands.

## Acceptance

Let's summarize the verifiable facts of this article, totaling three, and we'll go through them one by one.

First, build and run with the three commands above. The Memory region report should show CODE 3928 and RAM 2588, with slight variations across compiler versions. `run-mps2-heartbeat` should end with signal 15 from timeout. Look for “(timeout - normal exit for a resident demo)” in the log and an overall exit code of 0 for the target. The serial output should show the banner and ten pairs of lines.

Second, compare the two `main.cpp` files line by line. Put the bluepill heartbeat `main.cpp` next to its mps2 counterpart. Only the header comments, the name passed to `setup()`, and the final newline differ. Not a single line of application logic changed.

Third, here's what we haven't verified. We checked the CMSDK UART registers only in QEMU, not on a physical MPS2+ board. For timing we counted the pairs and their cadence (ten pairs in five seconds). We didn't independently measure the accuracy of QEMU's virtual clock.

## Next Article

The second board works, so we can check off QEMU as one of our four test environments. In the next two articles we'll turn back to the kernel. First we'll extend the canary pattern across the whole stack and report a watermark showing how much stack each task used. Then we'll use tickless idle to switch the heartbeat to one-shot mode while the system sleeps and see how many interrupts we save. See you there.
