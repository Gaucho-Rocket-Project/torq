#include "packet.hpp"

namespace protocol {

bool valid(const PacketView& packet) noexcept
{
    return packet.header.payload_length ==
           packet.payload.size();
}

size_t serialized_size(const PacketView& packet) noexcept
{
    if (!valid(packet)) {
        return 0;
    }

    return PACKET_HEADER_SIZE + packet.payload.size();
}

} // namespace protocol