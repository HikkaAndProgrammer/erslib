#pragma once

// std
#include <charconv>
#include <concepts>
#include <expected>
#include <string_view>

// ers
#include <erslib/core/meta.hpp>
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/result.hpp>


namespace ers::impl {
    template<typename T, typename... Args>
    concept HasFromCharsWith = requires(const char* first, const char* last, T& v, Args... args) {
        { std::from_chars(first, last, v, args...) } -> std::same_as<std::from_chars_result>;
    };

    template<typename T>
    concept HasFromChars = HasFromCharsWith<T>;
}


namespace ers::impl {
    template<typename T, typename... Args>
        requires HasFromCharsWith<T, Args...>
    T number_from_string(std::string_view text, Args... args);

    template<typename T, typename... Args>
        requires HasFromCharsWith<T, Args...>
    Result<T> try_number_from_string(std::string_view text, Args... args);

    template<typename T, typename... Args>
        requires HasFromCharsWith<T, Args...>
    maybe<T> maybe_number_from_string(std::string_view text, Args... args);
}


// Exports ---------------------------------------------------------------------

namespace ers {
    using impl::number_from_string;
    using impl::try_number_from_string;
    using impl::maybe_number_from_string;
}


// Implementation --------------------------------------------------------------

#include "number.inl"
