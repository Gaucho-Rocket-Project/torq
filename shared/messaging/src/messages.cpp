#include "messages.hpp"

namespace messaging {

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
    case Command::NONE:
        return "NONE";

    case Command::START_LOGGING:
        return "START_LOGGING";

    case Command::STOP_LOGGING:
        return "STOP_LOGGING";

    case Command::EJECT_SD:
        return "EJECT_SD";

    case Command::STATUS:
        return "STATUS";

    default:
        return "UNKNOWN";
    }
}

const char* to_string(DaqState state)
{
    switch (state) {
    case DaqState::IDLE:
        return "IDLE";

    case DaqState::LOGGING:
        return "LOGGING";

    case DaqState::STOPPING:
        return "STOPPING";

    case DaqState::ERROR:
        return "ERROR";

    case DaqState::EJECTED:
        return "EJECTED";

    default:
        return "UNKNOWN";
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

} // namespace messaging