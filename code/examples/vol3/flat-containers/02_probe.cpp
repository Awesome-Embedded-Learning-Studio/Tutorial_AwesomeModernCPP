// 02-why-flat-containers 的示例：手写二分，打出每次看的下标

#include <cstdio>
#include <vector>

int main() {
    std::vector<int> keys{1, 2, 3, 4, 5, 6, 7, 8};
    int key = 6;
    std::size_t lo = 0, hi = keys.size();
    while (lo < hi) {
        std::size_t mid = lo + (hi - lo) / 2;
        std::printf("看下标 %zu（键 %d）\n", mid, keys[mid]);
        if (keys[mid] < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    std::printf("停在下标 %zu，键是 %d\n", lo, keys[lo]);
}
