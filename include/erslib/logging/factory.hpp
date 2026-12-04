#pragma once

// std
#include <string>

// quill
#include <quill/core/LogLevel.h>
#include <quill/Logger.h>

// ers
#include <erslib/core/filesystem.hpp>
#include <erslib/core/type/general.hpp>

// export
#include <erslib/export.hpp>


namespace ers::impl::logging {
    struct logger_options_t {
        std::string name = "main";
        fs::path file = "logs/latest.log";
        std::string pattern = "%(time) [%(thread_id)] [%(log_level)] %(message)";
        std::string timestamp = "%H:%M:%S";
        size_t max_file_mib = 5;
        u32 max_files = 10;
        bool mirror_to_console = true;
        quill::LogLevel level = quill::LogLevel::TraceL1;
    };


    ERSLIB_EXPORT quill::Logger* make_logger(const logger_options_t& options = {});
    ERSLIB_EXPORT void set_assert_logger(quill::Logger* logger) noexcept;
}

namespace ers::logging {
    using impl::logging::logger_options_t;
    using impl::logging::make_logger;
    using impl::logging::set_assert_logger;
}
