---
title: "notify 来早了，wait 没听见:条件变量丢了唤醒"
description: "waiter 线程拿到锁后先睡 100 毫秒再 wait，主线程在这 100 毫秒里就把 notify_one 发出去了。没有谓词的 wait 只认 wait 之后来的 notify，之前发的它看不见，永远等下去，退出码 124 是 timeout 杀的。GDB 里两个线程都卡在系统调用上的等待，一个等条件变量，一个等 join。治本是带谓词的 wait，进去先查条件，notify 来早了也接得住。"
chapter: 15
order: 18
difficulty: intermediate
platform: host
reading_time_minutes: 13
tags:
  - host
  - cpp-modern
  - intermediate
  - 并发
  - 调试
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "一个没人管的线程，把整个进程带走了:std::thread 忘了 join"
  - "引用计数是原子的，可它护不住两个指针:shared_ptr 的数据竞争"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# notify 来早了，wait 没听见:条件变量丢了唤醒

## 写给谁看的

这一案咱们看的是条件变量的丢唤醒，而丢的过程安静得吓人。您写过 std::condition_variable，多半用过不带谓词的 wait，平时跑得好好的，可时序一变它就出事了。notify 发早了，waiter 线程就听不见了，它和主线程各等各的，整个程序也就吊死在原地，退出码 124 还是外头的 timeout 命令给的。您只要装好 g++ 和 GDB，就能跟着咱们把案子从头看到尾。

教材里的示例多半是一个线程 wait，另一个线程把条件改了就 notify，顺序碰巧对了，您就没见过它出事，也就把 wait 当成了天生可靠的东西。可 notify 和 wait 谁早谁晚是没人管的，时序变了唤醒就丢了。读完了 GDB、probe 和修法三节，您能说出唤醒为什么丢了，能在 GDB 里认出两个线程各等的是什么，也能把治本的改法写出来。

## 怎么走到这一步

案子的现场在 crash.cpp 里，下面贴的是它的要紧部分，咱们把开头的 8 行注释、一个空行和 5 个 include 省了，留下的正是会出事的骨架，您看清 crash.cpp 的骨架就够了。

```cpp
std::mutex m;
std::condition_variable cv;
bool ready = false;

void waiter() {
    std::unique_lock<std::mutex> lk(m);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));   // 给主线程时间先 notify
    cv.wait(lk);                                                    // 没有谓词
    std::printf("waiter: woke up\n");
}

int main() {
    std::thread t(waiter);
    { std::lock_guard<std::mutex> lk(m); ready = true; }
    std::printf("main: notifying\n");
    cv.notify_one();                                                // 发在 wait 之前，丢了
    t.join();
    std::printf("main: done\n");
    return 0;
}
```

配套的代码在 code/volumn_codes/crash-lab/18-condvar-lost-wakeup/ 里，您进去能找到 crash.cpp、fixed.cpp、probe.cpp 三个源文件和一个 CMakeLists.txt，出事的是 crash.cpp，改好的叫 fixed.cpp，probe.cpp 咱们不固定时序，把 notify 和 wait 的次序交给调度器定，咱们拿它来看这样丢不丢。咱们要看的是 crash.cpp，拿 g++ -pthread crash.cpp -o crash 这一行就能编出可执行文件了，-pthread 是不能省的，另两个文件留到后头的章节再看。

编好了就轮到跑，咱们给它套上 timeout 3，执行的命令就是 timeout 3 ./crash，屏幕上就什么都不出。程序其实干了活，可 stdout 是全缓冲的，main: notifying 早就写进了缓冲区，timeout 把进程杀掉的时候缓冲还没刷出去，内容就跟着没了。您想看到现场，就得在前头加个 stdbuf -o0 把全缓冲给关掉了，输出就实时了。

```text
main: notifying
```

一行 main: notifying 打出来了，然后就卡死在那儿不动了，您就再等不到 waiter: woke up 和 main: done 这两行了，三秒一到 timeout 就把进程杀了，您用 echo $? 一查，退出码也就落在了 124，程序自己倒是始终没退。咱们下一节就进代码里，把吊死的根因找出来。

## GDB 看两个线程各等什么

咱们把要跑的 gdb 命令写进一个文件 cmds.gdb，让 gdb 拿着写好的命令当父进程，程序就由它带起来了，用的命令是 `gdb -batch -x cmds.gdb ./crash`。程序跑起来了之后，咱们得把 SIGINT 发给 crash 进程，gdb 拦到信号就停下来跑咱们的命令。要是发给了 gdb 自己，它就挂住了，而 crash（inferior，就是 gdb 正在调试的那个程序）照样跑，`thread apply all bt` 就能把每个线程的栈都打出来了。

waiter 线程（Thread 2）的栈是这样的，咱们只贴到 #4，#5 往下其实还有帧，就不贴了，因为看它等在哪儿已经够了：

