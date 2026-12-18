// 02-why-flat-containers 的示例：打印 map 和 flat_map 里每个值的地址

#include <cstdio>
#include <flat_map>
#include <map>

int main() {
    std::map<int, int> tree{{1, 10}, {2, 20}, {3, 30}};
    std::flat_map<int, int> flat{{1, 10}, {2, 20}, {3, 30}};

    for (auto& [k, v] : tree)
        std::printf("map      key=%d 值的地址=%p\n", k, (void*)&v);
    for (auto kv : flat)
        std::printf("flat_map key=%d 值的地址=%p\n", kv.first, (void*)&kv.second);
    std::printf("flat_map 键数组首地址=%p 值数组首地址=%p\n", (void*)flat.keys().data(),
                (void*)flat.values().data());
}
