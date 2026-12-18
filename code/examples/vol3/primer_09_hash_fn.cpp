// 09-hash-function 的实验程序
// 编译：g++ -std=c++23 -O2 primer_09_hash_fn.cpp -o primer_09_hash_fn
// 用法：./primer_09_hash_fn <实验编号 1|2|3>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <string>
#include <unordered_map>

// 32 位 FNV-1a，常数出自 IETF draft-eastlake-fnv 第 5 节
std::uint32_t fnv1a_32(const std::string& s) {
    std::uint32_t hash = 2166136261u; // offset_basis
    for (unsigned char c : s) {
        hash ^= c;
        hash *= 16777619u; // FNV_Prime
    }
    return hash;
}

void experiment1() {
    const int int_keys[] = {0, 1, 2, 17};
    std::cout << "== std::hash<int> and std::hash<std::string> ==" << std::endl;
    for (int k : int_keys) {
        std::size_t h = std::hash<int>{}(k);
        std::cout << "hash(" << k << ") = " << h << "  % 7 = " << h % 7 << std::endl;
    }
    const std::string str_keys[] = {"a", "b", "hello", "olleh"};
    for (const std::string& k : str_keys) {
        std::size_t h = std::hash<std::string>{}(k);
        std::cout << "hash(\"" << k << "\") = " << h << "  % 7 = " << h % 7 << std::endl;
    }

    std::cout << "== unordered_map bucket_count growth ==" << std::endl;
    std::unordered_map<int, int> m;
    const int batches[] = {1, 2, 3, 5, 8, 13, 21, 34, 55, 89};
    int inserted = 0;
    for (int b : batches) {
        while (inserted < b) {
            m[inserted * 7] = inserted;
            ++inserted;
        }
        std::cout << "size = " << m.size() << "  bucket_count = " << m.bucket_count() << std::endl;
    }
}

void experiment2() {
    const int n = 1000;
    int at0_mod100 = 0;
    int at0_mod101 = 0;
    bool used[101] = {};
    for (int i = 0; i < n; ++i) {
        int key = i * 100; // 0, 100, 200, ..., 99900
        if (key % 100 == 0)
            ++at0_mod100;
        int idx = key % 101;
        if (idx == 0)
            ++at0_mod101;
        used[idx] = true;
    }
    int distinct = 0;
    for (bool b : used) {
        if (b)
            ++distinct;
    }
    std::cout << "1000 keys (0,100,200,...):" << std::endl;
    std::cout << "mod 100 : keys landing at index 0 = " << at0_mod100 << std::endl;
    std::cout << "mod 101 : keys landing at index 0 = " << at0_mod101
              << "  distinct indices used = " << distinct << std::endl;
}

void experiment3() {
    const std::string keys[] = {"a", "b", "hello", "olleh"};
    std::cout << "== FNV-1a (32 bit) ==" << std::endl;
    for (const std::string& k : keys) {
        std::uint32_t h = fnv1a_32(k);
        std::cout << "fnv1a(\"" << k << "\") = " << h << "  % 7 = " << h % 7 << std::endl;
    }
}

int main(int argc, char** argv) {
    if (argc < 2) { // 不带参数时依次跑完三个实验，方便在线编译器
        experiment1();
        experiment2();
        experiment3();
        return 0;
    }
    switch (argv[1][0]) {
        case '1':
            experiment1();
            break;
        case '2':
            experiment2();
            break;
        case '3':
            experiment3();
            break;
        default:
            std::cerr << "usage: " << argv[0] << " <1|2|3>" << std::endl;
            return 1;
    }
    return 0;
}
