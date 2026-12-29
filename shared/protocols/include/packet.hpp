#ifndef PROTOCOL_PACKET_HPP
#define PROTOCOL_PACKET_HPP

#include <stdint.h>
#include <stddef.h>

namespace protocol {

struct PacketHeader {
    uint8_t version{};
    uint8_t type{};
    uint16_t payload_length{};
};

struct PacketView {
    PacketHeader header{};
    const uint8_t* payload{};
};

} // namespace protocol

#endif // PROTOCOL_PACKET_HPP