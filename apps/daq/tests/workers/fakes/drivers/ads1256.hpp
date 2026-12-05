#pragma once
#include "worker_platform.hpp"
class ADS1256 {
public:
    struct Reading { int32_t raw=123, input_uv=73, force_mn=0; bool valid=true, force_valid=false, saturated=false; };
    int64_t next_us = 0;
    std::atomic<int> calls{0};
    std::atomic<bool> stalled{false};
    bool ready() const { return true; }
    int read(Reading& r) {
        ++calls; r = {};
        const auto now = k_uptime_ticks();
        if (stalled || now < static_cast<uint64_t>(next_us)) { r.valid=false; return -EAGAIN; }
        next_us = now + 10000;
        return 0;
    }
};
