#ifndef PROTOCOL_PACKET_HPP
#define PROTOCOL_PACKET_HPP

#include <cstdint>
#include <cstddef>
#include <limits>
#include <span>

namespace protocol {

inline constexpr size_t PACKET_HEADER_SIZE = 4;
inline constexpr size_t PACKET_CRC_SIZE = 2;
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

/**
 * @brief Serialize a packet into caller-owned storage.
 *
 * Source payload and output storage must not overlap.
 * Output remains unchanged if validation fails or capacity
 * is insufficient.
 *
 * @return Number of serialized bytes on success,
 *         negative errno on failure.
 */
[[nodiscard]] int serialize(
    const PacketView& packet,
    std::span<uint8_t> output
);

/**
 * @brief Interpret a complete serialized packet.
 *
 * The returned payload references the input storage.
 * The caller must maintain the lifetime of that storage.
 * Output remains unchanged on failure.
 */
[[nodiscard]] bool deserialize(
    std::span<const uint8_t> input,
    PacketView& packet
);

/**
 * @brief Calculate the serialized packet size including CRC.
 *
 * Returns zero if the packet is structurally invalid.
 */
[[nodiscard]] size_t checked_serialized_size(
    const PacketView& packet
) noexcept;

/**
 * @brief Serialize a packet and append its CRC-16.
 *
 * Source payload and output storage must not overlap.
 *
 * @return Number of serialized bytes including CRC on success,
 *         negative errno on failure.
 */
[[nodiscard]] int serialize_checked(
    const PacketView& packet,
    std::span<uint8_t> output
);

/**
 * @brief Verify CRC and deserialize a complete packet.
 *
 * The returned payload references the input storage.
 * Output remains unchanged on failure.
 */
[[nodiscard]] bool deserialize_checked(
    std::span<const uint8_t> input,
    PacketView& packet
);

} // namespace protocol

#endif // PROTOCOL_PACKET_HPP