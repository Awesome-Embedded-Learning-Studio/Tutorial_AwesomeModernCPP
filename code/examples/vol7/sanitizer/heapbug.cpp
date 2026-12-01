#include <cstdio>

int main() {
    int* data = new int[4]{10, 20, 30, 40};
    std::printf("%d\n", data[4]); // 越界读：堆外一格
    delete[] data;
    return 0;
}
