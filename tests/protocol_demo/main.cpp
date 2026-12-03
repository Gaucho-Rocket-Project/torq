#include <stdio.h>
#include <string.h>

#include "demo_protocol.hpp"

using protocol::Message;

namespace {

bool demo_active = false;

Message handle_message(Message message)
{
    switch (message) {
        case Message::PING:
            return Message::PONG;

        case Message::DEMO_ON:
            demo_active = true;
            return Message::ACK;

        case Message::DEMO_OFF:
            demo_active = false;
            return Message::ACK;

        default:
            return Message::NACK;
    }
}

} // namespace

int main()
{
    char buffer[64];

    while (fgets(buffer, sizeof(buffer), stdin)) {
        const auto message = protocol::decode(
            buffer,
            strlen(buffer)
        );

        const auto response = handle_message(message);

        printf("Response: %s\n",
               protocol::encode(response));

        printf("Demo state: %s\n",
               demo_active ? "ACTIVE" : "INACTIVE");
    }

    return 0;
}