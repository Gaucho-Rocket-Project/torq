#ifndef MESSAGING_PAYLOAD_HPP
#define MESSAGING_PAYLOAD_HPP

#include "sensors.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace messaging {

// ============================================================
// Serialized payload sizes
// ============================================================

inline constexpr size_t LOAD_CELL_PAYLOAD_SIZE = 29;

// ============================================================
// Load cell payload codec
// ============================================================

/**
 * @brief Serialize a load cell sample.
 *
 * Output remains unchanged on validation or capacity failure.
 *
 * @return Serialized byte count on success,
 *         negative errno on failure.
 */
[[nodiscard]] int serialize_payload(
    const LoadCell& sample,
    std::span<uint8_t> output
);

/**
 * @brief Deserialize and validate a load cell sample.
 *
 * Input must contain exactly one complete payload.
 * Output remains unchanged on failure.
 */
[[nodiscard]] bool deserialize_payload(
    std::span<const uint8_t> input,
    LoadCell& sample
);

} // namespace messaging

#endif // MESSAGING_PAYLOAD_HPP