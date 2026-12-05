#pragma once
#include "control/relay_state.hpp"

namespace gse::relay {
struct Status {
    uint32_t next_token;
    uint32_t request_token;
    uint32_t remaining_ms;
    control::RelayOutput output;
    control::RelayResult result;
};
int initialize();
Status request(uint32_t token, uint32_t duration_ms);
Status status();
} // namespace gse::relay
