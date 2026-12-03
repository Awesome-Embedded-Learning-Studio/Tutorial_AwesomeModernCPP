#include <catch2/catch_test_macros.hpp>

#include "report.h"

class FixedClock : public Clock {
  public:
    explicit FixedClock(int value) : value_(value) {}
    int now() const override { return value_; }

  private:
    int value_;
};

TEST_CASE("report uses the injected clock", "[report]") {
    FixedClock clock(42);
    Report report(clock);
    REQUIRE(report.stamp() == "at 42");
}
