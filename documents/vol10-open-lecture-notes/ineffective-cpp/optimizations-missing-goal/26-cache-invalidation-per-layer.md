---
title: 主线程更新了配置，为什么四个工作线程还读到旧值
description: 主线程把 timeout 从 42 改成 99，清空了进程缓存，也调用了 thread_cache.clear()。四个工作线程为什么还读到 42？咱们给线程缓存加上版本号，再让同一批线程读一次。
chapter: 16
order: 26
difficulty: intermediate
platform: host
reading_time_minutes: 7
tags:
  - host
  - cpp-modern
  - intermediate
  - atomic
  - memory_order
  - 并发
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "业务用完了，缓存还攥着：只加不减的 map 涨到十倍"
cpp_standard: [17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 主线程更新了配置，为什么四个工作线程还读到旧值

咱们让主线程把 `timeout` 从 42 改成 99。每个工作线程一读到 `updated` 的值是 `true` 就再读一遍 `timeout`，不用等别的线程。结果四个线程拿到的全是 42。再读一遍呢？还是 42。

笔者在更新配置的地方写了两次 `clear()`，对应的正好是进程缓存和线程缓存。您看看，哪一次没清掉咱们想清的东西？

```cpp
std::unordered_map<std::string, int> process_cache;
thread_local std::unordered_map<std::string, int> thread_cache;

void update_config(int value)
{
    std::lock_guard<std::mutex> lock(config_mutex);
    source = value;
    process_cache.clear();
    thread_cache.clear();
}
```

## 让同一批工作线程再读一次

咱们看的是 `ineffective.cpp`。上面只摘了两张表的声明和更新函数，`source` 是个初值为 42 的 `int`，`config_mutex` 是保护它和进程缓存的互斥量。笔者把两个程序共用的读写顺序放在了 `run_demo.hpp` 里，您在仓库根目录就能编译运行：

```bash
src=code/volumn_codes/ineffective-cpp/26-cache-invalidation-per-layer
g++ -std=c++17 -O2 -pthread -Wall -Wextra "$src/ineffective.cpp" -o /tmp/cache26-before
/tmp/cache26-before
```

```text
worker 0: cold=42 hot=42 after=42 again=42
worker 1: cold=42 hot=42 after=42 again=42
worker 2: cold=42 hot=42 after=42 again=42
worker 3: cold=42 hot=42 after=42 again=42
threads that saw the new value: 0 of 4
```

咱们顺着第一行读。`cold` 记的是工作线程头一次读到的值。每个工作线程自己的表都是空的，得拿到锁才能查大家共用的进程缓存。您可别把 `cold` 理解成四个线程都要读一遍 `source`。第一个拿到锁的线程从 `source` 取出 42 填到两张表里，后面三个线程就能从进程缓存里取到 42 了。

到了 `hot` 这一次，咱们连锁都不用拿了。下面是 `get_config()` 开头的几行，咱们用 `kTimeout` 表示唯一的配置项 `"timeout"`，查不到时才会接着走刚才那段加锁查表的代码：

```cpp
    auto local = thread_cache.find(kTimeout);
    if (local != thread_cache.end()) {
        return local->second;
    }
```

您可能会怀疑，工作线程是不是读得太早了？咱们让每个工作线程读完 `hot` 才给原子计数器 `ready` 加一。等 `ready` 的值到了 4，主线程才会调用咱们开头看到的 `update_config(99)`。等它返回了，主线程再用 `release` 把原子标志 `updated` 的值设成 `true`，通知大家配置已经改好了。

咱们让工作线程用 `acquire` 读 `updated`。只有读到了主线程写进去的 `true`，工作线程才会接着读后两列的值 `after` 和 `again`。所以咱们可以确定，后两次读的时候主线程已经改完了配置。<RefLink :id="1" preview="C++17 草案：读到发布的值时，两个线程如何同步" />

## 主线程清的是哪张表

您不妨在主线程调用 `thread_cache.clear()` 之前看看 `thread_cache.size()`。它的值本来就是 0，咱们压根儿没让主线程调过 `get_config()`。四个工作线程明明都存了 42，主线程怎么一条记录也找不到？

::: details C++17 草案里对 thread_local 的说明

咱们看 N4659 里讲线程存储期的原文，尤其是最后的 `current thread`。<RefLink :id="2" preview="C++17 草案：用变量名访问的是当前线程的对象" />

```text
There is a distinct object or reference per thread, and use of the declared name
refers to the entity associated with the current thread.
```

:::

因为咱们给 `thread_cache` 加了 `thread_local`，每个线程各有一张自己的表。咱们在主线程里写下 `thread_cache` 这个名字，指的就是主线程自己的表。进程缓存确实清空了，可四个工作线程各自的表里都还留着 42。您再看上面那个 `return`，工作线程从这儿就返回了，哪有机会发现进程缓存已经空了呢？

::: warning 给共享表加锁，也清不到别的线程的副本

咱们不能因为主线程要等 `ready`，就把查进程缓存时的锁删掉。`ready` 管不到工作线程之间查表的顺序。要是一个线程正往共享的表里插入记录，另一个线程同时去查就有数据竞争的风险。所以咱们用同一把锁保护进程缓存的查找、插入和清空，也用它保护配置源的读写。<RefLink :id="3" preview="C++17 草案：同一互斥量上的解锁和加锁" />
:::

## 让工作线程自己查版本号

咱们在 `fixed.cpp` 里只保留了线程缓存。您要是光删掉进程缓存，那个提前返回的分支可还在。所以笔者给 `return` 加了个条件，要求本地副本的版本号和主线程公布的一致。

咱们仍然只管 `timeout` 这一项，用一个 `Config` 保存它的值 `int value` 和版本号 `std::uint64_t version`。配置源 `source` 的初值是 `{42, 0}`，线程缓存里存的也是 `Config`。咱们另外用原子变量 `published_version` 公布版本号，它的初值也就跟着 `source.version` 取了 0。下面笔者只摘出两个读写函数，类型和变量声明、头文件以及 `main()` 都省了。

```cpp
void update_config(int value)
{
    std::lock_guard<std::mutex> lock(config_mutex);
    source.value = value;
    ++source.version;
    published_version.store(source.version, std::memory_order_release);
}

int get_config()
{
    auto local = thread_cache.find(kTimeout);
    auto now = published_version.load(std::memory_order_acquire);
    if (local != thread_cache.end() && local->second.version == now) {
        return local->second.value;
    }

    // 等锁期间可能又有更新，不能拿锁外读到的 now 给新值标版本。
    std::lock_guard<std::mutex> lock(config_mutex);
    thread_cache[kTimeout] = source;
    return source.value;
}
```

咱们跟着一个工作线程走到 `after`。它手里还留着第 0 版的 42。主线程公布了第 1 版，随后才发出更新完成的通知，所以工作线程收到通知再查版本号，就不能读到第 0 版了。<RefLink :id="4" preview="C++17 草案：原子写先于原子读时，读能取到哪些值" />

这回咱们进不了提前返回的分支了。工作线程拿到锁以后复制的是整个 `source`，于是本地缓存里就有了 `{99, 1}`。等咱们读 `again` 时，两边的版本号都是 1，直接返回本地的 99。

既然版本号已经用上了 `release` 和 `acquire`，咱们读 `source` 还要拿锁吗？您让主线程再改一次配置就明白了。工作线程刚读到了版本号 1，主线程就开始写第 2 版的值。要是工作线程不拿锁就去读共享的 `source.value`，咱们靠第 1 版的发布可管不到后面那次写入。两个线程读写同一个普通的 `int`，没有别的同步措施就会发生数据竞争，程序的行为也就未定义了。<RefLink :id="5" preview="C++17 草案：数据竞争与未定义行为" />

所以咱们只用锁外读到的 `now` 判断能不能用本地副本。等工作线程拿到了锁，源可能已经是第 2 版了，咱们就连值带版本一起取第 2 版。

如果您让读取和更新同时进行，工作线程也可能在新版本公布前就命中了旧副本。咱们这次要求读到 99 的前提，是工作线程已经收到了更新完成的通知，而且主线程没再改过配置。

## 再跑一遍

咱们还在仓库根目录用相同的编译选项跑一下 `fixed.cpp`：

```bash
src=code/volumn_codes/ineffective-cpp/26-cache-invalidation-per-layer
g++ -std=c++17 -O2 -pthread -Wall -Wextra "$src/fixed.cpp" -o /tmp/cache26-after
/tmp/cache26-after
```

```text
worker 0: cold=42 hot=42 after=99 again=99
worker 1: cold=42 hot=42 after=99 again=99
worker 2: cold=42 hot=42 after=99 again=99
worker 3: cold=42 hot=42 after=99 again=99
threads that saw the new value: 4 of 4
```

笔者用 GCC 16.2.1 把两个程序各跑了 100 遍。您看到的最后一行只统计 `after`，程序还会逐个核对四列的值。咱们在原例里特意把更新后的预期值写成了 42，所以它返回 0 表示成功复现了问题。而在修正版里，咱们要求后两列都是 99 才算通过。

您要是把原例里的工作线程换掉再读呢？笔者试着在 `run_demo(42)` 返回后又启动了一个工作线程，结果它头一次就读到了 99。新线程自己的表本来就是空的，主线程又清空了进程缓存，它只能从 `source` 里取更新后的值。所以咱们得让更新前存过 42 的工作线程留下来再读，才能检查它们手里的旧副本有没有失效。

<ReferenceCard title="参考资料 · C++17 工作草案 N4659">
  <ReferenceItem :id="1" title="Order and consistency" chapter="§32.4 ¶2" url="https://timsong-cpp.github.io/cppwp/n4659/atomics.order#2" />
  <ReferenceItem :id="2" title="Thread storage duration" chapter="§6.7.2 ¶1" url="https://timsong-cpp.github.io/cppwp/n4659/basic.stc.thread#1" />
  <ReferenceItem :id="3" title="Mutex types" chapter="§33.4.3.2 ¶25" url="https://timsong-cpp.github.io/cppwp/n4659/thread.mutex.requirements.mutex#25" />
  <ReferenceItem :id="4" title="Data races: write-read coherence" chapter="§4.7.1 ¶17" url="https://timsong-cpp.github.io/cppwp/n4659/intro.races#17" />
  <ReferenceItem :id="5" title="Data races" chapter="§4.7.1 ¶20" url="https://timsong-cpp.github.io/cppwp/n4659/intro.races#20" />
</ReferenceCard>
