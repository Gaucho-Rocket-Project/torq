#include "daq/client.hpp"
#include "frame.hpp"

#include <array>
#include <cerrno>
#include <span>

namespace gse::daq {

namespace {

int encode_message(
    const messaging::Message& message,
    std::span<uint8_t> output
)
{
    constexpr size_t payload_size =
        messaging::MESSAGE_PAYLOAD_SIZE;

    constexpr size_t packet_size =
        protocol::PACKET_HEADER_SIZE +
        payload_size +
        protocol::PACKET_CRC_SIZE;

    std::array<uint8_t, payload_size> payload{};
    std::array<uint8_t, packet_size> workspace{};

    protocol::PacketView packet{};

    const int length = messaging::make_packet(
        message,
        payload,
        packet
    );

    if (length < 0) {
        return length;
    }

    return protocol::encode_frame(
        packet,
        workspace,
        output
    );
}

} // namespace

void Client::reset(uint32_t first_id)
{
    next_id_ = first_id;

    status_pending_ = false;
    status_id_ = 0;
    status_sent_ms_ = 0;
    last_heartbeat_ms_ = -1;

    status_ = {};
    sensors_ = {};
    load_cell_ = {};
    request_ = {};

    pending_ = false;
    timeout_reported_ = false;
    last_send_ms_ = 0;

    frame_.fill(0);
    parser_.reset();

    discard_ = false;
}

int Client::prepare(
    messaging::Command command,
    uint8_t* output,
    size_t capacity,
    uint32_t& id,
    int64_t now_ms
)
{
    using messaging::Command;

    if (command == Command::STATUS) {
        const uint32_t status_id = status_pending_ 
            ? status_id_ 
            : next_id_;
        
        const messaging::Message request{
            status_id, 
            messaging::MessageType::REQUEST,
            messaging::Result::NONE, command
        };

        const int length = encode_message(
            request,
            std::span<uint8_t>(output, capacity)
        );
        if (length < 0) {
            return length;
        } 
        if (!status_pending_) {
            ++next_id_;
        }

        status_id_ = id = status_id;
        status_pending_ = true;
        status_sent_ms_ = now_ms;
        return length;
    }
    if (command != Command::START_LOGGING && 
        command != Command::STOP_LOGGING && 
        command != Command::EJECT_SD) {
        return -EINVAL;
    }
    if (pending_ && command != request_.command) {
        return -EBUSY;
    }
    const messaging::Message request = pending_ 
        ? request_ 
        : messaging::Message{next_id_,
                             messaging::MessageType::REQUEST,
                             messaging::Result::NONE, command};

    const int length = encode_message(
        request,
        std::span<uint8_t>(output, capacity)
    );
    if (length < 0) {
        return length;
    }
    if (!pending_) {
        ++next_id_;
    }

    request_ = request;
    pending_ = true;
    timeout_reported_ = false;
    last_send_ms_ = now_ms;
    id = request.request_id;
    return length;
}

void Client::invalidate()
{
    parser_.reset();
    discard_ = true;
}

Client::Received Client::receive(
    uint8_t byte,
    messaging::Message& message,
    int64_t now_ms
)
{
    // Recover from UART-level receive loss.
    if (discard_) {
        if (byte == 0x00) {
            discard_ = false;
        }

        return Received::None;
    }

    // Collect a complete binary frame.
    const auto result = parser_.push(byte);

    switch (result) {
    case protocol::StreamResult::INCOMPLETE:
    case protocol::StreamResult::EMPTY_FRAME:
        return Received::None;

    case protocol::StreamResult::BUFFER_OVERFLOW:
        return Received::Invalid;

    case protocol::StreamResult::COMPLETE:
        break;
    }

    // Decode and verify the packet.
    std::array<uint8_t, RX_PACKET_CAPACITY> workspace{};

    protocol::PacketView packet{};

    if (!protocol::decode_frame(parser_.frame(),
                                workspace,
                                packet)) {
        return Received::Invalid;
    }

    if (packet.header.version !=
        messaging::INTERFACE_VERSION) {
        return Received::Invalid;
    }

    const auto type = static_cast<messaging::PacketType>(
        packet.header.type
    );

    switch (type) {
    case messaging::PacketType::HEARTBEAT: {
        messaging::Heartbeat heartbeat{};

        if (!messaging::decode_packet(packet, 
                                      heartbeat)) {
            return Received::Invalid;
        }

        last_heartbeat_ms_ = now_ms;

        return Received::Heartbeat;
    }

    case messaging::PacketType::SENSORS: {
        if (!messaging::decode_packet(packet, 
                                      sensors_)) {
            return Received::Invalid;
        }

        return Received::Sensors;
    }

    case messaging::PacketType::LOAD_CELL: {
        if (!messaging::decode_packet(packet, 
                                      load_cell_)) {
            return Received::Invalid;
        }

        return Received::LoadCell;
    }

    case messaging::PacketType::STATUS: {
        messaging::Status status{};

        if (!messaging::decode_packet(packet, 
                                      status)) {
            return Received::Invalid;
        }

        // Preserve the existing status correlation behavior.
        if (!status_pending_ ||
            status.request_id != status_id_) {
            message = {
                status.request_id,
                messaging::MessageType::UNKNOWN,
                messaging::Result::NONE
            };

            return Received::Unmatched;
        }

        status_ = status;
        status_pending_ = false;

        return Received::Status;
    }

    case messaging::PacketType::MESSAGE: {
        messaging::Message response{};

        if (!messaging::decode_packet(packet, 
                                      response)) {
            return Received::Invalid;
        }

        if (response.type ==
            messaging::MessageType::REQUEST) {
            return Received::Invalid;
        }

        message = response;

        // Preserve existing logging-response tracking.
        if (!pending_ ||
            message.request_id != request_.request_id) {
            return Received::Unmatched;
        }

        if (message.type !=
            messaging::MessageType::ACCEPTED) {
            pending_ = false;
        }

        return Received::Reply;
    }

    case messaging::PacketType::UNKNOWN:
    default:
        return Received::Invalid;
    }
}

bool Client::status_timed_out(int64_t now_ms)
{
    if (!status_pending_ || now_ms - status_sent_ms_ < 5000) { return false; }
    status_pending_ = false;
    return true;
}

bool Client::timed_out(int64_t now_ms, uint32_t& id)
{
    if (!pending_ || timeout_reported_ || now_ms - last_send_ms_ < 30000) {
        return false;
    }
    timeout_reported_ = true;
    id = request_.request_id;
    return true;
}

} // namespace gse::daq
