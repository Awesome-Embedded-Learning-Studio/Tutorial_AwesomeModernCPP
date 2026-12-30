// Ineffective C++ 28：一轮只算一个数的平方，主线程等它算完才开始下一轮。

#include <thread>

#include "workload.hpp"

long long join_each(const Input& input) {
    long long sum = 0;
    for (std::size_t i = 0; i < input.size(); ++i) {
        long long square = 0;
        std::thread worker([&input, &square, i] { square = sum_squares(input, i, i + 1); });
        worker.join();
        sum += square;
    }
    return sum;
}

int main() {
    const auto input = make_input();
    return measure("join each", input.size(), input, join_each) ? 0 : 1;
}
