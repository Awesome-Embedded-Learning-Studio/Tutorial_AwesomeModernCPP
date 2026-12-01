#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "add.h"

TEST_CASE("add positive") {
    CHECK(add(2, 3) == 5);
}

TEST_CASE("add negative") {
    CHECK(add(-2, -3) == -5);
}

TEST_CASE("join two words") {
    CHECK(join("hello", "world") == "helloworld");
}
