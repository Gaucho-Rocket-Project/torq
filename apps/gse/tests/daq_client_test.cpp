#include "daq/client.hpp"

#include <cassert>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <string>

using gse::daq::Client;
using messaging::Command;
using Received = Client::Received;

static Received feed(Client& client, const char* text)
{
    messaging::Message message{};
    Received result = Received::None;
    for (; *text; ++text) {
        result = client.receive(static_cast<uint8_t>(*text), message);
    }
    return result;
}

int main()
{
    Client client(42);
    char output[128];
    uint32_t id = 0;
    const auto prepare = [&](Command command, int64_t now = 0) {
        return client.prepare(command, output, sizeof(output), id, now);
    };

    assert(prepare(Command::NONE) == -EINVAL);
    assert(client.prepare(Command::START_LOGGING, output, 2, id, 0) == -ENOSPC);
    assert(!client.awaiting_reply());
    assert(prepare(Command::START_LOGGING) > 0);
    assert(id == 42);
    assert(std::strcmp(output, "42,REQUEST,NONE,START_LOGGING\n") == 0);
    assert(prepare(Command::STOP_LOGGING) == -EBUSY);
    assert(feed(client, "42,ACCEPTED,NONE\r\n") == Received::Reply);
    assert(client.awaiting_reply());
    assert(feed(client, "41,COMPLETED,SUCCESS\n") == Received::Unmatched);
    assert(client.awaiting_reply());
    assert(feed(client, "heartbeat\r\n") == Received::Heartbeat);
    assert(feed(client, "heartbeat\n") == Received::Heartbeat);
    assert(feed(client, "\n\r\n") == Received::None);
    assert(feed(client, "42,REQUEST,NONE,START_LOGGING\n") == Received::Invalid);
    assert(feed(client, "42,COMPLETED,NONE\n") == Received::Invalid);
    assert(client.awaiting_reply());

    assert(!client.timed_out(29999, id));
    assert(client.timed_out(30000, id) && id == 42);
    assert(!client.timed_out(30001, id));
    assert(prepare(Command::EJECT_SD) == -EBUSY);
    assert(prepare(Command::START_LOGGING, 31000) > 0 && id == 42);
    assert(!client.timed_out(60999, id));
    assert(client.timed_out(61000, id));
    assert(feed(client, "42,COMPLETED,SUCCESS\n") == Received::Reply);
    assert(!client.awaiting_reply());
    assert(!client.timed_out(100000, id));
    assert(feed(client, "42,ACCEPTED,NONE\n") == Received::Unmatched);

    assert(prepare(Command::STOP_LOGGING) > 0 && id == 43);
    assert(std::strcmp(output, "43,REQUEST,NONE,STOP_LOGGING\n") == 0);
    // Fragmented input persists between calls; terminal replies need no preceding ACCEPTED.
    assert(feed(client, "43,COMPLETED,") == Received::None);
    assert(client.awaiting_reply());
    assert(feed(client, "SUCCESS\n") == Received::Reply);
    assert(prepare(Command::EJECT_SD) > 0 && id == 44);
    assert(std::strcmp(output, "44,REQUEST,NONE,EJECT_SD\n") == 0);
    assert(feed(client, "44,FAILED,INTERNAL_ERROR\n") == Received::Reply);
    assert(!client.awaiting_reply());
    assert(prepare(Command::EJECT_SD) > 0 && id == 45);
    assert(feed(client, "45,REJECTED,INVALID_STATE\n") == Received::Reply);
    assert(!client.awaiting_reply());

    assert(prepare(Command::EJECT_SD) > 0 && id == 46);
    assert(feed(client, std::string(protocol::SENSOR_FRAME_CAPACITY, 'x').c_str()) == Received::Invalid);
    assert(feed(client, "46,COMPLETED,SUCCESS\n") == Received::None);
    assert(client.awaiting_reply());
    assert(feed(client, "46,ACCEPTED,NONE\n") == Received::Reply);
    assert(feed(client, "46,COMPLETED,") == Received::None);
    client.invalidate();
    assert(feed(client, "SUCCESS\n") == Received::None);
    assert(client.awaiting_reply());
    assert(feed(client, "46,COMPLETED,SUCCESS\n") == Received::Reply);
    assert(!client.awaiting_reply());

    {
        Client monitor(100);
        messaging::Message message{};
        assert(monitor.heartbeat_age(2000) == -1);
        for (char c : std::string("heartbeat\r\n")) {
            monitor.receive(c, message, 2000);
        }
        assert(monitor.heartbeat_age(4500) == 2500);
        assert(monitor.prepare(Command::START_LOGGING, output, sizeof(output), id, 0) > 0);
        assert(id == 100);
        assert(monitor.prepare(Command::STATUS, output, sizeof(output), id, 0) > 0);
        assert(id == 101 && std::strcmp(output, "101,REQUEST,NONE,STATUS\n") == 0);
        assert(feed(monitor, "99,STATUS,IDLE,UNMOUNTED,NONE,0,0\n") == Received::Unmatched);
        assert(monitor.prepare(Command::STATUS, output, sizeof(output), id, 100) > 0 && id == 101);
        assert(feed(monitor, "101,STATUS,ERROR,UNMOUNTED,NONE,-5,-19\n") == Received::Status);
        assert(monitor.status().state == messaging::DaqState::ERROR);
        assert(monitor.status().error == -5 && monitor.status().sd_error == -19);
        assert(monitor.awaiting_reply()); // Query must not complete START_LOGGING.
        assert(feed(monitor, "101,STATUS,IDLE,UNMOUNTED,NONE,0,0\n") == Received::Unmatched);
        assert(!monitor.status_timed_out(9999));
        assert(monitor.prepare(Command::STATUS, output, sizeof(output), id, 10000) > 0 && id == 102);
        assert(!monitor.status_timed_out(14999));
        assert(monitor.status_timed_out(15000));
        assert(!monitor.status_timed_out(15001));
        assert(feed(monitor, "102,STATUS,IDLE,UNMOUNTED,NONE,0,0\n") == Received::Unmatched);
        assert(monitor.awaiting_reply());
        assert(feed(monitor, "100,COMPLETED,SUCCESS\n") == Received::Reply);
    }
    std::puts("GSE DAQ client tests passed");
}
