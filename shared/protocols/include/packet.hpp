#ifndef PROTOCOL_PACKET_HPP
#define PROTOCOL_PACKET_HPP

#include <cstdint>
#include <cstddef>
#include <span>

namespace protocol {

inline constexpr size_t PACKET_HEADER_SIZE = 4;

struct PacketHeader {
    uint8_t version{};
    uint8_t type{};
    uint16_t payload_length{};
};

struct PacketView {
    PacketHeader header{};
    std::span<const uint8_t> payload{};
};

bool valid(const PacketView& packet);

} // namespace protocol

#endif // PROTOCOL_PACKET_HPP