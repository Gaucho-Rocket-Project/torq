#include "frame.hpp"
#include "cobs.hpp"

#include <cerrno>

namespace protocol {

size_t frame_capacity(const PacketView& packet) noexcept
{
    const size_t size = checked_serialized_size(packet);

    if (size == 0) {
        return 0;
    }

    return cobs::encoded_capacity(size);
}

int encode_frame(
    const PacketView& packet,
    std::span<uint8_t> workspace,
    std::span<uint8_t> output
)
{
    const size_t required = frame_capacity(packet);

    if (required == 0) {
        return -EINVAL;
    }

    if (output.size() < required ||
        workspace.size() < checked_serialized_size(packet)) {
        return -ENOSPC;
    }

    const int length = serialize_checked(packet, workspace);

    if (length < 0) {
        return length;
    }

    return cobs::encode(
        workspace.first(static_cast<size_t>(length)),
        output
    );
}

bool decode_frame(
    std::span<const uint8_t> input,
    std::span<uint8_t> workspace,
    PacketView& packet
)
{
    const int length = cobs::decode(input, workspace);

    if (length < 0) {
        return false;
    }

    return deserialize_checked(
        workspace.first(static_cast<size_t>(length)),
        packet
    );
}

} // namespace protocol