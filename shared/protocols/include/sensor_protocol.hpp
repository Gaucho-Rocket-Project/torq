#pragma once
#include <stdint.h>
#include <stddef.h>

namespace protocol {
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
inline constexpr size_t SENSOR_FRAME_CAPACITY = 256;
int encode(const Sensors& sensors, char* buffer, size_t capacity);
bool decode(const char* buffer, size_t length, Sensors& sensors);
} // namespace protocol
