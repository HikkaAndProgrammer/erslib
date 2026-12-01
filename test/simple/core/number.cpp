// catch2
#include <catch2/catch_test_macros.hpp>

// ers
#include <erslib/core/convert/number.hpp>

// test
#include "support/test_case.hpp"


ERS_TEST_CASE("number from string", "[core]") {
    CHECK(ers::try_number_from_string<int>("42").value() == 42);
    CHECK(ers::try_number_from_string<int>("ff", 16).value() == 255);
    CHECK(ers::try_number_from_string<double>("1.5").value() == 1.5);
    CHECK(ers::try_number_from_string<double>("1e3").value() == 1000.0);
    CHECK(ers::try_number_from_string<double>("1e3", std::chars_format::scientific).value() == 1000.0);

    CHECK_FALSE(ers::try_number_from_string<double>("1.5", std::chars_format::scientific).has_value());
    CHECK_FALSE(ers::try_number_from_string<int>("abc").has_value());
    CHECK_FALSE(ers::maybe_number_from_string<double>("x").has_value());

    STATIC_REQUIRE(requires { ers::try_number_from_string<double>("1", std::chars_format::fixed); });
    STATIC_REQUIRE(!requires { ers::try_number_from_string<double>("1", 16); });
    STATIC_REQUIRE(!requires { ers::try_number_from_string<int>("1", std::chars_format::fixed); });
}
