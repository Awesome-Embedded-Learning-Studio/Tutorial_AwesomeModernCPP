#include <cstdio>

int total = 0;

void audit(int v) {
    total = v;
}

int main() {
    total = 1;
    total = 2;
    audit(0);
    std::printf("total %d\n", total);
}
