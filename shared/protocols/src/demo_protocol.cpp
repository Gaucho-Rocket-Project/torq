#include "demo_protocol.hpp"

#include <string.h>

namespace protocol {

namespace {

struct MessageEntry {
    Message message;
    const char* text;
};

constexpr MessageEntry messages[] = {
    {Message::PING,     "PING"},
    {Message::PONG,     "PONG"},
    {Message::DEMO_ON,  "DEMO_ON"},
    {Message::DEMO_OFF, "DEMO_OFF"},
    {Message::ACK,      "ACK"},
    {Message::NACK,     "NACK"}
};

} // namespace

const char* encode(Message message)
{
    for (const auto& entry : messages) {
        if (entry.message == message) {
            return entry.text;
        }
    }

    return "UNKNOWN";
}

Message decode(const char* data, size_t length)
{
    if (data == nullptr || length == 0) {
        return Message::UNKNOWN;
    }

    while (length > 0 &&
           (data[length - 1] == '\r' ||
            data[length - 1] == '\n')) {
        --length;
    }

    for (const auto& entry : messages) {
        if (length == strlen(entry.text) &&
            memcmp(data, entry.text, length) == 0) {
            return entry.message;
        }
    }

    return Message::UNKNOWN;
}

} // namespace protocol