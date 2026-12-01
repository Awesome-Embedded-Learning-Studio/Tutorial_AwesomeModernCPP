#include <gtest/gtest.h>

#include "add.h"

TEST(AddTest, Positive) {
    EXPECT_EQ(add(2, 3), 5);
}

TEST(AddTest, Negative) {
    EXPECT_EQ(add(-2, -3), -5);
}

TEST(JoinTest, TwoWords) {
    EXPECT_EQ(join("hello", "world"), "helloworld");
}
