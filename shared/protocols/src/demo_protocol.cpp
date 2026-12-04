#include "demo_protocol.hpp"

#include <stdio.h>
#include <string.h>
#include <errno.h>

namespace protocol {

const char* to_string(MessageType type)
{
    switch (type) {
        case MessageType::REQUEST:
            return "REQUEST";

        case MessageType::ACCEPTED:
            return "ACCEPTED";

        case MessageType::COMPLETED:
            return "COMPLETED";

        case MessageType::FAILED:
            return "FAILED";

        case MessageType::REJECTED:
            return "REJECTED";

        default:
            return "UNKNOWN";
    }
}

const char* to_string(Result result)
{
    switch (result) {
        case Result::NONE:
            return "NONE";

        case Result::SUCCESS:
            return "SUCCESS";

        case Result::INVALID_REQUEST:
            return "INVALID_REQUEST";

        case Result::INVALID_STATE:
            return "INVALID_STATE";

        case Result::INTERNAL_ERROR:
            return "INTERNAL_ERROR";

        default:
            return "UNKNOWN";
    }
}

const char* to_string(Command command)
{
    switch (command) {
    case Command::NONE: return "NONE";
    case Command::START_LOGGING: return "START_LOGGING";
    case Command::STOP_LOGGING: return "STOP_LOGGING";
    case Command::EJECT_SD: return "EJECT_SD";
    default: return "UNKNOWN";
    }
}

bool valid_combination(MessageType type, Result result)
{
    switch (type) {
        case MessageType::REQUEST:
        case MessageType::ACCEPTED:
            return result == Result::NONE;

        case MessageType::COMPLETED:
            return result == Result::SUCCESS;

        case MessageType::FAILED:
            return result == Result::INTERNAL_ERROR;

        case MessageType::REJECTED:
            return result == Result::INVALID_REQUEST ||
                   result == Result::INVALID_STATE;

        default:
            return false;
    }
}

bool matches(const char* data,
             size_t length,
             const char* expected)
{
    return length == strlen(expected) &&
           memcmp(data, expected, length) == 0;
}

int encode(const Message& message,
           char* buffer,
           size_t capacity)
{
    if (buffer == nullptr || capacity == 0) {
        return -EINVAL;
    }

    if (!valid_combination(message.type,
                           message.result)) {
        return -EINVAL;
    }

    const bool has_command = message.command != Command::NONE;
    if (has_command &&
        (message.type != MessageType::REQUEST ||
         (message.command != Command::START_LOGGING &&
          message.command != Command::STOP_LOGGING &&
          message.command != Command::EJECT_SD))) {
        return -EINVAL;
    }

    const int length = snprintf(
        buffer,
        capacity,
        "%lu,%s,%s%s%s\n",
        static_cast<unsigned long>(message.request_id),
        to_string(message.type),
        to_string(message.result),
        has_command ? "," : "",
        has_command ? to_string(message.command) : ""
    );

    if (length < 0) {
        return -EINVAL;
    }

    if (static_cast<size_t>(length) >= capacity) {
        return -ENOSPC;
    }

    return length;
}

bool decode(const char* buffer,
            size_t length,
            Message& message)
{
    if (buffer == nullptr ||
        length == 0 ||
        length >= 128) {
        return false;
    }

    // Remove one optional LF or CRLF terminator.
    if (length > 0 && buffer[length - 1] == '\n') {
        --length;

        if (length > 0 && buffer[length - 1] == '\r') {
            --length;
        }
    }

    // Find two required separators and an optional command separator.
    size_t first = length;
    size_t second = length;
    size_t third = length;

    for (size_t i = 0; i < length; ++i) {
        if (buffer[i] == ',') {
            if (first == length) {
                first = i;
            } else if (second == length) {
                second = i;
            } else if (third == length) {
                third = i;
            } else {
                return false;
            }
        }
    }

    // Reject missing or empty fields.
    if (first == 0 ||
        first == length ||
        second == length ||
        second == first + 1 ||
        second + 1 >= third ||
        (third < length && third + 1 == length)) {
        return false;
    }

    // Parse the unsigned request ID.
    uint32_t id = 0;

    for (size_t i = 0; i < first; ++i) {
        const char c = buffer[i];

        if (c < '0' || c > '9') {
            return false;
        }

        const uint32_t digit = c - '0';

        // Detect overflow before multiplying.
        if (id > (UINT32_MAX - digit) / 10U) {
            return false;
        }

        id = id * 10U + digit;
    }

    // Parse the message type.
    constexpr MessageType types[] = {
        MessageType::REQUEST,
        MessageType::ACCEPTED,
        MessageType::COMPLETED,
        MessageType::FAILED,
        MessageType::REJECTED
    };

    MessageType type = MessageType::UNKNOWN;

    for (const auto candidate : types) {
        if (matches(buffer + first + 1,
                    second - first - 1,
                    to_string(candidate))) {
            type = candidate;
            break;
        }
    }

    if (type == MessageType::UNKNOWN) {
        return false;
    }

    // Parse the result.
    constexpr Result results[] = {
        Result::NONE,
        Result::SUCCESS,
        Result::INVALID_REQUEST,
        Result::INVALID_STATE,
        Result::INTERNAL_ERROR
    };

    Result result = Result::NONE;
    bool found = false;

    for (const auto candidate : results) {
        if (matches(buffer + second + 1,
                    third - second - 1,
                    to_string(candidate))) {
            result = candidate;
            found = true;
            break;
        }
    }

    if (!found || !valid_combination(type, result)) {
        return false;
    }

    Command command = Command::NONE;
    if (third < length) {
        if (type != MessageType::REQUEST) {
            return false;
        }
        constexpr Command commands[] = {
            Command::START_LOGGING, Command::STOP_LOGGING, Command::EJECT_SD
        };
        for (const auto candidate : commands) {
            if (matches(buffer + third + 1, length - third - 1,
                        to_string(candidate))) {
                command = candidate;
                break;
            }
        }
        if (command == Command::NONE) {
            return false;
        }
    }

    // Only modify the output after validation succeeds.
    message = Message{id, type, result, command};

    return true;
}

} // namespace protocol
