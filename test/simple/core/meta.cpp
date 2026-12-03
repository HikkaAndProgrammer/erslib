// std
#include <type_traits>

// catch2
#include <catch2/catch_test_macros.hpp>

// ers
#include <erslib/core/meta.hpp>

// test
#include "support/test_case.hpp"


template<typename T>
struct sample_t {};


struct marker_t {};
inline constexpr marker_t marker {};

struct members_base_t {
    int a;
};

struct members_derived_t : members_base_t {
    [[=marker]] double b;
    const int c;
};


ERS_TEST_CASE("meta", "[core]") {
    REQUIRE(ers::meta::type_name_v<int> == "int");
    REQUIRE(ers::meta::type_name_v<float> == "float");
    REQUIRE(ers::meta::type_name_v<long double> == "long double");
    REQUIRE(ers::meta::type_name_v<sample_t<int>> == "sample_t<int>");
}

ERS_TEST_CASE("meta members", "[core]") {
    constexpr auto members = ers::meta::members_v<members_derived_t>;

    STATIC_REQUIRE(members.size() == 3);
    STATIC_REQUIRE(ers::meta::name_v<members[0]> == "a");
    STATIC_REQUIRE(ers::meta::name_v<members[1]> == "b");
    STATIC_REQUIRE(ers::meta::name_v<members[2]> == "c");

    STATIC_REQUIRE(std::is_same_v<ers::meta::member_type_t<members[0]>, int>);
    STATIC_REQUIRE(std::is_same_v<ers::meta::member_type_t<members[1]>, double>);
    STATIC_REQUIRE(std::is_same_v<ers::meta::member_type_t<members[2]>, int>);

    STATIC_REQUIRE(!ers::meta::has_attribute(members[0], ^^marker_t));
    STATIC_REQUIRE(ers::meta::has_attribute(members[1], ^^marker_t));

    STATIC_REQUIRE(ers::meta::members_v<members_base_t>.size() == 1);
    REQUIRE(ers::meta::type_label_v<members_derived_t>.contains("members_derived_t"));
}
