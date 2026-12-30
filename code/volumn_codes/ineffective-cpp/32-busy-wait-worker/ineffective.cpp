// Ineffective C++ 32 - 没有任务的时候，工作线程还在 100% 占 CPU
//
// 写这段代码的人写了一个工作线程，用 while(!stop) 一直转，
// 每一圈看一眼任务队列有没有东西。没任务的时候它也一直转，2 秒吃了 2 秒的 CPU。
// 条件变量版没任务就睡，2 秒吃了 1 毫秒 CPU。
// 忙等的代价不只是电:它占着一个核，别的线程少一个核，笔记本风扇转，服务器多收钱。
//
// 用法: ./ineffective   (工作线程空转 2 秒，打印线程的 CPU 时间)

#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>

#ifdef __linux__
#    include <sys/resource.h>
#    include <sys/time.h>
#endif

std::atomic<bool> stop{false};
std::atomic<int> tasks{0};

void spin_worker() {
    while (!stop.load(std::memory_order_relaxed)) { // 没任务也一直转
        if (tasks.load() > 0)
            tasks--;
    }
}

int main() {
    constexpr int SEC = 2;
    auto t0 = std::chrono::steady_clock::now();
    std::thread t(spin_worker);
    std::this_thread::sleep_for(std::chrono::seconds(SEC));
    stop = true;
    t.join();
    auto t1 = std::chrono::steady_clock::now();

    long long wall = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
#ifdef __linux__
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    long long cpu_ms = ru.ru_utime.tv_sec * 1000 + ru.ru_utime.tv_usec / 1000;
    std::printf("spin worker: thread CPU %lld ms in %lld ms wall (%.0f%%)\n", cpu_ms, wall,
                100.0 * cpu_ms / wall);
#else
    std::printf("spin worker: wall %lld ms (CPU time needs Linux)\n", wall);
#endif
    return 0;
}
