// primer 27「Python 字典」配套实验
// 在同一张 2 的幂大小的表上，用低位全撞的整数哈希比较线性探测与 CPython 的 perturb 探测
// 编译：g++ -std=c++23 -O2 primer_27_pydict_probe.cpp -o primer_27_pydict_probe

#include <cstdint>
#include <cstdio>
#include <vector>

static constexpr std::uint64_t PERTURB_SHIFT = 5;

// CPython lookdict 的探测序列（3.11 源码里 i = (i * 5 + perturb + 1) & mask）
static std::size_t python_probe(std::vector<std::int64_t>& table, std::uint64_t hash,
                                std::int64_t key, long long& probes) {
    std::uint64_t mask = table.size() - 1;
    std::uint64_t perturb = hash;
    std::uint64_t i = hash & mask;
    for (;;) {
        ++probes;
        if (table[i] == -1) {
            table[i] = key;
            return i;
        }
        perturb >>= PERTURB_SHIFT;
        i = (i * 5 + perturb + 1) & mask;
    }
}

static std::size_t linear_probe(std::vector<std::int64_t>& table, std::uint64_t hash,
                                std::int64_t key, long long& probes) {
    std::uint64_t mask = table.size() - 1;
    std::uint64_t i = hash & mask;
    for (;;) {
        ++probes;
        if (table[i] == -1) {
            table[i] = key;
            return i;
        }
        i = (i + 1) & mask;
    }
}

int main() {
    for (std::size_t size : {64UL, 256UL, 1024UL, 4096UL}) {
        std::size_t n = size * 2 / 3; // CPython 组合表的装填上限约 2/3
        std::vector<std::int64_t> a(size, -1), b(size, -1);
        long long pa = 0, pb = 0;
        for (std::size_t k = 0; k < n; ++k) {
            // 低 log2(size) 位全为零，像一批只在高位有区别的 key，初始桶全都撞在 0
            std::uint64_t hash = static_cast<std::uint64_t>(k) * size;
            python_probe(a, hash, static_cast<std::int64_t>(k), pa);
            linear_probe(b, hash, static_cast<std::int64_t>(k), pb);
        }
        std::printf("表长 %4zu，插入 %4zu 个低位全同的 key：perturb %6lld 次探测，线性 %6lld 次\n",
                    size, n, pa, pb);
    }
}
