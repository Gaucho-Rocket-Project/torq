#pragma once
#include <stdint.h>
namespace gse::control {
inline constexpr unsigned SERVO_COUNT = 4;
inline constexpr uint32_t SERVO_MIN_US = 500;
inline constexpr uint32_t SERVO_MAX_US = 2500;

// Validate before converting floats to integers, including NaN and infinity.
inline bool decode_servo_request(float channel, float pulse, uint32_t& number, uint32_t& pulse_us)
{
    if (!(channel >= 1 && channel <= SERVO_COUNT) ||
        !(pulse >= SERVO_MIN_US && pulse <= SERVO_MAX_US)) { return false; }
    const auto candidate = static_cast<uint32_t>(channel);
    const auto width = static_cast<uint32_t>(pulse);
    if (candidate != channel || width != pulse) { return false; }
    number = candidate;
    pulse_us = width;
    return true;
}
}
