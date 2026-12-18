// 数据结构 primer 第 10 篇配套实验：链地址与开放寻址（线性探测）
// 编译：g++ -std=c++23 -O2 primer_10_hash_collision.cpp -o primer_10_hash_collision
#include <array>
#include <cstdio>

namespace chaining {

struct Node {
    int val;
    Node* next;
};

constexpr int kBuckets = 7;

// 每个格子挂一条链，冲突的 key 接在链上
std::array<Node*, kBuckets> table{};

void insert(int key) {
    int idx = key % kBuckets;
    // 尾插：新 key 接在链尾，先来的排在前面，方便验算比较顺序
    Node** p = &table[idx];
    while (*p != nullptr) {
        p = &(*p)->next;
    }
    *p = new Node{key, nullptr};
    std::printf("insert %2d -> bucket %d (link)\n", key, idx);
}

// 查找：先算下标跳到格子，再顺着链逐个比 key，返回比较次数
int find(int key) {
    int idx = key % kBuckets;
    std::printf("find %2d: bucket %d", key, idx);
    Node* p = table[idx];
    int steps = 0;
    while (p != nullptr) {
        ++steps;
        std::printf(" -> %d", p->val);
        if (p->val == key) {
            std::printf("  (%d comparison%s)\n", steps, steps == 1 ? "" : "s");
            return steps;
        }
        p = p->next;
    }
    std::printf("  (not found)\n");
    return -1;
}

void print_table() {
    for (int i = 0; i < kBuckets; ++i) {
        std::printf("bucket %d:", i);
        for (Node* p = table[i]; p != nullptr; p = p->next) {
            std::printf(" -> %d", p->val);
        }
        std::printf("\n");
    }
}

} // namespace chaining

namespace open_addressing {

constexpr int kBuckets = 7;
constexpr int kEmpty = -1;

// 表里没有链，所有元素都住在数组格子里
std::array<int, kBuckets> table = [] {
    std::array<int, kBuckets> t{};
    t.fill(kEmpty); // 零值不是空格的标记，空格用 kEmpty 表示
    return t;
}();

int slot_of(int key) {
    int idx = key % kBuckets;
    std::printf("insert %2d: probe %d", key, idx);
    while (table[idx] != kEmpty) {
        idx = (idx + 1) % kBuckets; // 线性探测：占着就往下一格
        std::printf(" -> %d", idx);
    }
    std::printf("\n");
    return idx;
}

void insert(int key) {
    table[slot_of(key)] = key;
}

// 查找：格子里的 key 不是就按探测序列走下一格，碰到空格说明没有
int find(int key) {
    int idx = key % kBuckets;
    int steps = 0;
    std::printf("find %2d: probe %d", key, idx);
    while (table[idx] != kEmpty) {
        ++steps;
        if (table[idx] == key) {
            std::printf("  found at %d (%d probe%s)\n", idx, steps, steps == 1 ? "" : "s");
            return idx;
        }
        idx = (idx + 1) % kBuckets;
        std::printf(" -> %d", idx);
    }
    std::printf("  empty, not found\n");
    return -1;
}

void print_table() {
    for (int i = 0; i < kBuckets; ++i) {
        if (table[i] == kEmpty) {
            std::printf("slot %d: empty\n", i);
        } else {
            std::printf("slot %d: %d\n", i, table[i]);
        }
    }
}

} // namespace open_addressing

int main() {
    std::printf("== experiment 1: separate chaining, key %% 7 ==\n");
    for (int k : {1, 8, 15, 2}) {
        chaining::insert(k);
    }
    chaining::print_table();
    chaining::find(15);
    chaining::find(2);

    std::printf("\n== experiment 2: open addressing (linear probing), key %% 7 ==\n");
    for (int k : {1, 8, 15, 2}) {
        open_addressing::insert(k);
    }
    open_addressing::print_table();
    open_addressing::find(15);
    std::printf("-- insert 9 (9 %% 7 = 2), walk past the pile --\n");
    open_addressing::insert(9);
    open_addressing::print_table();
    return 0;
}
