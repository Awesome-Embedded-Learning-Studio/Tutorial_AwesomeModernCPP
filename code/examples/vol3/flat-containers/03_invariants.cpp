// 03-why-lookup-is-fast 的示例：验证 flat_map 两条数组的三条不变量

#include <cstdio>
#include <flat_map>

int main() {
    std::flat_map<int, int> flat{{1, 10}, {2, 20}, {3, 30}};
    std::printf("键容器   data=%p size=%zu\n", (void*)flat.keys().data(), flat.keys().size());
    std::printf("值容器   data=%p size=%zu\n", (void*)flat.values().data(), flat.values().size());
    for (std::size_t o = 0; o < flat.keys().size(); ++o)
        std::printf("偏移 %zu：键 %d 值 %d\n", o, flat.keys()[o], flat.values()[o]);
}
