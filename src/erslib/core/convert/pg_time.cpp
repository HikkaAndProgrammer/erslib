#include "erslib/core/convert/pg_time.hpp"

// std
#include <chrono>
#include <cstddef>
#include <format>
#include <ratio>

// ers
#include <erslib/core/convert/error_code.hpp>
#include <erslib/core/stdlib/ctype.hpp>


// Details ---------------------------------------------------------------------

namespace {
    using pg_precision_t = std::chrono::microseconds;
    using pg_time_t = std::chrono::sys_time<pg_precision_t>;

    inline constexpr int pg_max_offset_hours = 15;
    inline constexpr size_t pg_timestamp_max_size = 34;
}

namespace {
    constexpr std::size_t count_digits(std::string_view s) noexcept {
        std::size_t n = 0;
        while (n < s.size() && ers::is_digit(s[n]))
            ++n;
        return n;
    }

    constexpr bool read_digits(std::string_view& s, std::size_t n, int& out) noexcept {
        if (n == 0 || n > 9 || s.size() < n)
            return false;

        int value = 0;
        for (std::size_t i = 0; i < n; ++i) {
            if (!ers::is_digit(s[i]))
                return false;
            value = value * 10 + (s[i] - '0');
        }

        out = value;
        s.remove_prefix(n);
        return true;
    }

    constexpr bool read_char(std::string_view& s, char c) noexcept {
        if (s.empty() || s.front() != c)
            return false;
        s.remove_prefix(1);
        return true;
    }

    bool fits_timestamp(pg_time_t tp) noexcept {
        if constexpr (!std::ratio_less_equal_v<typename ers::duration_t::period, std::micro>)
            return true;

        auto lo = std::chrono::ceil<pg_precision_t>(ers::timestamp_t::min());
        auto hi = std::chrono::floor<pg_precision_t>(ers::timestamp_t::max());

        return tp > lo && tp < hi;
    }

    char* write_timestamp(char* begin, char* end, ers::timestamp_t what) {
        auto put = [&](std::string_view sv) {
            return std::format_to_n(begin, end - begin, "{}", sv).out;
        };


        if (what == ers::timestamp_t::max())
            return put("infinity");

        if (what == ers::timestamp_t::min())
            return put("-infinity");


        auto day = floor<std::chrono::days>(what);
        std::chrono::year_month_day ymd { day };
        std::chrono::hh_mm_ss hms { std::chrono::floor<pg_precision_t>(what - day) };

        int raw_year = static_cast<int>(ymd.year());
        bool is_bc = raw_year <= 0;
        int year = is_bc ? 1 - raw_year : raw_year;


        return std::format_to_n(
            begin, end - begin,
            "{:04}-{:02}-{:02} {:02}:{:02}:{:02}.{:06}+00{}",
            year,
            static_cast<unsigned>(ymd.month()),
            static_cast<unsigned>(ymd.day()),
            hms.hours().count(),
            hms.minutes().count(),
            hms.seconds().count(),
            hms.subseconds().count(),
            is_bc ? "BC" : ""
        ).out;
    }
}


// Parsing ---------------------------------------------------------------------

namespace {
    std::string describe_parse_error(std::string_view text, std::string_view reason) {
        return reason.empty()
            ? std::format("'{}'", text)
            : std::format("'{}': {}", text, reason);
    }

    void throw_parse_error(ers::EConvertError code, std::string_view text, std::string_view reason) {
        auto message = describe_parse_error(text, reason);

        if (code == ers::EConvertError::OutOfRange)
            throw ers::make_out_of_range_error_with_trace(message);

        throw ers::make_conversion_error(message);
    }
}


// Implementation --------------------------------------------------------------

ers::timestamp_t ers::impl::floor_to_pg_precision(timestamp_t what) {
    if constexpr (!std::ratio_less_v<typename duration_t::period, std::micro>)
        return what;
    return std::chrono::floor<duration_t>(std::chrono::floor<pg_precision_t>(what));
}

ers::timestamp_t ers::impl::pg_now() {
    return floor_to_pg_precision(clock_t::now());
}


// iso8601

std::string ers::impl::to_iso8601(timestamp_t what) {
    char buffer[pg_timestamp_max_size];
    char* last = write_timestamp(buffer, buffer + sizeof buffer, what);
    return std::string(buffer, last);
}

std::string ers::impl::to_iso8601(date_t what) {
    std::chrono::year_month_day ymd(what);
    int year = static_cast<int>(ymd.year());
    bool is_bc = year <= 0;

    if (is_bc)
        year = 1 - year;

    return std::format("{:04}-{:02}-{:02}{}",
        year,
        static_cast<unsigned>(ymd.month()),
        static_cast<unsigned>(ymd.day()),
        is_bc ? " BC" : ""
    );
}


// timestamp_t

