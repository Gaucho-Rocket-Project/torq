#include "app/fsm_uart.hpp"
#include "app/fsm.hpp"
#include "uart.hpp"
#include "drivers/sd.hpp"

#include "frame.hpp"

#include <zephyr/logging/log.h>

#include <array>
#include <cerrno>
#include <cstring>
#include <span>

LOG_MODULE_REGISTER(fsm_uart, LOG_LEVEL_INF);

using messaging::Command;
using messaging::MessageType;
using messaging::Result;

namespace {

// ============================================================
// Reply frame encoding
// ============================================================

template<messaging::PacketPayload T>
constexpr size_t reply_frame_capacity()
{
    constexpr size_t packet_size =
        protocol::PACKET_HEADER_SIZE +
        messaging::PacketTraits<T>::payload_size +
        protocol::PACKET_CRC_SIZE;

    return protocol::cobs::encoded_capacity(packet_size);
}

template<messaging::PacketPayload T>
int encode_reply(
    const T& value,
    std::span<uint8_t> output
)
{
    constexpr size_t payload_size =
        messaging::PacketTraits<T>::payload_size;

    constexpr size_t packet_size =
        protocol::PACKET_HEADER_SIZE +
        payload_size +
        protocol::PACKET_CRC_SIZE;

    std::array<uint8_t, payload_size> payload{};
    std::array<uint8_t, packet_size> workspace{};

    protocol::PacketView packet{};

    const int length = messaging::make_packet(
        value,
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

void FsmUart::reply(const messaging::Message& message)
{
    std::array<
        uint8_t,
        reply_frame_capacity<messaging::Message>()
    > buffer{};

    const int length = encode_reply(
        message,
        buffer
    );

    send_frame(buffer.data(), length);
}

void FsmUart::send_frame(
    const uint8_t* buffer,
    int length
)
{
    int ret = length;

    if (length > 0) {
        k_mutex_lock(
            &tx_mutex_,
            K_FOREVER
        );

        ret = uart_.write(
            buffer,
            static_cast<size_t>(length)
        );

        k_mutex_unlock(&tx_mutex_);
    }

    if (ret < 0) {
        LOG_WRN(
            "FSM reply could not be queued: %d",
            ret
        );
    }
}

void FsmUart::reply_status(uint32_t id)
{
    messaging::Status status;
    status.request_id = id;

    switch (fsm_.state()) {
    case FSM::State::IDLE: status.state = 
        messaging::DaqState::IDLE; 
        break;
    case FSM::State::LOGGING: status.state = 
        messaging::DaqState::LOGGING; 
        break;
    case FSM::State::STOPPING: status.state = 
        messaging::DaqState::STOPPING; 
        break;
    case FSM::State::ERROR: status.state = 
        messaging::DaqState::ERROR; 
        break;
    case FSM::State::EJECTED: status.state = 
        messaging::DaqState::EJECTED; 
        break;
    }
    
    const auto sd = storage::SDCard::instance().status();
    status.sd_mounted = sd.mounted;
    static_assert(
        sizeof(status.folder) == 
        sizeof(sd.session_directory)
    );
    
    memcpy(
        status.folder, 
        sd.session_directory, 
        sizeof(status.folder)
    );

    status.error = fsm_.last_error();
    status.sd_error = sd.last_write_error;
    
    std::array<
        uint8_t,
        reply_frame_capacity<messaging::Status>()
    > buffer{};

    const int length = encode_reply(
        status,
        buffer
    );

    send_frame(buffer.data(), length);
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
    const auto target = request_.command == Command::EJECT_SD 
        ? FSM::State::EJECTED
        : request_.command == Command::START_LOGGING 
            ? FSM::State::LOGGING
            : FSM::State::IDLE;

    // Entry actions can fail before the next step moves the FSM to ERROR.
    if (fsm_.last_error() < 0 
        || fsm_.state() == FSM::State::ERROR) {
        response_ = {
            request_.request_id, 
            MessageType::FAILED, 
            Result::INTERNAL_ERROR
        };

    } else if (fsm_.state() == target) {
        response_ = {
            request_.request_id, 
            MessageType::COMPLETED, 
            Result::SUCCESS
        };
        
    } else {
        return;
    }
    pending_ = false;
    reply(response_);
}

void FsmUart::poll()
{
    // Bound RX work so communication cannot starve FSM::step().
    for (unsigned i = 0; i < 256; ++i) {
        uint8_t byte{};

        const int ret = uart_.read_byte(byte);

        if (ret == -EOVERFLOW) {
            parser_.reset();
            discard_ = true;

            LOG_WRN(
                "UART receive loss; discarding through next delimiter"
            );

            continue;
        }

        if (ret < 0) {
            break;
        }

        if (discard_) {
            if (byte == 0x00) {
                discard_ = false;
            }

            continue;
        }

        const auto result = parser_.push(byte);

        switch (result) {
        case protocol::StreamResult::INCOMPLETE:
        case protocol::StreamResult::EMPTY_FRAME:
            continue;

        case protocol::StreamResult::BUFFER_OVERFLOW:
            LOG_WRN("Protocol frame too long");
            continue;

        case protocol::StreamResult::COMPLETE:
            break;
        }

        std::array<
            uint8_t,
            RX_PACKET_CAPACITY
        > workspace{};

        protocol::PacketView packet{};

        if (!protocol::decode_frame(
                parser_.frame(),
                workspace,
                packet)) {
            LOG_WRN("Invalid protocol frame");
            continue;
        }

        messaging::Message message{};

        if (!messaging::decode_packet(
                packet,
                message)) {
            LOG_WRN("Invalid message payload");
            continue;
        }

        handle(message);
    }
}