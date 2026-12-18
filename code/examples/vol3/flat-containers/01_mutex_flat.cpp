// 01-history-of-flat-containers 的示例：把 mutex 存进 map，能编能跑

#include <flat_map>
#include <mutex>

int main() {
    std::flat_map<int, std::mutex> locks;
    locks.try_emplace(1);
    return locks.size() == 1 ? 0 : 1;
}
