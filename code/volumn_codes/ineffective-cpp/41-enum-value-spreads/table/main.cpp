#include "status.h"
#include <cstdio>
int main() {
    for (size_t i = 0; i < kStatus.size(); ++i) {
        auto& s = kStatus[i];
        std::printf("%s %d retry=%d log=%d\n", s.name, s.http_code, s.retryable, s.log);
    }
    return 0;
}
