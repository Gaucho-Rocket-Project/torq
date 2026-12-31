#include "daq/control.hpp"
#include <errno.h>

namespace gse::daq {
bool Control::request(uint32_t id, messaging::Command command, bool uart_busy, ControlReply& reply)
{
    reply = {id, command, ControlStage::Rejected, messaging::Result::INVALID_REQUEST};
    if (command != messaging::Command::START_LOGGING && command != messaging::Command::STOP_LOGGING &&
        command != messaging::Command::EJECT_SD) { return false; }
    if (have_request_ && id == reply_.request_id) {
        if (command != reply_.command) { return false; }
        reply = reply_;
        return pending_; // Retry must use the UART client's existing pending ID.
    }
    if (pending_ || uart_busy) {
        reply.result = messaging::Result::INVALID_STATE;
        return false;
    }
    have_request_ = pending_ = true;
    dirty_ = false;
    reply_ = {id, command, ControlStage::Queued, messaging::Result::NONE};
    reply = reply_;
    return true;
}

ControlReply Control::submitted(int error, uint32_t uart_id)
{
    if (error < 0) {
        pending_ = false;
        reply_.stage = ControlStage::Rejected;
        reply_.result = error == -EBUSY ? messaging::Result::INVALID_STATE : messaging::Result::INTERNAL_ERROR;
    } else {
        uart_id_ = uart_id;
        if (reply_.stage == ControlStage::Timeout) { reply_.stage = ControlStage::Queued; }
    }
    return reply_;
}

void Control::receive(const messaging::Message& message)
{
    if (!pending_ || message.request_id != uart_id_) { return; }
    switch (message.type) {
    case messaging::MessageType::ACCEPTED: reply_.stage = ControlStage::Accepted; break;
    case messaging::MessageType::COMPLETED: reply_.stage = ControlStage::Completed; pending_ = false; break;
    case messaging::MessageType::FAILED: reply_.stage = ControlStage::Failed; pending_ = false; break;
    case messaging::MessageType::REJECTED: reply_.stage = ControlStage::Rejected; pending_ = false; break;
    default: return;
    }
    reply_.result = message.result;
    dirty_ = true;
}
void Control::timeout(uint32_t uart_id)
{
    if (!pending_ || uart_id != uart_id_) { return; }
    reply_.stage = ControlStage::Timeout;
    reply_.result = messaging::Result::NONE;
    dirty_ = true; // Unknown outcome remains pending and retryable.
}
bool Control::take_reply(ControlReply& reply)
{
    if (!dirty_) { return false; }
    reply = reply_;
    dirty_ = false;
    return true;
}
}
