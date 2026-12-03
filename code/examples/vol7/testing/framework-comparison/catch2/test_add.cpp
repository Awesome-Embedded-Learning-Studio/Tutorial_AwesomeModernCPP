#include <catch2/catch_test_macros.hpp>

#include "add.h"

TEST_CASE("add positive", "[add]") {
    REQUIRE(add(2, 3) == 5);
}

TEST_CASE("add negative", "[add]") {
    REQUIRE(add(-2, -3) == -5);
}

TEST_CASE("join two words", "[join]") {
    REQUIRE(join("hello", "world") == "helloworld");
}
