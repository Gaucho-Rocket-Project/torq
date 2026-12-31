#ifndef DAQ_CLIENT_HPP
#define DAQ_CLIENT_HPP

#include "typed_packet.hpp"
#include "parser.hpp"
#include "cobs.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace gse::daq {

// UART-independent framing and request tracking.
// Caller serializes access.
class Client {
public:
    enum class Received {
        None,
        Heartbeat,
        Invalid,
        Reply,
        Unmatched,
        Status,
        Sensors,
        LoadCell
    };

    explicit Client(uint32_t first_id = 1)
        : next_id_(first_id) {}

    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;

    void reset(uint32_t first_id);

    int prepare(
        messaging::Command command,
        uint8_t* output,
        size_t capacity,
        uint32_t& id,
        int64_t now_ms
    );

    Received receive(
        uint8_t byte,
        messaging::Message& message,
        int64_t now_ms = 0
    );

    void invalidate();

    const messaging::LoadCell& load_cell() const
    {
        return load_cell_;
    }

    const messaging::Sensors& sensors() const
    {
        return sensors_;
    }

    const messaging::Status& status() const
    {
        return status_;
    }

    int64_t heartbeat_age(int64_t now_ms) const
    {
        return last_heartbeat_ms_ < 0
            ? -1
            : now_ms - last_heartbeat_ms_;
    }

    bool status_timed_out(int64_t now_ms);

    bool awaiting_reply() const
    {
        return pending_;
    }

    bool timed_out(int64_t now_ms, uint32_t& id);

private:
    // Maximum payload size supported by the interface.
    static constexpr size_t MAX_PAYLOAD_SIZE =
        std::max({
            messaging::HEARTBEAT_PAYLOAD_SIZE,
            messaging::MESSAGE_PAYLOAD_SIZE,
            messaging::STATUS_PAYLOAD_SIZE,
            messaging::SENSORS_PAYLOAD_SIZE,
            messaging::LOAD_CELL_PAYLOAD_SIZE
        });

    static constexpr size_t RX_PACKET_CAPACITY =
        protocol::PACKET_HEADER_SIZE +
        MAX_PAYLOAD_SIZE +
        protocol::PACKET_CRC_SIZE;

    static constexpr size_t RX_FRAME_CAPACITY =
        protocol::cobs::encoded_capacity(
            RX_PACKET_CAPACITY
        );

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

    std::array<uint8_t, RX_FRAME_CAPACITY> frame_{};

    protocol::StreamParser parser_{frame_, 0x00};

    bool discard_ = false;
};

} // namespace gse::daq

#endif // DAQ_CLIENT_HPP