#include <cstdio>

int main() {
    int total = 0;
    for (int i = 1; i <= 10; ++i) {
        total += i;
    }
    std::printf("total %d\n", total);
}
