#pragma once

// std
#include <filesystem>
#include <string>

// ers
#include <erslib/core/type/maybe.hpp>
#include <erslib/core/type/result.hpp>

// export
#include <erslib/export.hpp>


namespace ers::impl::util {
    ERSLIB_EXPORT std::string read_file(const std::filesystem::path& path);
    ERSLIB_EXPORT Result<std::string> try_read_file(const std::filesystem::path& path);
    ERSLIB_EXPORT maybe<std::string> maybe_read_file(const std::filesystem::path& path);
}
