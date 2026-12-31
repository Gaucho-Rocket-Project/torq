#ifndef PROTOCOL_FRAME_HPP
#define PROTOCOL_FRAME_HPP

#include "packet.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace protocol {

/**
 * @brief Calculate the maximum encoded frame capacity.
 *
 * Includes packet header, CRC, COBS overhead, and delimiter.
 * Returns zero if the packet is structurally invalid.
 */
[[nodiscard]] size_t frame_capacity(
    const PacketView& packet
) noexcept;

/**
 * @brief Encode a complete CRC-protected COBS frame.
 *
 * Workspace must accommodate the CRC-protected packet.
 * Payload, workspace, and output storage must not overlap.
 *
 * @return Encoded frame length including delimiter on success,
 *         negative errno on failure.
 */
[[nodiscard]] int encode_frame(
    const PacketView& packet,
    std::span<uint8_t> workspace,
    std::span<uint8_t> output
);

/**
 * @brief Decode and validate a complete COBS frame.
 *
 * Input must include the terminating delimiter.
 * Input and workspace storage must not overlap.
 *
 * The returned payload references workspace storage.
 * Packet remains unchanged on failure.
 * Workspace contents may change on failure.
 */
[[nodiscard]] bool decode_frame(
    std::span<const uint8_t> input,
    std::span<uint8_t> workspace,
    PacketView& packet
);

} // namespace protocol

#endif // PROTOCOL_FRAME_HPP