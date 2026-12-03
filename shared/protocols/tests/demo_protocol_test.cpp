#include "demo_protocol.hpp"

#include <assert.h>
#include <string.h>

int main()
{
    using namespace protocol;

    assert(strcmp(encode(Message::PING), "PING") == 0);
    assert(decode("PING", 4) == Message::PING);
    assert(decode("PING\r\n", 6) == Message::PING);
    assert(decode("INVALID", 7) == Message::UNKNOWN);
    assert(decode(nullptr, 0) == Message::UNKNOWN);

    return 0;
}