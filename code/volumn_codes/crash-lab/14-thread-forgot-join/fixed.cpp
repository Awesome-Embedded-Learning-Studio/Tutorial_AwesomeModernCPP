// 08 - std::thread 忘了 join 的修法
//
// 思路:线程对象离开作用域的时候，必须已经 join 过或者 detach 过。要么把这件事写明白，
// 要么换一个析构函数会替您做的类型。

#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

static void task(int id) {
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    std::printf("  task %d finished\n", id);
}

// 修法一:C++20 的 std::jthread，析构函数会先请求停止再 join
static void fix_jthread() {
    std::printf("fix 1: std::jthread\n");
    {
        std::jthread t(task, 1); // 作用域结束时自动 join
        std::printf("  leaving scope without join...\n");
    }
    std::printf("  jthread destroyed after its worker finished\n");
}

// 修法二:一批线程逐个 join，顺序无所谓
static void fix_join_all() {
    std::printf("fix 2: join every thread in a batch\n");
    std::vector<std::thread> pool;
    for (int i = 0; i < 3; ++i)
        pool.emplace_back(task, 10 + i);
    for (auto& t : pool)
        t.join();
    std::printf("  all %zu threads joined\n", pool.size());
}

// 修法三:确实要放手的线程，明确写出 detach，并且保证它不再碰任何会先走一步的东西
static void fix_detach_explicitly() {
    std::printf("fix 3: detach written out loud\n");
    std::thread t([] {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        std::printf("  detached worker finished before main returned\n");
    });
    t.detach();
    std::printf("  detached, t.joinable() = %s\n", t.joinable() ? "true" : "false");
    std::this_thread::sleep_for(
        std::chrono::milliseconds(60)); // 这里是在等它，生产代码要换成同步手段
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    fix_jthread();
    fix_join_all();
    fix_detach_explicitly();
    std::printf("no thread object died while joinable\n");
    return 0;
}
