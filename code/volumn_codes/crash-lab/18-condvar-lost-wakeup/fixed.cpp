// 崩溃实验室 18 的修法
//
// 带谓词的 wait：wait(lk, [] { return ready; }) 进去先查谓词，ready 已经是 true 就不等，
// 这样 notify 发在 wait 之前也不会丢。谓词里的 ready 要在同一把锁下面改。

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <thread>

std::mutex m;
std::condition_variable cv;
bool ready = false;

void waiter() {
    std::unique_lock<std::mutex> lk(m);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    cv.wait(lk, [] { return ready; }); // 带谓词
    std::printf("waiter: woke up, ready=%d\n", ready);
}

int main() {
    std::thread t(waiter);
    {
        std::lock_guard<std::mutex> lk(m);
        ready = true;
    }
    std::printf("main: notifying\n");
    cv.notify_one();
    t.join();
    std::printf("main: done\n");
    return 0;
}
