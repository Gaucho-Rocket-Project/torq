#ifndef APP_SYSTEM_LOG_H
#define APP_SYSTEM_LOG_H

#include "drivers/sd.hpp"

namespace system_log {

/**
 * @brief Write a formatted system log with source location.
 *
 * @param level Message severity.
 * @param file Source file of the caller.
 * @param line Source line of the caller.
 * @param format printf-style format string.
 * @param ... Format arguments.
 */
void write_at(
    storage::LogLevel level,
    const char* file,
    int line,
    const char* format,
    ...
) __attribute__((format(printf, 4, 5)));

} // namespace system_log

#define SYS_LOG_INF(...) \
    system_log::write_at( \
        storage::LogLevel::Info, \
        __FILE__, __LINE__, __VA_ARGS__)

#define SYS_LOG_WRN(...) \
    system_log::write_at( \
        storage::LogLevel::Warning, \
        __FILE__, __LINE__, __VA_ARGS__)

#define SYS_LOG_ERR(...) \
    system_log::write_at( \
        storage::LogLevel::Error, \
        __FILE__, __LINE__, __VA_ARGS__)

#endif // APP_SYSTEM_LOG_H