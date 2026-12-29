#include "packet.hpp"

namespace protocol {

bool valid(const PacketView& packet)
{
    return packet.header.payload_length ==
           packet.payload.size();
}

} // namespace protocol