namespace {
    template<typename OnError>
    std::invoke_result_t<OnError, ers::EConvertError, std::string_view> parse_pg_timestamp(
        std::string_view text, bool require_offset, OnError&& on_error
    ) {
        auto fail = [&](ers::EConvertError code, std::string_view reason = {}) {
            return std::invoke(on_error, code, reason);
        };


        if (text == "infinity")
            return ers::timestamp_t::max();

        if (text == "-infinity")
            return ers::timestamp_t::min();


        std::string_view s = text;
        int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;


        size_t year_digits = count_digits(s);
        if (year_digits < 4 || year_digits > 5)
            return fail(ers::EConvertError::MalformedTimestamp, "bad year");


        read_digits(s, year_digits, year);

        bool date_time_ok = read_char(s, '-')
            && read_digits(s, 2, month)
            && read_char(s, '-')
            && read_digits(s, 2, day)
            && (read_char(s, ' ') || read_char(s, 'T'))
            && read_digits(s, 2, hour)
            && read_char(s, ':')
            && read_digits(s, 2, minute)
            && read_char(s, ':')
            && read_digits(s, 2, second);

        if (!date_time_ok)
            return fail(ers::EConvertError::MalformedTimestamp);


        int microsecond = 0;
        if (read_char(s, '.')) {
            const size_t n = count_digits(s);
            if (n == 0 || n > 6)
                return fail(ers::EConvertError::MalformedTimestamp, "bad fractional seconds");

            read_digits(s, n, microsecond);
            for (size_t i = n; i < 6; ++i) {
                microsecond *= 10;
            }
        }


        int sign = 0;
        if (read_char(s, '+'))
            sign = +1;
        else if (read_char(s, '-'))
            sign = -1;
        else if (!read_char(s, 'Z') && require_offset)
            return fail(ers::EConvertError::MalformedTimestamp, "missing UTC offset");


        int out_hour = 0, out_minute = 0, out_second = 0;
        if (sign != 0) {
            bool offset_ok = read_digits(s, 2, out_hour);
            if (offset_ok && read_char(s, ':')) {
                offset_ok = read_digits(s, 2, out_minute);
                if (offset_ok && read_char(s, ':'))
                    offset_ok = read_digits(s, 2, out_second);
            }

            if (!offset_ok || out_hour > pg_max_offset_hours || out_minute > 59 || out_second > 59)
                return fail(ers::EConvertError::MalformedTimestamp, "bad UTC offset");
        }


        if (read_char(s, ' ')) {
            if (s != "BC" || year == 0)
                return fail(ers::EConvertError::MalformedTimestamp);

            s = {};
            year = 1 - year;
        }

        if (!s.empty())
            return fail(ers::EConvertError::MalformedTimestamp, "trailing characters");


        std::chrono::year_month_day ymd(
            std::chrono::year(year),
            std::chrono::month(static_cast<unsigned>(month)),
            std::chrono::day(static_cast<unsigned>(day))
        );

        if (!ymd.ok() || hour > 23 || minute > 59 || second > 59)
            return fail(ers::EConvertError::MalformedTimestamp, "field out of range");


        pg_time_t local = std::chrono::sys_days(ymd)
            + std::chrono::hours(hour)
            + std::chrono::minutes(minute)
            + std::chrono::seconds(second)
            + std::chrono::microseconds(microsecond);

        std::chrono::seconds offset(sign * (out_hour * 3600 + out_minute * 60 + out_second));

        pg_time_t utc = local - offset;

        if (!fits_timestamp(utc))
            return fail(ers::EConvertError::OutOfRange, "timestamp out of range");


        return ers::timestamp_t(std::chrono::floor<ers::duration_t>(utc.time_since_epoch()));
    }
}


ers::timestamp_t ers::impl::to_timestamp(std::string_view text, bool require_offset) {
    return parse_pg_timestamp(text, require_offset, [text](EConvertError code, std::string_view reason) -> timestamp_t {
        throw_parse_error(code, text, reason);
        std::unreachable();
    });
}

ers::Result<ers::timestamp_t> ers::impl::try_timestamp(std::string_view text, bool require_offset) {
    return parse_pg_timestamp(text, require_offset, [text](EConvertError code, std::string_view reason) -> Result<timestamp_t> {
        return make_error(code, "{}", describe_parse_error(text, reason));
    });
}

ers::maybe<ers::timestamp_t> ers::impl::maybe_timestamp(std::string_view text, bool require_offset) {
    return parse_pg_timestamp(text, require_offset, [](EConvertError, std::string_view) -> maybe<timestamp_t> {
        return none;
    });
}


// date_t

namespace {
    template<typename OnError>
    std::invoke_result_t<OnError, ers::EConvertError, std::string_view> parse_pg_date(std::string_view text, OnError&& on_error) {
        auto fail = [&](ers::EConvertError code, std::string_view reason = {}) {
            return std::invoke(on_error, code, reason);
        };


        std::string_view s = text;
        int year = 0, month = 0, day = 0;

        size_t year_digits = count_digits(s);

        if (year_digits < 4 || year_digits > 5)
            return fail(ers::EConvertError::MalformedDate, "bad year");


        read_digits(s, year_digits, year);

        if (year == 0)
            return fail(ers::EConvertError::MalformedDate, "there is no year zero");


        bool ok = read_char(s, '-')
            && read_digits(s, 2, month)
            && read_char(s, '-')
            && read_digits(s, 2, day);

        if (!ok)
            return fail(ers::EConvertError::MalformedDate);

        if (read_char(s, ' ')) {
            if (s != "BC")
                return fail(ers::EConvertError::MalformedDate);

            s = {};
            year = 1 - year;
        }

        if (!s.empty())
            return fail(ers::EConvertError::MalformedDate, "trailing characters");


        std::chrono::year_month_day ymd {
            std::chrono::year(year),
            std::chrono::month(month),
            std::chrono::day(day),
        };

        if (!ymd.ok())
            return fail(ers::EConvertError::MalformedDate, "field out of range");

        return ers::date_t(ymd);
    }
}


ers::date_t ers::impl::to_date(std::string_view text) {
    return parse_pg_date(text, [text](EConvertError code, std::string_view reason) -> date_t {
        throw_parse_error(code, text, reason);
        std::unreachable();
    });
}

ers::Result<ers::date_t> ers::impl::try_date(std::string_view text) {
    return parse_pg_date(text, [text](EConvertError code, std::string_view reason) -> Result<date_t> {
        return make_error(code, "{}", describe_parse_error(text, reason));
    });
}

ers::maybe<ers::date_t> ers::impl::maybe_date(std::string_view text) {
    return parse_pg_date(text, [](EConvertError, std::string_view) -> maybe<date_t> {
        return none;
    });
}
