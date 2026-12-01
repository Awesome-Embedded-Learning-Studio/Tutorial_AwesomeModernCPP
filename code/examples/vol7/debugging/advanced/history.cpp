#include <cstdio>

int total = 0;

void add(int v) {
    total += v;
}

int main() {
    add(3);
    add(4);
    add(5);
    std::printf("total %d\n", total);
}
