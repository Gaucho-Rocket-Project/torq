#include "daq/control.hpp"
#include "daq/client.hpp"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <cerrno>
using namespace protocol;
using namespace gse::daq;
int main()
{
    Control bridge;
    Client client(1000);
    ControlReply reply;
    char frame[128];
    uint32_t uart_id = 0;
    unsigned transmissions = 0;
    const auto request = [&](uint32_t id, Command command) {
        if (bridge.request(id, command, client.awaiting_reply(), reply)) {
            const int length = client.prepare(command, frame, sizeof(frame), uart_id, 0);
            reply = bridge.submitted(length < 0 ? length : 0, uart_id);
            if (length > 0) { ++transmissions; }
        }
    };
    const auto receive = [&](const char* data) {
        Message message{};
        for (; *data; ++data) {
            if (client.receive(*data, message) == Client::Received::Reply) { bridge.receive(message); }
        }
    };
    request(42, Command::START_LOGGING);
    assert(reply.stage == ControlStage::Queued && uart_id == 1000 && transmissions == 1);
    request(43, Command::STOP_LOGGING);
    assert(reply.stage == ControlStage::Rejected && reply.result == Result::INVALID_STATE);
    request(42, Command::EJECT_SD);
    assert(reply.result == Result::INVALID_REQUEST && transmissions == 1);
    receive("999,COMPLETED,SUCCESS\n");
    assert(!bridge.take_reply(reply) && bridge.pending());
    receive("1000,ACCEPTED,NONE\n");
    assert(bridge.take_reply(reply) && reply.stage == ControlStage::Accepted);
    request(42, Command::START_LOGGING);
    assert(uart_id == 1000 && transmissions == 2 && reply.stage == ControlStage::Accepted);
    bridge.timeout(999); assert(!bridge.take_reply(reply));
    bridge.timeout(1000);
    assert(bridge.take_reply(reply) && reply.stage == ControlStage::Timeout && bridge.pending());
    request(42, Command::START_LOGGING);
    assert(uart_id == 1000 && reply.stage == ControlStage::Queued);
    receive("1000,COMPLETED,SUCCESS\n");
    assert(bridge.take_reply(reply) && reply.request_id == 42 && reply.stage == ControlStage::Completed);
    assert(reply.result == Result::SUCCESS && !bridge.pending());
    const auto sent = transmissions;
    request(42, Command::START_LOGGING); // Lost network final reply: replay, no UART command.
    assert(reply.stage == ControlStage::Completed && transmissions == sent);
    request(44, Command::STOP_LOGGING);
    assert(uart_id == 1001);
    receive("1001,REJECTED,INVALID_STATE\n");
    assert(bridge.take_reply(reply) && reply.stage == ControlStage::Rejected && !bridge.pending());
    request(45, Command::EJECT_SD);
    receive("1002,FAILED,INTERNAL_ERROR\n");
    assert(bridge.take_reply(reply) && reply.stage == ControlStage::Failed && !bridge.pending());
    request(46, Command::EJECT_SD);
    receive("1003,COMPLETED,SUCCESS\n");
    assert(bridge.take_reply(reply) && reply.command == Command::EJECT_SD && reply.stage == ControlStage::Completed);
    request(47, Command::STATUS);
    assert(reply.result == Result::INVALID_REQUEST);
    Control unavailable;
    assert(unavailable.request(1, Command::START_LOGGING, false, reply));
    reply = unavailable.submitted(-ENODEV, 0);
    assert(reply.stage == ControlStage::Rejected && reply.result == Result::INTERNAL_ERROR && !unavailable.pending());
    Control shell_busy;
    assert(!shell_busy.request(1, Command::START_LOGGING, true, reply));
    assert(reply.result == Result::INVALID_STATE && !shell_busy.pending());
    std::puts("Remote DAQ control bridge tests passed");
}
