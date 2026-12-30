// 崩溃实验室 18 的对照:不钉时序，让调度器决定 notify 和 wait 谁先
//
// ./probe n   跑 n 次，每次起一个 waiter 线程立刻 notify，数有几次卡死
//
// 退出码 0 代表 n 次都活着，卡死的那次会被 timeout 杀掉。

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>

int main(int argc, char** argv) {
    int n = argc > 1 ? std::atoi(argv[1]) : 100;
    for (int i = 0; i < n; ++i) {
        std::mutex m;
        std::condition_variable cv;
        bool ready = false;
        std::thread t([&] {
            std::unique_lock<std::mutex> lk(m);
            cv.wait(lk); // 没有谓词
            ready = true;
        });
        {
            std::lock_guard<std::mutex> lk(m);
        }
        cv.notify_one(); // 和 waiter 进 wait 的先后由调度器定
        t.join();
        if (!ready)
            std::printf("run %d: lost wakeup\n", i);
    }
    std::printf("%d runs done\n", n);
    return 0;
}
