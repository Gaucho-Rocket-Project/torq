#include "payload.hpp"
#include "interface.hpp"
#include "serialization.hpp"

#include <cerrno>

namespace messaging {

// ============================================================
// Load cell payload codec
// ============================================================

int serialize_payload(
    const LoadCell& sample,
    std::span<uint8_t> output
)
{
    if (!valid(sample)) {
        return -EINVAL;
    }

    if (output.size() < LOAD_CELL_PAYLOAD_SIZE) {
        return -ENOSPC;
    }

    protocol::BinaryWriter writer(output);

    if (!writer.write(sample.sequence) ||
        !writer.write(sample.time_boot_ms) ||
        !writer.write(sample.sample_time_ms) ||
        !writer.write(sample.raw) ||
        !writer.write(sample.input_uv) ||
        !writer.write(sample.force_mn) ||
        !writer.write(sample.error) ||
        !writer.write(sample.flags)) {
        return -ENOSPC;
    }

    return static_cast<int>(writer.size());
}

bool deserialize_payload(
    std::span<const uint8_t> input,
    LoadCell& sample
)
{
    if (input.size() != LOAD_CELL_PAYLOAD_SIZE) {
        return false;
    }

    protocol::BinaryReader reader(input);

    LoadCell candidate{};

    if (!reader.read(candidate.sequence) ||
        !reader.read(candidate.time_boot_ms) ||
        !reader.read(candidate.sample_time_ms) ||
        !reader.read(candidate.raw) ||
        !reader.read(candidate.input_uv) ||
        !reader.read(candidate.force_mn) ||
        !reader.read(candidate.error) ||
        !reader.read(candidate.flags)) {
        return false;
    }

    if (!valid(candidate)) {
        return false;
    }

    sample = candidate;

    return true;
}

} // namespace messaging