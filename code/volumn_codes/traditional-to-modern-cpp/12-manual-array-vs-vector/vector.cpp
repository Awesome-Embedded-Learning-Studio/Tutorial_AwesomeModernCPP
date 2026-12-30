#include <cstdint>
#include <cstdio>
#include <vector>

int main() {
    std::vector<int> v;
    const std::size_t saved = 1;
    std::uintptr_t before = 0;
    std::printf("C++ capacity:");
    for (int i = 1; i <= 5; ++i) {
        v.push_back(i);
        if (i == 4)
            before = reinterpret_cast<std::uintptr_t>(&v[saved]);
        std::printf(" %zu", v.capacity());
    }
    std::printf(" index1=%d\n", v[saved]);
    std::printf("address_changed=%d\n", before != reinterpret_cast<std::uintptr_t>(&v[saved]));
    v.resize(2);
    std::printf("resize: %zu/%zu\n", v.size(), v.capacity());
    v.shrink_to_fit();
    std::printf("shrink: %zu/%zu\n", v.size(), v.capacity());
    v.clear();
    std::printf("clear: %zu/%zu\n", v.size(), v.capacity());
    v.shrink_to_fit();
    std::printf("empty shrink: %zu/%zu\n", v.size(), v.capacity());
}
