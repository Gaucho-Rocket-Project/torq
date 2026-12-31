#ifndef MESSAGING_SENSORS_HPP
#define MESSAGING_SENSORS_HPP

#include <stdint.h>

namespace messaging {

// ============================================================
// Load cell data
// ============================================================

enum LoadCellFlags : uint8_t {
    LOAD_RAW_VALID   = 1 << 0,
    LOAD_FORCE_VALID = 1 << 1,
    LOAD_SATURATED   = 1 << 2,
    LOAD_ENABLED     = 1 << 3
};

struct LoadCell {
    uint32_t sequence{};
    uint32_t time_boot_ms{};
    uint32_t sample_time_ms{};

    int32_t raw{};
    int32_t input_uv{};
    int32_t force_mn{};
    int32_t error{};

    uint8_t flags{};
};

// ============================================================
// Sensor data
// ============================================================

struct Sensors {
    uint32_t sequence{};
    uint32_t time_boot_ms{};
    uint32_t temperature_time_ms{};
    uint32_t pressure_time_ms{};
    uint32_t acceleration_time_ms{};

    int32_t temperature_mc[4]{};
    int32_t cold_junction_mc[4]{};
    int32_t pressure_ua[4]{};
    int32_t acceleration_mg[3]{};

    uint16_t pressure_raw[4]{};
    int16_t acceleration_raw[3]{};

    uint8_t tc_fault[4]{};

    uint8_t tc_enabled_mask{};
    uint8_t tc_valid_mask{};
    uint8_t cj_valid_mask{};
    uint8_t fault_valid_mask{};
    uint8_t pressure_valid_mask{};
    uint8_t acceleration_flags{};
    uint8_t logging{};
};

} // namespace messaging

#endif // MESSAGING_SENSORS_HPP