// 崩溃实验室 15 - longjmp 跳过了 lock_guard 的析构
//
// risky() 拿了锁,在 lock_guard 还活着的时候 longjmp 跳回 main。
// C++ 保证 longjmp 不会跳过有析构的局部对象吗?不保证,这是未定义行为。
// g++ 的实作是直接跳,g 的析构函数没跑,锁没放。
// 另一个线程 worker 此后再来加锁,永远等不到。
//
// 退出码 124 是 timeout 杀的,程序自己不会退出。

#include <chrono>
#include <csetjmp>
#include <cstdio>
#include <mutex>
#include <thread>

std::mutex m;
std::jmp_buf env;

void worker() {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    std::printf("worker: try lock\n");
    m.lock();
    std::printf("worker: got lock\n");
    m.unlock();
}

void risky() {
    std::lock_guard<std::mutex> g(m);
    std::printf("risky: locked, jumping\n");
    std::longjmp(env, 1);
}

int main() {
    std::thread t(worker);
    if (setjmp(env) == 0)
        risky();
    std::printf("main: back from longjmp, waiting worker\n");
    t.join();
    std::printf("main: done\n");
    return 0;
}
