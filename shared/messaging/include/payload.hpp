#ifndef MESSAGING_PAYLOAD_HPP
#define MESSAGING_PAYLOAD_HPP

#include "sensors.hpp"
#include "messages.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace messaging {

// ============================================================
// Serialized payload sizes
// ============================================================

inline constexpr size_t LOAD_CELL_PAYLOAD_SIZE = 29;
inline constexpr size_t SENSORS_PAYLOAD_SIZE = 105;
inline constexpr size_t MESSAGE_PAYLOAD_SIZE = 7;
inline constexpr size_t STATUS_PAYLOAD_SIZE = 54;
inline constexpr size_t HEARTBEAT_PAYLOAD_SIZE = 4;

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

// ============================================================
// Sensors payload codec
// ============================================================

/**
 * @brief Serialize a sensor sample.
 *
 * Output remains unchanged on validation or capacity failure.
 *
 * @return Serialized byte count on success,
 *         negative errno on failure.
 */
[[nodiscard]] int serialize_payload(
    const Sensors& sample,
    std::span<uint8_t> output
);

/**
 * @brief Deserialize and validate a sensor sample.
 *
 * Input must contain exactly one complete payload.
 * Output remains unchanged on failure.
 */
[[nodiscard]] bool deserialize_payload(
    std::span<const uint8_t> input,
    Sensors& sample
);

// ============================================================
// Message payload codec
// ============================================================

/**
 * @brief Serialize a message.
 *
 * Output remains unchanged on validation or capacity failure.
 *
 * @return Serialized byte count on success,
 *         negative errno on failure.
 */
[[nodiscard]] int serialize_payload(
    const Message& message,
    std::span<uint8_t> output
);

/**
 * @brief Deserialize and validate a message.
 *
 * Input must contain exactly one complete payload.
 * Output remains unchanged on failure.
 */
[[nodiscard]] bool deserialize_payload(
    std::span<const uint8_t> input,
    Message& message
);

// ============================================================
// Status payload codec
// ============================================================

/**
 * @brief Serialize an application status.
 *
 * Folder storage is zero-padded after its null terminator.
 * Output remains unchanged on validation or capacity failure.
 *
 * @return Serialized byte count on success,
 *         negative errno on failure.
 */
[[nodiscard]] int serialize_payload(
    const Status& status,
    std::span<uint8_t> output
);

/**
 * @brief Deserialize and validate an application status.
 *
 * Input must contain exactly one complete payload.
 * Folder storage must be null-terminated and zero-padded.
 * Output remains unchanged on failure.
 */
[[nodiscard]] bool deserialize_payload(
    std::span<const uint8_t> input,
    Status& status
);

// ============================================================
// Heartbeat payload codec
// ============================================================

/**
 * @brief Serialize a heartbeat.
 *
 * Output remains unchanged if capacity is insufficient.
 *
 * @return Serialized byte count on success,
 *         negative errno on failure.
 */
[[nodiscard]] int serialize_payload(
    const Heartbeat& heartbeat,
    std::span<uint8_t> output
);

/**
 * @brief Deserialize a heartbeat.
 *
 * Input must contain exactly one complete payload.
 * Output remains unchanged on failure.
 */
[[nodiscard]] bool deserialize_payload(
    std::span<const uint8_t> input,
    Heartbeat& heartbeat
);

} // namespace messaging

#endif // MESSAGING_PAYLOAD_HPP