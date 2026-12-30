// 08 - std::thread 建好之后忘了 join
//
// 崩溃诱因:一个仍然 joinable 的 std::thread 对象离开作用域。标准规定它的析构函数
// 在这种情况下调用 std::terminate()，进程被 abort。
//
// 用法: ./crash forgot   作用域结束前既没 join 也没 detach(默认)
//       ./crash join     作用域结束前 join 了
//       ./crash detach   作用域结束前 detach 了
//       ./crash empty    默认构造的 std::thread，没有关联线程

#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

static void worker(const std::string& name) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    std::printf("  worker %s finished\n", name.c_str());
}

static void run_forgot() {
    std::printf("creating a std::thread\n");
    {
        std::thread t(worker, "forgot"); // 构造之后 joinable() 为 true
        std::printf("t.joinable() = %s, leaving scope without join or detach...\n",
                    t.joinable() ? "true" : "false");
        // 【崩溃点】t 离开作用域，析构函数看到自己仍然 joinable，调用 std::terminate()
    }
    std::printf("unreachable\n");
}

static void run_join() {
    std::printf("creating a std::thread\n");
    {
        std::thread t(worker, "join");
        t.join(); // 等它跑完，joinable() 变成 false
    }
    std::printf("joined thread destroyed without a word\n");
}

static void run_detach() {
    std::printf("creating a std::thread\n");
    {
        std::thread t(worker, "detach");
        t.detach(); // 放手，线程继续在后台跑，t 不再代表它
        std::printf("detached, t.joinable() = %s\n", t.joinable() ? "true" : "false");
    }
    std::printf("detached thread object destroyed without a word\n");
    // 线程还在后台。main 紧接着返回，进程一退出它就被硬生生带走，那行 finished 多半看不到。
}

static void run_empty() {
    std::printf("creating an empty std::thread\n");
    {
        std::thread t; // 没有关联任何线程，joinable() 为 false
        std::printf("t.joinable() = %s, leaving scope...\n", t.joinable() ? "true" : "false");
    }
    std::printf("empty thread destroyed without a word\n");
}

int main(int argc, char** argv) {
    // 禁用 stdout 缓冲，崩溃前的输出才能看到
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const char* mode = argc > 1 ? argv[1] : "forgot";
    if (std::strcmp(mode, "join") == 0) {
        run_join();
    } else if (std::strcmp(mode, "detach") == 0) {
        run_detach();
    } else if (std::strcmp(mode, "empty") == 0) {
        run_empty();
    } else {
        run_forgot();
    }
    return 0;
}
