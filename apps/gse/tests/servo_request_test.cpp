#include "control/servo_request.hpp"
#include <cassert>
#include <limits>
#include <cstdio>
int main()
{
    uint32_t channel = 99, pulse = 99;
    for (unsigned i = 1; i <= 4; ++i) {
        assert(gse::control::decode_servo_request(i, 500, channel, pulse));
        assert(channel == i && pulse == 500);
        assert(gse::control::decode_servo_request(i, 2500, channel, pulse));
        assert(channel == i && pulse == 2500);
    }
    const float invalid_channels[] = {0, -1, 5, 6, 1.5f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()};
    for (float value : invalid_channels) {
        channel = pulse = 99;
        assert(!gse::control::decode_servo_request(value, 1500, channel, pulse));
        assert(channel == 99 && pulse == 99);
    }
    const float invalid_pulses[] = {0, -1, 499, 2501, 1500.5f, 1e30f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()};
    for (float value : invalid_pulses) { assert(!gse::control::decode_servo_request(1, value, channel, pulse)); }
    std::puts("Four-servo request validation tests passed");
}
