#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <vector>

#include "calc.h"

TEST_CASE("add handles positive numbers", "[add]") {
    REQUIRE(add(2, 3) == 5);
    CHECK(add(0, 0) == 0);
}

TEST_CASE("add handles negative numbers", "[add]") {
    CHECK(add(-2, -3) == -5);
}

TEST_CASE("join builds one string", "[join]") {
    REQUIRE(join("hello", "world") == "helloworld");
}

TEST_CASE("vector sizing", "[sections]") {
    std::vector<int> v = {10, 20, 30};
    REQUIRE(v.size() == 3);
    SECTION("resize bigger") {
        v.resize(5);
        CHECK(v.size() == 5);
    }
    SECTION("reserve bigger") {
        v.reserve(10);
        CHECK(v.size() == 3);
        CHECK(v.capacity() >= 10);
    }
}

TEST_CASE("floating point sums", "[float]") {
    CHECK(0.1 + 0.2 == Catch::Approx(0.3));
}
