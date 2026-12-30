// 崩溃实验室 17 的对照:同一份 worker，直接调和放进线程里调有什么不同
#include <cstring>
//
// ./probe direct   主线程直接调 worker()，catch 接得住
// ./probe thread   放进 std::thread 调，catch 接不住，terminate
//
// 还有 detach 的对照:/probe detach，线程一 detach 主线程就 return，
// 进程退出时线程还没跑完，可能什么都不打就退，也可能 terminate。

#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <thread>

void worker() {
    throw std::runtime_error("from worker");
}

int main(int argc, char** argv) {
    const char* mode = argc > 1 ? argv[1] : "direct";
    try {
        if (std::strcmp(mode, "thread") == 0) {
            std::thread t(worker);
            t.join();
        } else if (std::strcmp(mode, "detach") == 0) {
            std::thread t([] {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                throw std::runtime_error("late");
            });
            t.detach();
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            return 0;
        } else {
            worker();
        }
    } catch (const std::exception& e) {
        std::printf("caught: %s\n", e.what());
    }
    std::printf("after\n");
    return 0;
}
