#pragma once

// std
#include <string>
#include <string_view>

// ers
#include <erslib/core/type/result.hpp>
#include <erslib/core/type/time.hpp>

// export
#include <erslib/export.hpp>


// Text conversion for PostgreSQL TIMESTAMPTZ (DateStyle = ISO, the default).
//
// Output:
// 'YYYY-MM-DD HH:MM:SS.ffffff+00' (always UTC, always 6 fraction digits,
// ' BC' suffix for years <= 0, 'infinity' / '-infinity' for max() / min()).
// 
// Input:
// 'YYYY-MM-DD HH:MM:SS[.f{1,6}]{+|-}HH[:MM[:SS]][ BC]', 'infinity', '-infinity'.
// 'T' as the separator and a 'Z' offset are accepted as well.


namespace ers::impl {
    ERSLIB_EXPORT timestamp_t floor_to_pg_precision(timestamp_t what);
    ERSLIB_EXPORT timestamp_t pg_now();
}

namespace ers::impl {
    ERSLIB_EXPORT std::string to_iso8601(timestamp_t what);
    ERSLIB_EXPORT std::string to_iso8601(date_t what);
}

namespace ers::impl {
    ERSLIB_EXPORT timestamp_t to_timestamp(std::string_view text, bool require_offset = true);
    ERSLIB_EXPORT Result<timestamp_t> try_timestamp(std::string_view text, bool require_offset = true);
    ERSLIB_EXPORT maybe<timestamp_t> maybe_timestamp(std::string_view text, bool require_offset = true);

    ERSLIB_EXPORT date_t to_date(std::string_view text);
    ERSLIB_EXPORT Result<date_t> try_date(std::string_view text);
    ERSLIB_EXPORT maybe<date_t> maybe_date(std::string_view text);
}


// Exports ---------------------------------------------------------------------

namespace ers {
    using impl::floor_to_pg_precision;
    using impl::pg_now;


    using impl::to_iso8601;


    using impl::to_timestamp;
    using impl::try_timestamp;
    using impl::maybe_timestamp;

    using impl::to_date;
    using impl::try_date;
    using impl::maybe_date;
}
