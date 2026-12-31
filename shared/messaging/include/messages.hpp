#ifndef MESSAGING_MESSAGES_HPP
#define MESSAGING_MESSAGES_HPP

#include <cstdint>

namespace messaging {

enum class MessageType : uint8_t {
    UNKNOWN = 0,
    REQUEST = 1,
    ACCEPTED = 2,
    COMPLETED = 3,
    FAILED = 4,
    REJECTED = 5
};

enum class Result : uint8_t {
    NONE = 0,
    SUCCESS = 1,
    INVALID_REQUEST = 2,
    INVALID_STATE = 3,
    INTERNAL_ERROR = 4
};

enum class Command : uint8_t {
    NONE = 0,
    START_LOGGING = 1,
    STOP_LOGGING = 2,
    EJECT_SD = 3,
    STATUS = 4
};

enum class DaqState : uint8_t {
    IDLE = 0,
    LOGGING = 1,
    STOPPING = 2,
    ERROR = 3,
    EJECTED = 4
};

struct Heartbeat {
    uint32_t time_boot_ms{};
};

struct Message {
    uint32_t request_id{};
    MessageType type{MessageType::UNKNOWN};
    Result result{Result::NONE};
    Command command{Command::NONE};
};

struct Status {
    uint32_t request_id{};
    DaqState state{DaqState::IDLE};
    bool sd_mounted{false};
    char folder[40]{};
    int32_t error{};
    int32_t sd_error{};
};

const char* to_string(MessageType type);
const char* to_string(Result result);
const char* to_string(Command command);
const char* to_string(DaqState state);


bool valid_combination(MessageType type, Result result);

} // namespace messaging

#endif // MESSAGING_MESSAGES_HPP