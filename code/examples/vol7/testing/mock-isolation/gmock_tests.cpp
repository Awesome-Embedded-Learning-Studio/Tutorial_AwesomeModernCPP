#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "report.h"

class MockClock : public Clock {
  public:
    MOCK_METHOD(int, now, (), (const, override));
};

TEST(ReportTest, UsesClock) {
    MockClock clock;
    EXPECT_CALL(clock, now()).WillOnce(testing::Return(42));
    Report report(clock);
    EXPECT_EQ(report.stamp(), "at 42");
}
