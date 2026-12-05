#pragma once

#include <cstdint>

namespace gse::control {

// Values match MAV_RESULT and RELAY_OUTPUT_STATE in the wire protocol.
enum class RelayOutput : uint8_t { Off = 0, On = 1, Fault = 2 };
enum class RelayResult : uint8_t { Accepted = 0, Busy = 1, Denied = 2, Failed = 4 };
constexpr uint32_t RELAY_MAX_MS = 60000;

// Call under the platform lock. SetOutput must be nonblocking and return 0 on success.
// GSE-issued tokens prevent a delayed/repeated ON packet from starting another pulse.
class RelayState {
public:
    explicit RelayState(uint32_t token = 0) : next_token(token) {}

    template<class SetOutput>
    RelayResult request(uint32_t token, uint32_t duration_ms, int64_t now, SetOutput set) {
        request_token = token;
        if (duration_ms == 0) {
            // OFF is always available, even with a stale token; invalidate queued ONs.
            ++next_token;
            deadline = 0;
            output = set(false) == 0 ? RelayOutput::Off : RelayOutput::Fault;
            return result = output == RelayOutput::Off ? RelayResult::Accepted : RelayResult::Failed;
        }
        if (have_pulse_ && token == pulse_token_ && duration_ms == pulse_duration_) {
            return result = RelayResult::Accepted; // replay, never extend/restart
        }
        if (token != next_token) { return result = RelayResult::Denied; }
        ++next_token;
        if (duration_ms > RELAY_MAX_MS) { return result = RelayResult::Denied; }
        if (output == RelayOutput::On) { return result = RelayResult::Busy; }
        if (output == RelayOutput::Fault) { return result = RelayResult::Failed; }
        if (set(true) != 0) {
            set(false);
            output = RelayOutput::Fault;
            return result = RelayResult::Failed;
        }
        output = RelayOutput::On;
        deadline = now + duration_ms;
        have_pulse_ = true;
        pulse_token_ = token;
        pulse_duration_ = duration_ms;
        return result = RelayResult::Accepted;
    }

    template<class SetOutput>
    void expire(int64_t now, SetOutput set) {
        if (output != RelayOutput::On || now < deadline) { return; }
        output = set(false) == 0 ? RelayOutput::Off : RelayOutput::Fault;
        deadline = 0;
        if (output == RelayOutput::Fault) { result = RelayResult::Failed; }
    }

    uint32_t remaining(int64_t now) const {
        return output == RelayOutput::On && deadline > now ? static_cast<uint32_t>(deadline - now) : 0;
    }
    uint32_t next_token;
    uint32_t request_token = 0;
    RelayOutput output = RelayOutput::Off;
    RelayResult result = RelayResult::Accepted;
    int64_t deadline = 0;

private:
    bool have_pulse_ = false;
    uint32_t pulse_token_ = 0;
    uint32_t pulse_duration_ = 0;
};
} // namespace gse::control
