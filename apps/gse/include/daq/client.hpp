#pragma once

#include "demo_protocol.hpp"
#include "sensor_protocol.hpp"

namespace gse::daq {

// UART-independent framing and request tracking. Caller serializes access.
class Client {
public:
    enum class Received { None, Heartbeat, Invalid, Reply, Unmatched, Status, Sensors, LoadCell };
    explicit Client(uint32_t first_id = 1) : next_id_(first_id) {}

    // Returns the encoded length, or negative errno. Retries retain the ID.
    int prepare(messaging::Command command, char* output, size_t capacity,
                uint32_t& id, int64_t now_ms);
    Received receive(uint8_t byte, messaging::Message& message, int64_t now_ms = 0);
    void invalidate();
    const messaging::LoadCell& load_cell() const { return load_cell_; }
    const messaging::Sensors& sensors() const { return sensors_; }
    const messaging::Status& status() const { return status_; }
    int64_t heartbeat_age(int64_t now_ms) const {
        return last_heartbeat_ms_ < 0 ? -1 : now_ms - last_heartbeat_ms_;
    }
    bool status_timed_out(int64_t now_ms);
    bool awaiting_reply() const { return pending_; }
    // Reports once per send; keeps the request pending so retries are safe.
    bool timed_out(int64_t now_ms, uint32_t& id);

private:
    uint32_t next_id_;
    bool status_pending_ = false;
    uint32_t status_id_ = 0;
    int64_t status_sent_ms_ = 0;
    int64_t last_heartbeat_ms_ = -1;
    messaging::Status status_{};
    messaging::Sensors sensors_{};
    messaging::LoadCell load_cell_{};
    messaging::Message request_{};
    bool pending_ = false;
    bool timeout_reported_ = false;
    int64_t last_send_ms_ = 0;
    char frame_[protocol::SENSOR_FRAME_CAPACITY]{};
    size_t length_ = 0;
    bool discard_ = false;
};

} // namespace gse::daq
