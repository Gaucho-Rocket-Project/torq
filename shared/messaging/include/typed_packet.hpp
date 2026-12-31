#ifndef MESSAGING_TYPED_PACKET_HPP
#define MESSAGING_TYPED_PACKET_HPP

#include "catalog.hpp"
#include "payload.hpp"
#include "packet.hpp"

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <span>

namespace messaging {

// ============================================================
// Packet type traits
// ============================================================

template<typename T>
struct PacketTraits;

template<>
struct PacketTraits<Heartbeat> {
    static constexpr PacketType type = PacketType::HEARTBEAT;
    static constexpr size_t payload_size = HEARTBEAT_PAYLOAD_SIZE;
};

template<>
struct PacketTraits<Message> {
    static constexpr PacketType type = PacketType::MESSAGE;
    static constexpr size_t payload_size = MESSAGE_PAYLOAD_SIZE;
};

template<>
struct PacketTraits<Status> {
    static constexpr PacketType type = PacketType::STATUS;
    static constexpr size_t payload_size = STATUS_PAYLOAD_SIZE;
};

template<>
struct PacketTraits<Sensors> {
    static constexpr PacketType type = PacketType::SENSORS;
    static constexpr size_t payload_size = SENSORS_PAYLOAD_SIZE;
};

template<>
struct PacketTraits<LoadCell> {
    static constexpr PacketType type = PacketType::LOAD_CELL;
    static constexpr size_t payload_size = LOAD_CELL_PAYLOAD_SIZE;
};

// ============================================================
// Supported payload concept
// ============================================================

template<typename T>
concept PacketPayload = requires {
    PacketTraits<T>::type;
    PacketTraits<T>::payload_size;
};

// ============================================================
// Typed packet construction
// ============================================================

/**
 * @brief Construct a packet from a typed payload.
 *
 * Payload bytes are serialized into caller-owned storage.
 * The returned PacketView references that storage.
 *
 * Packet remains unchanged on failure.
 *
 * @return Serialized payload size on success,
 *         negative errno on failure.
 */
template<PacketPayload T>
[[nodiscard]] int make_packet(
    const T& value,
    std::span<uint8_t> storage,
    protocol::PacketView& packet
)
{
    constexpr size_t size = PacketTraits<T>::payload_size;

    static_assert(size <= protocol::PACKET_MAX_PAYLOAD_SIZE);

    if (storage.size() < size) {
        return -ENOSPC;
    }

    const int length = serialize_payload(
        value,
        storage.first(size)
    );

    if (length < 0) {
        return length;
    }

    if (static_cast<size_t>(length) != size) {
        return -EINVAL;
    }

    packet = protocol::PacketView{
        .header = {
            .version = INTERFACE_VERSION,
            .type = static_cast<uint8_t>(
                PacketTraits<T>::type
            ),
            .payload_length = static_cast<uint16_t>(size)
        },
        .payload = storage.first(size)
    };

    return length;
}

// ============================================================
// Typed packet decoding
// ============================================================

/**
 * @brief Validate and decode a typed packet.
 *
 * Validates packet structure, interface version, packet type,
 * payload length, and payload contents.
 *
 * CRC verification is the responsibility of the protocol layer.
 * Output remains unchanged on failure.
 */
template<PacketPayload T>
[[nodiscard]] bool decode_packet(
    const protocol::PacketView& packet,
    T& value
)
{
    if (!protocol::valid(packet)) {
        return false;
    }

    if (packet.header.version != INTERFACE_VERSION) {
        return false;
    }

    if (packet.header.type !=
        static_cast<uint8_t>(PacketTraits<T>::type)) {
        return false;
    }

    if (packet.payload.size() !=
        PacketTraits<T>::payload_size) {
        return false;
    }

    return deserialize_payload(packet.payload, value);
}

} // namespace messaging

#endif // MESSAGING_TYPED_PACKET_HPP