```text
#0  0x00007ffff78a0ac2 in ?? () from /usr/lib/libc.so.6
#1  0x00007ffff7894e59 in ?? () from /usr/lib/libc.so.6
#2  0x00007ffff78976cc in pthread_cond_wait () from /usr/lib/libc.so.6
#3  0x00007ffff7cdf971 in std::condition_variable::wait(std::unique_lock<std::mutex>&) () from /usr/lib/libstdc++.so.6
#4  0x00005555555552b3 in waiter () at crash.cpp:23
```

咱们看 #3，它落在了 `std::condition_variable::wait` 里，往下调进了 libc 的 `pthread_cond_wait`，那也就是 #2 那一帧的了。咱们源码里的 crash.cpp:23 正是 `cv.wait(lk);` 这一句，所以 waiter 线程就卡在条件变量的等待里，到现在也还没醒过来的。#0 和 #1 是解不出名字的帧，只剩地址了，两个线程的 #0 还是同一个 libc 地址，咱们拿 `x/i $pc` 看当前指令是什么，看到的是 `ret`。

咱们再来看主线程（Thread 1）的栈：

```text
#0  0x00007ffff78a0ac2 in ?? () from /usr/lib/libc.so.6
#1  0x00007ffff7894e59 in ?? () from /usr/lib/libc.so.6
#2  0x00007ffff789a06d in ?? () from /usr/lib/libc.so.6
#3  0x00007ffff7cea8e4 in std::thread::join() () from /usr/lib/libstdc++.so.6
#4  0x0000555555555399 in main () at crash.cpp:32
```

主线程这边 #3 落在了 `std::thread::join` 里，咱们源码里的 crash.cpp:32 正是 `t.join();` 这一句，所以主线程就停在 join 上，等的就是 waiter 线程退出，它自己没跑别的。这边的 #0 到 #2 都是解不出名字的 libc 帧。

输出里已经有 `main: notifying` 了，所以主线程的 `notify_one`（第 31 行）已经执行完了，不过 waiter 那时候还在 sleep，偏偏还没进 wait，notify 就落了空。咱们把两边的栈放到一起看，一边等的是通知，一边等的是线程退出，而谁也没等到谁，程序就卡在这个状态了。咱们另用 strace 看了一眼，它是看程序调了哪些系统调用的工具，主线程和 waiter 线程就都停在了 `FUTEX_WAIT_BITSET` 上，而这个 futex 是 Linux 内核给锁和条件变量用的等待机制。

## probe：不固定时序，丢不丢由调度器定

crash.cpp 的复现，靠的是咱们把两个线程的出场顺序给写定了。您可能想问它换个跑法还丢不丢。所以咱们又写了 probe.cpp，这回的时序什么都不固定，咱们每轮循环起一个 waiter 线程，而主线程跟着就 notify，谁赶在谁前面的事，咱们就让调度器当场决定。

```cpp
for (int i = 0; i < n; ++i) {
    std::mutex m;
    std::condition_variable cv;
    bool ready = false;
    std::thread t([&] {
        std::unique_lock<std::mutex> lk(m);
        cv.wait(lk);                    // 没有谓词
        ready = true;
    });
    { std::lock_guard<std::mutex> lk(m); }
    cv.notify_one();                    // 和 waiter 进 wait 的先后由调度器定
    t.join();
    if (!ready) std::printf("run %d: lost wakeup\n", i);
}
```

结果比咱们想的还干脆。咱们把 `./probe 100` 连跑了三遍，`./probe 1000` 又跑了一遍，四遍全都停在了退出码 124 上，而 stdout 一行都没打出来。所以时序不固定，唤醒照样丢了。至于丢在了第几轮，这四遍是说不清的，probe.cpp 里打 `run N: lost wakeup` 的那行 printf 写在 join 后面，丢了的轮次卡在 join 上根本走不到它，没丢的轮次 ready 已经是 true 也不打，而咱们采证据的时候把`一行没出`读成了`第一轮就丢`，那是咱们读错了。

咱们也把假唤醒单独交代一下。标准允许 wait 在没人叫它的情况下自己返回，这就是所谓的假唤醒（spurious wakeup）。假唤醒和丢唤醒是咱们得分清的两码事，不过两边都牵扯谓词，而谓词就是您交给 wait 的那个判断条件，它返回 true 的时候，wait 就当条件已经成立了。采证据的时候，gdb 采样的第一次尝试就赶上过一回，waiter 线程从没有谓词的 wait 里自己醒了，然后程序就正常跑完了。可咱们后来裸跑了 10 遍，出来的退出码全是 124，一回假醒都没让咱们见着。所以`没谓词的 wait 在这套时序下必丢唤醒`这个说法，咱们实测下来是站得住的，假唤醒是标准明文允许的一种醒来方式，下一节引 （8.3） 时您会看到，只不过咱们这回没踩到它罢了。

## 编译器为什么没拦，标准怎么说的

