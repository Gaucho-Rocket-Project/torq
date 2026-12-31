#ifndef APP_FSM_UART_HPP
#define APP_FSM_UART_HPP

#include "typed_packet.hpp"
#include "parser.hpp"
#include "cobs.hpp"

#include <zephyr/kernel.h>

#include <array>
#include <cstddef>
#include <cstdint>

class UART;
class FSM;

// The sole UART RX consumer.
// Call both methods from the FSM owner thread.
class FsmUart {
public:
    FsmUart(UART& uart, k_mutex& tx_mutex, FSM& fsm)
        : uart_(uart), tx_mutex_(tx_mutex), fsm_(fsm) {}

    FsmUart(const FsmUart&) = delete;
    FsmUart& operator=(const FsmUart&) = delete;

    void poll();

    // Call after FSM::step() to report the operation's outcome.
    void update();

private:
    static constexpr size_t RX_PACKET_CAPACITY =
        protocol::PACKET_HEADER_SIZE +
        messaging::MESSAGE_PAYLOAD_SIZE +
        protocol::PACKET_CRC_SIZE;

    static constexpr size_t RX_FRAME_CAPACITY =
        protocol::cobs::encoded_capacity(
            RX_PACKET_CAPACITY
        );

    UART& uart_;
    k_mutex& tx_mutex_;
    FSM& fsm_;

    std::array<uint8_t, RX_FRAME_CAPACITY> frame_{};

    protocol::StreamParser parser_{frame_, 0x00};

    bool discard_ = false;
    bool have_request_ = false;
    bool pending_ = false;

    messaging::Message request_{};
    messaging::Message response_{};

    void handle(const messaging::Message& message);
    void reply(const messaging::Message& message);
    void reply_status(uint32_t id);

    void send_frame(
        const uint8_t* buffer,
        int length
    );
};

#endif // APP_FSM_UART_HPP