#ifndef DEMO_PROTOCOL_HPP
#define DEMO_PROTOCOL_HPP

#include <stdint.h>
#include <stddef.h>

namespace protocol {

enum class Message : uint8_t {
    UNKNOWN = 0,
    PING,
    PONG,
    DEMO_ON,
    DEMO_OFF,
    ACK,
    NACK
};

/**
 * @brief Convert a message into its text representation.
 *
 * @param message Message to encode.
 * @return Null-terminated message string.
 */
const char* encode(Message message);

/**
 * @brief Decode a complete text message.
 *
 * @param data Input message.
 * @param length Input message length.
 * @return Decoded message or Message::UNKNOWN.
 */
Message decode(const char* data, size_t length);

} // namespace protocol

#endif // DEMO_PROTOCOL_HPP