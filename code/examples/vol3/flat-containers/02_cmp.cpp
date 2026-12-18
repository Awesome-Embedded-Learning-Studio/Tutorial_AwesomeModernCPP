// 02-why-flat-containers 的示例：数一数 find 的最坏比较次数

#include <cstdio>
#include <flat_map>
#include <map>

long tree_count = 0;
long flat_count = 0;
struct TreeLess {
    bool operator()(int a, int b) const {
        ++tree_count;
        return a < b;
    }
};
struct FlatLess {
    bool operator()(int a, int b) const {
        ++flat_count;
        return a < b;
    }
};

int main() {
    constexpr int n = 1024;
    std::map<int, int, TreeLess> tree;
    std::flat_map<int, int, FlatLess> flat;
    for (int i = 0; i < n; ++i) {
        tree.emplace(i, i);
        flat.emplace(i, i);
    }

    long worst_tree = 0, worst_flat = 0;
    for (int key = 0; key < n; ++key) {
        tree_count = flat_count = 0;
        (void)tree.find(key);
        (void)flat.find(key);
        if (tree_count > worst_tree)
            worst_tree = tree_count;
        if (flat_count > worst_flat)
            worst_flat = flat_count;
    }
    std::printf("1024 个元素，find 最坏比较次数：map=%ld flat_map=%ld\n", worst_tree, worst_flat);

    tree_count = flat_count = 0;
    (void)tree.find(n); // 不存在的键
    (void)flat.find(n);
    std::printf("查一个不存在的键：map=%ld flat_map=%ld\n", tree_count, flat_count);
}
