#pragma once
#include "demo_protocol.hpp"

namespace gse::daq {
enum class ControlStage : uint8_t { Queued, Accepted, Completed, Failed, Rejected, Timeout };
struct ControlReply {
    uint32_t request_id = 0;
    protocol::Command command = protocol::Command::NONE;
    ControlStage stage = ControlStage::Queued;
    protocol::Result result = protocol::Result::NONE;
};

// Caller serializes access with the UART client. Keeps the latest remote result
// independently of shell requests and sensor/status traffic.
class Control {
public:
    bool pending() const { return pending_; }
    // True: submit to UART then call submitted(). False: reply is ready to replay.
    bool request(uint32_t id, protocol::Command command, bool uart_busy, ControlReply& reply);
    ControlReply submitted(int error, uint32_t uart_id);
    void receive(const protocol::Message& message);
    void timeout(uint32_t uart_id);
    bool take_reply(ControlReply& reply);
private:
    bool have_request_ = false;
    bool pending_ = false;
    bool dirty_ = false;
    uint32_t uart_id_ = 0;
    ControlReply reply_{};
};
}
