#include <cstddef>
#include <cstdio>

struct Record {
    const char* name;
    int* values;
};

int summarize(const Record& r) {
    int sum = 0;
    for (int i = 0; i < 3; ++i) {
        sum += r.values[i];
    }
    return sum;
}

int main() {
    int a[] = {1, 2, 3};
    int b[] = {4, 5, 6};
    Record rows[] = {
        {"alpha", a},
        {"beta", b},
        {"gamma", a},
        {"delta", nullptr},
    };
    int total = 0;
    for (int i = 0; i < 4; ++i) {
        total += summarize(rows[i]);
    }
    std::printf("total %d\n", total);
}
