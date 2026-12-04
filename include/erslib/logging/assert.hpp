#pragma once

// std
#include <format>
#include <source_location>
#include <string_view>

// ers
#include <erslib/core/util/string.hpp>

// export
#include <erslib/export.hpp>


// Implementation --------------------------------------------------------------

namespace ers::impl::logging {
    ERSLIB_EXPORT void assert_failed(std::string_view text, std::source_location where) noexcept;
}


// Macros ----------------------------------------------------------------------

#ifdef ERS_ASSERT_INFO

#define ERS_ASSERT(COND) \
    ((COND) ? void() : ers::impl::logging::assert_failed(#COND " is violated.", std::source_location::current()))

#define ERS_MSR_ASSERT(COND, MESSAGE) \
    ((COND) ? void() : ers::impl::logging::assert_failed( \
        ers::util::concat_strings(#COND " is violated. ", MESSAGE), std::source_location::current()))

#define ERS_FMT_ASSERT(COND, FMT, ...) \
    ((COND) ? void() : ers::impl::logging::assert_failed( \
        std::format(#COND " is violated. " FMT __VA_OPT__(,) __VA_ARGS__), std::source_location::current()))

#else

#define ERS_ASSERT(COND) static_cast<void>(sizeof((COND) ? 1 : 0))
#define ERS_MSR_ASSERT(COND, MESSAGE) ERS_ASSERT(COND)
#define ERS_FMT_ASSERT(COND, FMT, ...) ERS_ASSERT(COND)

#endif
