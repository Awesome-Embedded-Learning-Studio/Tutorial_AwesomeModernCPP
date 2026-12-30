// Ineffective C++ 06 - 只读一个字段，复制了整个对象
//
// 范围 for 循环里写 for (Record r : v)，r 是按值接的，每个元素都要复制一遍。
// 咱们只是读 r.id 读一个 int，可 Record 带着一个 1000 个 int 的 vector，复制一次就是一次 4000
// 字节的堆分配加一次 memcpy。 100 个元素，复制 100 次，共 400000 字节。-O2
// 不会把它优化掉，复制构造有副作用(计数器)，编译器不敢删。 -Wall -Wextra
// 也不报，这是合法代码，只是慢。
//
// 用法: ./ineffective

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

int sum_ids_by_value(const std::vector<Record>& v) {
    int s = 0;
    for (Record r : v)
        s += r.id; // 按值：每个元素复制一次
    return s;
}

int sum_ids_by_ref(const std::vector<Record>& v) {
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
    int a = sum_ids_by_value(v);
    std::printf("by value: sum=%d copies=%d\n", a, copies);

    copies = 0;
    int b = sum_ids_by_ref(v);
    std::printf("by ref:   sum=%d copies=%d\n", b, copies);
    return 0;
}
