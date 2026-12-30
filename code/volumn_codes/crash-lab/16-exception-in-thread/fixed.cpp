// 崩溃实验室 17 的修法
//
// 异常要在它抛出的那个线程里接住，再想办法把结果带回主线程。
// 常见做法:worker 里 try/catch，把 exception_ptr 存进一个 promise，
// 主线程从 future.get() 拿，那边会重新抛同一个异常。

#include <cstdio>
#include <exception>
#include <future>
#include <stdexcept>

void worker(std::promise<void> p) {
    try {
        throw std::runtime_error("from worker");
        p.set_value();
    } catch (...) {
        p.set_exception(std::current_exception()); // 在 worker 线程里接住，存起来
    }
}

int main() {
    std::promise<void> p;
    std::future<void> f = p.get_future();
    std::thread t(worker, std::move(p));
    try {
        f.get(); // 主线程在这边重新抛
    } catch (const std::exception& e) {
        std::printf("caught: %s\n", e.what());
    }
    t.join();
    std::printf("after\n");
    return 0;
}
