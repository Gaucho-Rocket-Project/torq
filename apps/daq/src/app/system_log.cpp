#include "app/system_log.hpp"

#include <zephyr/logging/log.h>

#include <stdarg.h>
#include <stdio.h>

LOG_MODULE_REGISTER(system_log, LOG_LEVEL_INF);

namespace {

constexpr size_t MAX_MESSAGE_LENGTH = 200;

auto& sd = storage::SDCard::instance();

const char* filename(const char* path)
{
    const char* name = strrchr(path, '/');
    return name ? name + 1 : path;
}

} // namespace

namespace system_log {

void write_at(
    storage::LogLevel level,
    const char* file,
    int line,
    const char* format,
    ...
)
{
    char message[MAX_MESSAGE_LENGTH]{};

    size_t offset = 0;

    // Include source location for error messages.
    if (level == storage::LogLevel::Error) {
        const int ret = snprintf(
            message,
            sizeof(message),
            "[%s:%d] ",
            filename(file),
            line
        );

        if (ret < 0 ||
            static_cast<size_t>(ret) >= sizeof(message)) {
            LOG_ERR("Source location formatting failed");
            return;
        }

        offset = static_cast<size_t>(ret);
    }

    // Format the user-provided message.
    va_list args;
    va_start(args, format);

    const int ret = vsnprintf(
        message + offset,
        sizeof(message) - offset,
        format,
        args
    );

    va_end(args);

    if (ret < 0) {
        LOG_ERR("System log formatting failed");
        return;
    }

    // Forward to the Zephyr logging subsystem.
    switch (level) {

    case storage::LogLevel::Info:
        LOG_INF("%s", message);
        break;

    case storage::LogLevel::Warning:
        LOG_WRN("%s", message);
        break;

    case storage::LogLevel::Error:
        LOG_ERR("%s", message);
        break;
    }

    if(!sd.ready()) {
        return;
    }

    // Forward to persistent SD card logging.
    (void)sd.log(level, message);
}
} // namespace system_log