// Ineffective C++ 06 的修法
//
// 范围 for 的循环变量写 const Record&，零复制。
// clang-tidy 的 performance-for-range-copy 能抓这一种，g++ 的 -Wall 不报。

#include <cstdio>
#include <string>
#include <vector>

int copies = 0;

struct Record {
    std::string name;
    int id;
    std::vector<int> data;
    Record(const Record& o) : name(o.name), id(o.id), data(o.data) { ++copies; }
    Record(Record&&) = default;
    Record(const std::string& n, int i, int sz) : name(n), id(i), data(sz, i) {}
};

int sum_ids(const std::vector<Record>& v) {
    int s = 0;
    for (const Record& r : v)
        s += r.id; // 引用：零复制
    return s;
}

int main() {
    std::vector<Record> v;
    for (int i = 0; i < 100; ++i)
        v.emplace_back("name_" + std::to_string(i), i, 1000);

    copies = 0;
    int a = sum_ids(v);
    std::printf("by ref: sum=%d copies=%d\n", a, copies);
    return 0;
}
