#ifndef PROTOCOL_PACKET_HPP
#define PROTOCOL_PACKET_HPP

#include <cstdint>
#include <cstddef>
#include <limits>
#include <span>

namespace protocol {

inline constexpr size_t PACKET_HEADER_SIZE = 4;

inline constexpr size_t PACKET_MAX_PAYLOAD_SIZE =
    std::numeric_limits<uint16_t>::max();

struct PacketHeader {
    uint8_t version{};
    uint8_t type{};
    uint16_t payload_length{};
};

struct PacketView {
    PacketHeader header{};
    std::span<const uint8_t> payload{};
};

/**
 * @brief Validate packet structural consistency.
 */
[[nodiscard]] bool valid(const PacketView& packet) noexcept;

/**
 * @brief Calculate the unframed serialized size.
 *
 * Returns zero if the packet is structurally invalid.
 * Does not include CRC or COBS overhead.
 */
[[nodiscard]] size_t serialized_size(const PacketView& packet) noexcept;

} // namespace protocol

#endif // PROTOCOL_PACKET_HPP