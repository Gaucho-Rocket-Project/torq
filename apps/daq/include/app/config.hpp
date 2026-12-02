#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include "drivers/thermocouples.hpp"

inline constexpr size_t THERMOCOUPLE_CONFIG_MAX_BYTES = 2048;

struct ConfigError {
    size_t line = 0;
    char message[96]{};
};

int parse_thermocouple_config(
    const char* text,
    size_t length,
    ThermocoupleConfig& output,
    ConfigError& error);

namespace storage {
class SDCard;
}

/**
 * @brief Load thermocouple configuration from storage.
 *
 * @param sd Initialized storage driver.
 * @param config Output thermocouple configuration.
 *
 * @return 0 on success, negative errno on failure.
 */
int load_tc_config(
    storage::SDCard& sd,
    ThermocoupleConfig& config
);

#endif // APP_CONFIG_H