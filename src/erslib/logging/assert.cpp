#include "erslib/logging/assert.hpp"

// std
#include <atomic>
#include <cstdlib>
#include <string>

// quill
#include <quill/LogMacros.h>
#include <quill/Logger.h>

// ers
#include <erslib/core/exception/impl.hpp>
#include <erslib/logging/factory.hpp>


// Details ---------------------------------------------------------------------

namespace {
    std::atomic<quill::Logger*> assert_logger = nullptr;

    quill::Logger* fallback_logger() {
        static quill::Logger* instance = ers::logging::make_logger({
            .name              = "assert",
            .file              = {},
            .mirror_to_console = true,
        });

        return instance;
    }
}


// Implementation --------------------------------------------------------------

void ers::impl::logging::set_assert_logger(quill::Logger* logger) noexcept {
    assert_logger.store(logger, std::memory_order_release);
}

void ers::impl::logging::assert_failed(std::string_view text, std::source_location where) noexcept {
    auto* logger = assert_logger.load(std::memory_order_acquire);

    if (!logger)
        logger = fallback_logger();

#ifdef _HAS_CPPTRACE
    std::string message = extend_with_trace(text, trace_config_t { .skip = 1 });
#else
    std::string message(text);
#endif

    LOG_CRITICAL(logger, "{}:{} [{}] {}", where.file_name(), where.line(), where.function_name(), message);

    // quill's backend is asynchronous: without the flush the message is lost on abort().
    logger->flush_log();

    std::abort();
}
