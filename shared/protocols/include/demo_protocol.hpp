#ifndef DEMO_PROTOCOL_HPP
#define DEMO_PROTOCOL_HPP

#include <stdint.h>
#include <stddef.h>

namespace protocol {

enum class MessageType : uint8_t {
    UNKNOWN = 0,
    REQUEST,
    ACCEPTED,
    COMPLETED,
    FAILED,
    REJECTED
};

enum class Result : uint8_t {
    NONE = 0,
    SUCCESS,
    INVALID_REQUEST,
    INVALID_STATE,
    INTERNAL_ERROR
};

/**
 * @brief Represents a simulated operation result.
 */
struct Message {
    uint32_t request_id;
    MessageType type;
    Result result;
};

/**
 * @brief Return the textual name of a message type.
 */
const char* to_string(MessageType type);

/**
 * @brief Return the textual name of a result.
 */
const char* to_string(Result result);

/**
 * @brief Serialize a message into a text buffer.
 *
 * @return Number of bytes written, excluding null terminator,
 *         or a negative value on failure.
 */
int encode(const Message& message,
           char* buffer,
           size_t capacity);

/**
 * @brief Deserialize a complete text message.
 *
 * @return True if the message was successfully decoded.
 */
bool decode(const char* buffer,
            size_t length,
            Message& message);

} // namespace protocol

#endif // DEMO_PROTOCOL_HPP