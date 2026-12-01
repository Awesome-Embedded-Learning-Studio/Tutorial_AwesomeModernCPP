#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <string>

#include "calc.h"

TEST_CASE("string matchers", "[matchers]") {
    const std::string s = join("hello", "world");
    REQUIRE_THAT(s, Catch::Matchers::StartsWith("hello"));
    REQUIRE_THAT(s, Catch::Matchers::EndsWith("world"));
}

TEST_CASE("float matchers", "[matchers]") {
    REQUIRE_THAT(0.1 + 0.2, Catch::Matchers::WithinAbs(0.3, 1e-9));
}

TEST_CASE("generator over values", "[generators]") {
    const int value = GENERATE(1, 2, 3);
    CHECK(add(value, 0) == value);
}

TEST_CASE("generator with section", "[generators]") {
    const std::string left = GENERATE("a", "b");
    SECTION("joined length") {
        CHECK(join(left, "x").size() == left.size() + 1);
    }
}

struct Fixture {
    std::string text = "hello";
    void append(const std::string& extra) { text += extra; }
};

TEST_CASE_METHOD(Fixture, "fixture keeps state", "[fixture]") {
    append(" world");
    REQUIRE(text == "hello world");
}

SCENARIO("join builds a sentence") {
    GIVEN("two words") {
        std::string a = "hello";
        std::string b = "world";
        WHEN("they are joined") {
            std::string s = join(a, b);
            THEN("the result is concatenated") {
                REQUIRE(s == "helloworld");
            }
        }
    }
}
