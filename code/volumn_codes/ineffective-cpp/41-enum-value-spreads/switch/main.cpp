#include "status.h"
#include <cstdio>
int main() {
    for (int i = 0; i < 4; ++i) {
        auto s = static_cast<Status>(i);
        std::printf("%s %d retry=%d log=%d\n", to_string(s).c_str(), http_code(s), is_retryable(s),
                    log_it(s));
    }
    return 0;
}
