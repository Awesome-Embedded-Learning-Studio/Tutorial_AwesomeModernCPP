// 07-flat-map-vs-map-differences 的示例：mapped 类型没有默认构造时下标访问编不过

#include <flat_map>

struct NoDefault {
    NoDefault(int) {}
};

int main() {
    std::flat_map<int, NoDefault> m;
    m[1];
}