这么明摆着的丢唤醒，两家编译器都没吭声提醒咱们。咱们拿 `-Wall -Wextra` 把三个文件都编了一遍（g++ 16.2.1 和 clang++ 23.1.7），两个编译器的输出里连一条警告都没有。这不算奇怪的事，notify 和 wait 谁赶在谁前面的问题，是运行期才定下来的，编译器眼里就看见两个独立的调用，它没法替您算出调度器会怎么排。

至于标准那边的说法，咱们查的是 `[thread.condition.condvar]`，草案是咱们从 eel.is 抓下来的，抓的日期是 2026-12-27。notify_one 的 Effects 写着 `If any threads are blocked waiting for *this, unblocks one of those threads.`，也就是它只解除已经在等的线程，没在等的线程，它是够不着的。

wait(lock) 的 Effects 分三小点。`(8.1) Atomically calls lock.unlock() and blocks on *this.` 说的是放掉锁之后就挂到 *this 上。`(8.2) When unblocked, calls lock.lock() (possibly blocking on the lock), then returns.` 说的是醒了以后重新拿锁，拿到了才返回。`(8.3) The function will unblock when signaled by a call to notify_one() or a call to notify_all(), or spuriously.` 说的是从阻塞里醒过来只认三种时机，被 notify_one 叫醒的算一种，被 notify_all 叫醒的算一种，剩下的就是假醒。您对着 （8.3） 数一数，里面没有`在我挂起之前有人 notify 过`的位置，所以 notify 偏偏赶在 waiter 线程挂起之前发了，无谓词的 wait 对它没有记忆，三个条件咱们一个都够不上，就一直等下去了。

带谓词的版本在 （13） 里写得直白，`Equivalent to: while (!pred()) wait(lock);`，进去的头一件事就是查一遍条件，条件成立的时候它就不进 wait，不成立的时候才挂起，醒了再查。所以 notify 来得早也不怕，ready 在 waiter 线程挂起之前就已经是 true 了，它压根进不了阻塞。这里咱们得照实说一句，这版草案里没有一段 Note 明说无谓词的 wait 会丢唤醒，`必丢`是咱们按 （8.3） 和 （13） 推出来的读法，文章里就得按咱们的读法来写，不能把咱们推测的东西说成原文。

## 修法：带谓词的 wait

修法本身倒是不复杂，咱们把判断交给 wait 自己去管就行了。fixed.cpp 里的 waiter 函数是这样的：

```cpp
void waiter() {
    std::unique_lock<std::mutex> lk(m);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    cv.wait(lk, [] { return ready; });                              // 带谓词
    std::printf("waiter: woke up, ready=%d\n", ready);
}
```

`cv.wait(lk, [] { return ready; })` 一进去就会替咱们查一遍 pred，咱们这版里 ready 已经是 true 了，所以 waiter 线程根本进不了阻塞，直接就往下走了。主线程的 notify 来得再早，早到 waiter 线程还没挂起来的时候也没关系，它回头一查的时候，发现条件已经成立了，所以照样接得住。假醒咱们也不怕，因为醒了它会再查一遍，条件不成立它就回去接着等好了，这正是 （13） 里那个 while 循环的意思。

咱们这边跑起来，输出的就是三行，退完了以后退出码是 0：

```text
main: notifying
waiter: woke up, ready=1
main: done
```

还有一处您得留神。谓词里读的 ready，还有主线程改的 ready，都得放在同一把锁的底下。改的一方拿着锁改，查的一方拿着同一把锁查，这样查出来的值才可信，不然就是咱们常说的数据竞争，行为没了保障，等待写得再对也白搭了。

## 这一案带走了什么

咱们回头看看，当初写 crash.cpp 的时候想要的东西不复杂，等一个条件成立了再接着干活。咱们手边的工具就是 condition_variable，可 notify 和 wait 谁在前谁在后的问题，咱们写的代码就没管。notify_one 只叫醒已经在等的 waiter 线程，没在等的，它就不管了。notify 来得比 wait 早的时候，无谓词的 wait 等的就是一个永远不会再来的信号。所以您得把 notify 看清楚，它可不是存了数的信号灯，它就是喊一声的事儿，喊的时候没人在听，这一声就散了。

您容易犯的错，是以为 notify 发一次就记一次的，发过了就丢不了。waiter 线程还没进 wait 的话，这一次 notify 就白发了。所以咱们写 wait 的时候就把谓词也一起写了，假醒和早到的 notify 都挡得住，具体怎么挡的，前头讲修法的时候写过了。

## 参考

- [std::condition_variable::wait - cppreference.com](https://en.cppreference.com/w/cpp/thread/condition_variable/wait) 讲了 wait 各个重载的行为，带谓词的版本也在里面。
- [C++ 标准草案 thread.condition.condvar](https://eel.is/c++draft/thread.condition.condvar) 标准原文就在这里，wait 的语义和假唤醒的许可都写在这节。
