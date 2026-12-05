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

enum class Command : uint8_t {
    NONE = 0,
    START_LOGGING,
    STOP_LOGGING,
    EJECT_SD,
    STATUS
};

enum class DaqState : uint8_t { IDLE, LOGGING, STOPPING, ERROR, EJECTED };

// Separate read-only status reply; normal operation replies remain three fields.
struct Status {
    uint32_t request_id = 0;
    DaqState state = DaqState::IDLE;
    bool sd_mounted = false;
    char folder[40]{}; // Empty means no current log session.
    int32_t error = 0;
    int32_t sd_error = 0;
};
const char* to_string(DaqState state);
int encode(const Status& status, char* buffer, size_t capacity);
bool decode(const char* buffer, size_t length, Status& status);

// Requests may carry a fourth command field. Responses retain three fields.
struct Message {
    uint32_t request_id;
    MessageType type;
    Result result;
    Command command = Command::NONE;
};

/**
 * @brief Return the textual name of a message type.
 */
const char* to_string(MessageType type);

/**
 * @brief Return the textual name of a result.
 */
const char* to_string(Result result);

const char* to_string(Command command);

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
