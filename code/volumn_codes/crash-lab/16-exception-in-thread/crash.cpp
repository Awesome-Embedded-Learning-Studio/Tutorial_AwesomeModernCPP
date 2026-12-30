// 崩溃实验室 17 - 线程函数里抛了异常
//
// 主线程用 try/catch 包着 thread 的构造和 join，以为能接住。
// 接不住:异常是在另一个线程的栈上抛的，主线程的 catch 在它自己的栈上，
// 两个栈没关系。thread 的构造函数把函数包了一层，异常从那层里冒出来没人接，
// std::terminate 被调，遗言是 terminate called after throwing。
//
// 退出码 134，SIGABRT。

#include <cstdio>
#include <stdexcept>
#include <thread>

void worker() {
    throw std::runtime_error("from worker");
}

int main() {
    try {
        std::thread t(worker);
        t.join();
    } catch (const std::exception& e) {
        std::printf("caught: %s\n", e.what());
    }
    std::printf("after\n");
    return 0;
}
