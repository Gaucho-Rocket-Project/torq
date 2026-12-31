#include "packet.hpp"
#include "serialization.hpp"
#include "crc.hpp"

#include <cerrno>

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

int serialize(
    const PacketView& packet,
    std::span<uint8_t> output
)
{
    const size_t required = serialized_size(packet);

    if (required == 0) {
        return -EINVAL;
    }

    if (output.size() < required) {
        return -ENOSPC;
    }

    BinaryWriter writer(output);

    if (!writer.write(packet.header.version) ||
        !writer.write(packet.header.type) ||
        !writer.write(packet.header.payload_length) ||
        !writer.write_bytes(packet.payload)) {
        return -ENOSPC;
    }

    return static_cast<int>(writer.size());
}

bool deserialize(
    std::span<const uint8_t> input,
    PacketView& packet
)
{
    BinaryReader reader(input);

    PacketView candidate{};

    if (!reader.read(candidate.header.version) ||
        !reader.read(candidate.header.type) ||
        !reader.read(candidate.header.payload_length)) {
        return false;
    }

    candidate.payload = reader.unread();

    if (!valid(candidate)) {
        return false;
    }

    packet = candidate;

    return true;
}

size_t checked_serialized_size(
    const PacketView& packet
) noexcept
{
    const size_t size = serialized_size(packet);

    if (size == 0) {
        return 0;
    }

    return size + PACKET_CRC_SIZE;
}

int serialize_checked(
    const PacketView& packet,
    std::span<uint8_t> output
)
{
    const size_t required = checked_serialized_size(packet);

    if (required == 0) {
        return -EINVAL;
    }

    if (output.size() < required) {
        return -ENOSPC;
    }

    const int length = serialize(packet, output);

    if (length < 0) {
        return length;
    }

    const size_t packet_size = static_cast<size_t>(length);

    const uint16_t checksum = crc::crc16_table(
        output.first(packet_size)
    );

    BinaryWriter writer(
        output.subspan(packet_size, PACKET_CRC_SIZE)
    );

    if (!writer.write(checksum)) {
        return -ENOSPC;
    }

    return static_cast<int>(required);
}

bool deserialize_checked(
    std::span<const uint8_t> input,
    PacketView& packet
)
{
    if (input.size() < PACKET_HEADER_SIZE + PACKET_CRC_SIZE) {
        return false;
    }

    const size_t packet_size = input.size() - PACKET_CRC_SIZE;

    const auto serialized = input.first(packet_size);

    BinaryReader reader(
        input.last(PACKET_CRC_SIZE)
    );

    uint16_t checksum{};

    if (!reader.read(checksum)) {
        return false;
    }

    if (!crc::verify(serialized, checksum)) {
        return false;
    }

    return deserialize(serialized, packet);
}

} // namespace protocol