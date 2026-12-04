#pragma once

// std
#include <concepts>
#include <type_traits>


namespace ers::impl {
    template<typename T, size_t Position, typename... Args>
    concept SameAsIn = Position < sizeof...(Args)
        && std::same_as<std::remove_cvref_t<Args...[Position]>, T>;

    template<typename T, size_t Position, typename... Args>
    concept ConvertibleToIn = Position < sizeof...(Args)
        && std::convertible_to<std::remove_cvref_t<Args...[Position]>, T>;
}
