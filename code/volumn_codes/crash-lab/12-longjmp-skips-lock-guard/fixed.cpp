// 崩溃实验室 15 的修法
//
// 不用 longjmp 跨过有析构的对象。要提前退出就用异常或者返回值,
// 析构函数会正常跑,锁也就放了。

#include <chrono>
#include <cstdio>
#include <mutex>
#include <stdexcept>
#include <thread>

std::mutex m;

void worker() {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    std::printf("worker: try lock\n");
    m.lock();
    std::printf("worker: got lock\n");
    m.unlock();
}

void risky() {
    std::lock_guard<std::mutex> g(m);
    std::printf("risky: locked, throwing\n");
    throw std::runtime_error("early exit"); // 异常展开会跑 g 的析构,锁放了
}

int main() {
    std::thread t(worker);
    try {
        risky();
    } catch (const std::runtime_error&) {
        std::printf("main: caught, lock released by ~lock_guard\n");
    }
    t.join();
    std::printf("main: done\n");
    return 0;
}
