// 04-why-insert-is-slow 的示例：插入一个键，看后面的值地址挪了没有

#include <cstdio>
#include <flat_map>

int main() {
    std::flat_map<int, int> flat{{1, 10}, {2, 20}, {4, 40}};

    int* addr4 = &flat.at(4);
    std::printf("插入前：值数组首地址=%p capacity=%zu，key 4 的值地址=%p\n",
                (void*)flat.values().data(), flat.values().capacity(), (void*)addr4);

    flat.insert({3, 30});

    std::printf("插入后：值数组首地址=%p，key 4 的值地址=%p\n", (void*)flat.values().data(),
                (void*)&flat.at(4));
    std::printf("key 4 的值地址变了: %d\n", addr4 == &flat.at(4));
    for (auto kv : flat)
        std::printf("(%d,%d) ", kv.first, kv.second);
    std::printf("\n");
}
