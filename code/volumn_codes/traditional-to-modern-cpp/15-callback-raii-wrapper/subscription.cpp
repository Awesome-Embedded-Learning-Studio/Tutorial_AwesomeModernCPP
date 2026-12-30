#include "channel.h"

#include <cstdio>
#include <stdexcept>

extern "C" void add(void* ctx, int value) {
    *static_cast<int*>(ctx) += value;
}

class Subscription {
  public:
    explicit Subscription(int& sum) : sum_(&sum) {
        if (!register_cb(add, sum_))
            throw std::runtime_error("occupied");
    }

    ~Subscription() { unregister_cb(add, sum_); }
    Subscription(const Subscription&) = delete;
    Subscription& operator=(const Subscription&) = delete;
    Subscription(Subscription&&) = delete;
    Subscription& operator=(Subscription&&) = delete;

  private:
    int* sum_;
};

void listen(int& sum) {
    Subscription active(sum);
    try {
        Subscription duplicate(sum);
    } catch (const std::runtime_error& e) {
        std::printf("C++: duplicate=%s\n", e.what());
    }
#ifdef COPY_TOKEN
    Subscription copy = active;
#endif
    int delivered = emit(3);
    std::printf("C++: delivered=%d sum=%d\n", delivered, sum);
}

int main() {
    int sum = 0;
    listen(sum);
    int late = emit(4);
    std::printf("C++: late=%d sum=%d\n", late, sum);
    return late || sum != 3;
}
