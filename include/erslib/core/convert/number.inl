#pragma once

// std
#include <format>
#include <functional>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>

// ers
#include <erslib/core/exception.hpp>


namespace ers::impl {
    template<typename T, typename OnError, typename... Args>
        requires HasFromCharsWith<T, Args...> && std::invocable<OnError, std::errc>
    std::invoke_result_t<OnError, std::errc> parse_number(std::string_view text, OnError&& on_error, Args... args) {
        T out;

        if (auto r = std::from_chars(text.data(), text.data() + text.size(), out, args...); !r)
            return std::invoke(std::forward<OnError>(on_error), r.ec);

        return out;
    }

    template<typename T>
    std::string describe_number_error(std::string_view text, std::errc ec) {
        switch (ec) {
            case std::errc::result_out_of_range:
                return std::format("String '{}' when converted into '{}' is out of range.",
                    text, ers::meta::type_name_v<T>);

            default:
                return std::format("String '{}' can't be converted into '{}'.",
                    text, ers::meta::type_name_v<T>);
        }
    }
}


namespace ers::impl {
    template<typename T, typename... Args>
        requires HasFromCharsWith<T, Args...>
    T number_from_string(std::string_view text, Args... args) {
        return parse_number<T>(text, [text](std::errc ec) -> T {
            std::string message = describe_number_error<T>(text, ec);

            switch (ec) {
                case std::errc::result_out_of_range:
                    throw make_out_of_range_error_with_trace(message);

                default:
                    throw make_conversion_error(message);
            }
        }, args...);
    }

    template<typename T, typename... Args>
        requires HasFromCharsWith<T, Args...>
    Result<T> try_number_from_string(std::string_view text, Args... args) {
        return parse_number<T>(text, [text](std::errc ec) -> Result<T> {
            return make_error(std::make_error_code(ec), describe_number_error<T>(text, ec));
        }, args...);
    }

    template<typename T, typename... Args>
        requires HasFromCharsWith<T, Args...>
    maybe<T> maybe_number_from_string(std::string_view text, Args... args) {
        return parse_number<T>(text, [](std::errc) -> maybe<T> {
            return none;
        }, args...);
    }
}
