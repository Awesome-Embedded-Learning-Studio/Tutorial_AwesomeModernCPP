// Ineffective C++ 32 的修法
//
// 条件变量，没任务就睡，有任务才醒。

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <thread>

#ifdef __linux__
#    include <sys/resource.h>
#    include <sys/time.h>
#endif

std::mutex m;
std::condition_variable cv;
int pending = 0;
bool stop = false;

void cv_worker() {
    std::unique_lock<std::mutex> lk(m);
    while (!stop) {
        cv.wait(lk, [] { return stop || pending > 0; }); // 没任务就睡
        while (pending > 0)
            --pending;
    }
}

int main() {
    constexpr int SEC = 2;
    auto t0 = std::chrono::steady_clock::now();
    std::thread t(cv_worker);
    std::this_thread::sleep_for(std::chrono::seconds(SEC));
    {
        std::lock_guard<std::mutex> lk(m);
        stop = true;
    }
    cv.notify_one();
    t.join();
    auto t1 = std::chrono::steady_clock::now();

    long long wall = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
#ifdef __linux__
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    long long cpu_ms = ru.ru_utime.tv_sec * 1000 + ru.ru_utime.tv_usec / 1000;
    std::printf("cv worker: thread CPU %lld ms in %lld ms wall (%.0f%%)\n", cpu_ms, wall,
                100.0 * cpu_ms / wall);
#else
    std::printf("cv worker: wall %lld ms (CPU time needs Linux)\n", wall);
#endif
    return 0;
}
