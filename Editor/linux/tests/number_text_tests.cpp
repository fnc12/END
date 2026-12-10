#include "core/number_text.h"

#include <catch2/catch_test_macros.hpp>

using namespace end_editor::client;

TEST_CASE("numbers are written with at most four decimals and no trailing zeros", "[number]") {
    const NumberText numberText;
    CHECK(numberText.format(0) == "0");
    CHECK(numberText.format(1500) == "1500");
    CHECK(numberText.format(14.375) == "14.375");
    CHECK(numberText.format(0.785398163) == "0.7854");
    CHECK(numberText.format(-0.00001) == "0");
    CHECK(numberText.format(-12.5) == "-12.5");
}

TEST_CASE("a typed number is read in the C locale's form only", "[number]") {
    const NumberText numberText;
    CHECK(numberText.parse(" 12.5 ") == 12.5);
    CHECK(numberText.parse("+3") == 3);
    CHECK(numberText.parse("-0.625") == -0.625);
    CHECK_FALSE(numberText.parse(""));
    CHECK_FALSE(numberText.parse("12,5"));
    CHECK_FALSE(numberText.parse("abc"));
}
