#include "interface.hpp"
#include <cstring>

namespace messaging {

bool valid(const Sensors& s)
{
    return !(s.tc_enabled_mask & 0xF0) &&
           !(s.tc_valid_mask & ~s.tc_enabled_mask) &&
           !(s.cj_valid_mask & ~s.tc_enabled_mask) &&
           !(s.fault_valid_mask & ~s.tc_enabled_mask) &&
           !(s.pressure_valid_mask & 0xF0) &&
           !(s.acceleration_flags & ~3) &&
           s.logging <= 1;
}

bool valid(const LoadCell& s)
{
    return !(s.flags & ~15) &&
           s.raw >= -8388608 &&
           s.raw <= 8388607 &&
           s.error <= 0 &&
           (!(s.flags & 7) || (s.flags & LOAD_ENABLED)) &&
           (!(s.flags & LOAD_FORCE_VALID) ||
               ((s.flags & LOAD_RAW_VALID) &&
                !(s.flags & LOAD_SATURATED))) &&
           (!(s.flags & LOAD_SATURATED) ||
               (s.flags & LOAD_RAW_VALID)) &&
           (!(s.flags & LOAD_RAW_VALID) || s.error == 0);
}

bool valid(const Message& message)
{
    if (!valid_combination(message.type, message.result)) {
        return false;
    }

    switch (message.command) {
    case Command::NONE:
    case Command::START_LOGGING:
    case Command::STOP_LOGGING:
    case Command::EJECT_SD:
    case Command::STATUS:
        return true;

    default:
        return false;
    }
}

bool valid(const Status& status)
{
    switch (status.state) {
    case DaqState::IDLE:
    case DaqState::LOGGING:
    case DaqState::STOPPING:
    case DaqState::ERROR:
    case DaqState::EJECTED:
        break;

    default:
        return false;
    }

    // Folder must contain a null terminator within its storage.
    return std::memchr(
        status.folder,
        '\0',
        sizeof(status.folder)
    ) != nullptr;
}

} // namespace messaging