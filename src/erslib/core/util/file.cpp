#include "erslib/core/util/file.hpp"

// std
#include <fstream>
#include <system_error>

// ers
#include <erslib/core/exception/filesystem_error.hpp>


std::string ers::impl::util::read_file(const std::filesystem::path& path) {
    auto result = try_read_file(path);

    if (!result)
        throw make_path_error("{}", result.error().to_string(true));

    return std::move(*result);
}

ers::Result<std::string> ers::impl::util::try_read_file(const std::filesystem::path& path) {
    auto io_error = std::make_error_code(std::errc::io_error);
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    
    if (!file) {
        return make_error(io_error, "could not open file '{}'",
            path.string());
    }


    auto size = file.tellg();

    if (size < 0) {
        return make_error(io_error, "could not determine size of file '{}'",
            path.string());
    }


    std::string chars(size, '\0');

    file.seekg(0);
    file.read(chars.data(), size);

    if (!file) {
        return make_error(io_error, "could not read file '{}'",
            path.string());
    }

    return chars;
}

ers::maybe<std::string> ers::impl::util::maybe_read_file(const std::filesystem::path& path) {
    auto result = try_read_file(path);

    if (!result)
        return none;

    return std::move(*result);
}
