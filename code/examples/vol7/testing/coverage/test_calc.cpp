#include <catch2/catch_test_macros.hpp>

#include "calc.h"

TEST_CASE("clamp keeps value inside bounds", "[clamp]") {
    REQUIRE(clamp(5, 0, 10) == 5);
    REQUIRE(clamp(-3, 0, 10) == 0);
}
