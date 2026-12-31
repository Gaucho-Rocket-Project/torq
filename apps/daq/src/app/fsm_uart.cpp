#include "app/fsm_uart.hpp"
#include "app/fsm.hpp"
#include "uart.hpp"
#include "drivers/sd.hpp"
#include <string.h>

#include <zephyr/logging/log.h>
#include <errno.h>

LOG_MODULE_REGISTER(fsm_uart, LOG_LEVEL_INF);

using messaging::Command;
using messaging::MessageType;
using messaging::Result;

void FsmUart::reply(const messaging::Message& message)
{
    char buffer[128];
    send_frame(buffer, protocol::encode(message, buffer, sizeof(buffer)));
}

void FsmUart::send_frame(const char* buffer, int ret)
{
    if (ret >= 0) {
        k_mutex_lock(&tx_mutex_, K_FOREVER);
        ret = uart_.write(reinterpret_cast<const uint8_t*>(buffer), ret);
        k_mutex_unlock(&tx_mutex_);
    }
    if (ret < 0) {
        LOG_WRN("FSM reply could not be queued: %d", ret);
    }
}

void FsmUart::reply_status(uint32_t id)
{
    messaging::Status status;
    status.request_id = id;
    switch (fsm_.state()) {
    case FSM::State::IDLE: status.state = messaging::DaqState::IDLE; break;
    case FSM::State::LOGGING: status.state = messaging::DaqState::LOGGING; break;
    case FSM::State::STOPPING: status.state = messaging::DaqState::STOPPING; break;
    case FSM::State::ERROR: status.state = messaging::DaqState::ERROR; break;
    case FSM::State::EJECTED: status.state = messaging::DaqState::EJECTED; break;
    }
    const auto sd = storage::SDCard::instance().status();
    status.sd_mounted = sd.mounted;
    static_assert(sizeof(status.folder) == sizeof(sd.session_directory));
    memcpy(status.folder, sd.session_directory, sizeof(status.folder));
    status.error = fsm_.last_error();
    status.sd_error = sd.last_write_error;
    char buffer[128];
    send_frame(buffer, protocol::encode(status, buffer, sizeof(buffer)));
}

void FsmUart::handle(const messaging::Message& message)
{
    // Responses are not commands; do not create reply loops with the peer.
    if (message.type != MessageType::REQUEST) {
        return;
    }
    if (message.command == Command::NONE) {
        reply({message.request_id, MessageType::REJECTED, Result::INVALID_REQUEST});
        return;
    }

    // Replay the latest accepted request's status without posting it again.
    if (have_request_ && message.request_id == request_.request_id) {
        if (message.command == request_.command) {
            reply(response_);
        } else {
            reply({message.request_id, MessageType::REJECTED, Result::INVALID_REQUEST});
        }
        return;
    }

    if (message.command == Command::STATUS) {
        reply_status(message.request_id);
        return;
    }

    const auto state = fsm_.state();
    const bool idle = state == FSM::State::IDLE || state == FSM::State::EJECTED;
    FSM::Event event;
    bool allowed = false;
    switch (message.command) {
    case Command::START_LOGGING:
        event = FSM::Event::START_LOGGING;
        allowed = idle;
        break;
    case Command::STOP_LOGGING:
        event = FSM::Event::STOP_LOGGING;
        allowed = state == FSM::State::LOGGING;
        break;
    case Command::EJECT_SD:
        event = FSM::Event::EJECT_SD;
        allowed = idle || state == FSM::State::LOGGING;
        break;
    default:
        reply({message.request_id, MessageType::REJECTED, Result::INVALID_REQUEST});
        return;
    }
    if (pending_ || !allowed || fsm_.last_error() < 0) {
        reply({message.request_id, MessageType::REJECTED, Result::INVALID_STATE});
        return;
    }

    const int ret = fsm_.post(event);
    if (ret < 0) {
        reply({message.request_id, MessageType::FAILED, Result::INTERNAL_ERROR});
        return;
    }

    request_ = message;
    response_ = {message.request_id, MessageType::ACCEPTED, Result::NONE};
    have_request_ = true;
    pending_ = true;
    reply(response_);
}

void FsmUart::update()
{
    if (!pending_) {
        return;
    }
    const auto target = request_.command == Command::EJECT_SD ? FSM::State::EJECTED
        : request_.command == Command::START_LOGGING ? FSM::State::LOGGING
        : FSM::State::IDLE;
    // Entry actions can fail before the next step moves the FSM to ERROR.
    if (fsm_.last_error() < 0 || fsm_.state() == FSM::State::ERROR) {
        response_ = {request_.request_id, MessageType::FAILED, Result::INTERNAL_ERROR};
    } else if (fsm_.state() == target) {
        response_ = {request_.request_id, MessageType::COMPLETED, Result::SUCCESS};
    } else {
        return;
    }
    pending_ = false;
    reply(response_);
}

void FsmUart::poll()
{
    // Bound RX work so a stream of commands cannot starve FSM::step().
    for (unsigned i = 0; i < 256; ++i) {
        uint8_t byte;
        const int ret = uart_.read_byte(byte);
        if (ret == -EOVERFLOW) {
            length_ = 0;
            discard_ = true;
            LOG_WRN("UART receive loss; discarding through next newline");
            continue;
        }
        if (ret < 0) {
            break;
        }
        if (discard_) {
            if (byte == '\n') {
                discard_ = false;
            }
            continue;
        }
        if (length_ == sizeof(frame_) - 1) {
            length_ = 0;
            discard_ = byte != '\n';
            LOG_WRN("Protocol frame too long");
            continue;
        }
        frame_[length_++] = static_cast<char>(byte);
        if (byte != '\n') {
            continue;
        }
        messaging::Message message{};
        const bool valid = protocol::decode(frame_, length_, message);
        length_ = 0;
        if (valid) {
            handle(message);
        } else {
            LOG_WRN("Invalid protocol frame");
        }
    }
}
