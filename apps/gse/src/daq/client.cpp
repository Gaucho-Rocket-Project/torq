#include "daq/client.hpp"

#include <errno.h>
#include <string.h>

namespace gse::daq {

int Client::prepare(messaging::Command command, char* output, size_t capacity,
                    uint32_t& id, int64_t now_ms)
{
    using messaging::Command;
    if (command == Command::STATUS) {
        const uint32_t status_id = status_pending_ ? status_id_ : next_id_;
        const messaging::Message request{status_id, messaging::MessageType::REQUEST,
                                        messaging::Result::NONE, command};
        const int length = protocol::encode(request, output, capacity);
        if (length < 0) { return length; }
        if (!status_pending_) { ++next_id_; }
        status_id_ = id = status_id;
        status_pending_ = true;
        status_sent_ms_ = now_ms;
        return length;
    }
    if (command != Command::START_LOGGING && command != Command::STOP_LOGGING &&
        command != Command::EJECT_SD) {
        return -EINVAL;
    }
    if (pending_ && command != request_.command) {
        return -EBUSY;
    }
    const messaging::Message request = pending_ ? request_ : messaging::Message{
        next_id_, messaging::MessageType::REQUEST, messaging::Result::NONE, command};
    const int length = protocol::encode(request, output, capacity);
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
    length_ = 0;
    discard_ = true;
}

Client::Received Client::receive(uint8_t byte, messaging::Message& message, int64_t now_ms)
{
    if (discard_) {
        if (byte == '\n') {
            discard_ = false;
        }
        return Received::None;
    }
    if (length_ == sizeof(frame_) - 1) {
        length_ = 0;
        discard_ = byte != '\n';
        return Received::Invalid;
    }
    frame_[length_++] = static_cast<char>(byte);
    if (byte != '\n') {
        return Received::None;
    }

    const size_t length = length_;
    length_ = 0;
    if (length == 1 || (length == 2 && frame_[0] == '\r')) {
        return Received::None;
    }
    if ((length == 10 && memcmp(frame_, "heartbeat\n", 10) == 0) ||
        (length == 11 && memcmp(frame_, "heartbeat\r\n", 11) == 0)) {
        last_heartbeat_ms_ = now_ms;
        return Received::Heartbeat;
    }
    messaging::LoadCell load;
    if (protocol::decode(frame_, length, load)) {
        load_cell_ = load;
        return Received::LoadCell;
    }
    messaging::Sensors sensors;
    if (protocol::decode(frame_, length, sensors)) {
        sensors_ = sensors;
        return Received::Sensors;
    }
    messaging::Status status;
    if (protocol::decode(frame_, length, status)) {
        if (!status_pending_ || status.request_id != status_id_) {
            message = {status.request_id, messaging::MessageType::UNKNOWN, messaging::Result::NONE};
            return Received::Unmatched;
        }
        status_ = status;
        status_pending_ = false;
        return Received::Status;
    }
    if (!protocol::decode(frame_, length, message) ||
        message.type == messaging::MessageType::REQUEST) {
        return Received::Invalid;
    }
    if (!pending_ || message.request_id != request_.request_id) {
        return Received::Unmatched;
    }
    if (message.type != messaging::MessageType::ACCEPTED) {
        pending_ = false;
    }
    return Received::Reply;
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
