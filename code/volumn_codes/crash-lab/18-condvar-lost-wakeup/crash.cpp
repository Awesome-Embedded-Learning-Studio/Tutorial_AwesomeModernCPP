// 崩溃实验室 18 - 条件变量丢了唤醒
//
// waiter 线程拿到锁后先睡 100 毫秒再 wait，主线程在这 100 毫秒里就把 notify_one 发出去了。
// 没有谓词的 wait 只认「wait 之后来的 notify」，之前发的那次它看不见，永远等下去。
// 退出码 124 是 timeout 杀的。
//
// 要稳定复现「丢唤醒」，得让 notify 跑在 wait 前面。真实项目里这个先后是调度器定的，
// 咱们用 sleep 把它钉死，probe.cpp 里有不钉的版本，看它是不是每次都丢。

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
    std::this_thread::sleep_for(std::chrono::milliseconds(100)); // 给主线程时间先 notify
    cv.wait(lk);                                                 // 没有谓词
    std::printf("waiter: woke up\n");
}

int main() {
    std::thread t(waiter);
    {
        std::lock_guard<std::mutex> lk(m);
        ready = true;
    }
    std::printf("main: notifying\n");
    cv.notify_one(); // 发在 wait 之前，丢了
    t.join();
    std::printf("main: done\n");
    return 0;
}
