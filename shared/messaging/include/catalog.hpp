#ifndef MESSAGING_CATALOG_HPP
#define MESSAGING_CATALOG_HPP

#include <cstdint>

namespace messaging {

inline constexpr uint8_t INTERFACE_VERSION = 1;

enum class PacketType : uint8_t {
    UNKNOWN   = 0,
    HEARTBEAT = 1,
    MESSAGE   = 2,
    STATUS    = 3,
    SENSORS   = 4,
    LOAD_CELL = 5
};

} // namespace messaging

#endif // MESSAGING_CATALOG_HPP