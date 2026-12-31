#ifndef APP_FSM_UART_HPP
#define APP_FSM_UART_HPP

#include "demo_protocol.hpp"
#include <zephyr/kernel.h>

class UART;
class FSM;

// The sole UART RX consumer. Call both methods from the FSM owner thread.
class FsmUart {
public:
    FsmUart(UART& uart, k_mutex& tx_mutex, FSM& fsm)
        : uart_(uart), tx_mutex_(tx_mutex), fsm_(fsm) {}

    void poll();
    void update(); // Call after FSM::step() to report the operation's outcome.

private:
    UART& uart_;
    k_mutex& tx_mutex_;
    FSM& fsm_;
    char frame_[128]{};
    size_t length_ = 0;
    bool discard_ = false;
    bool have_request_ = false;
    bool pending_ = false;
    messaging::Message request_{};
    messaging::Message response_{};

    void handle(const messaging::Message& message);
    void reply(const messaging::Message& message);
    void reply_status(uint32_t id);
    void send_frame(const char* buffer, int length);
};

#endif
