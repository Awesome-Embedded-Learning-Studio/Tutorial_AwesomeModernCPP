#include <catch2/catch_test_macros.hpp>

#include "calc.h"

TEST_CASE("clamp catches values above the bound", "[clamp]") {
    REQUIRE(clamp(15, 0, 10) == 10);
}

TEST_CASE("sum range adds consecutive numbers", "[sum]") {
    REQUIRE(sum_range(1, 5) == 10);
}
