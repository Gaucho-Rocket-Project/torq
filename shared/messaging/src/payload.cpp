#include "payload.hpp"
#include "interface.hpp"
#include "serialization.hpp"

#include <cerrno>

namespace messaging {

namespace {

// ============================================================
// Array serialization helpers
// ============================================================

template<typename T, size_t N>
bool write_array(
    protocol::BinaryWriter& writer,
    const T (&values)[N]
)
{
    for (const auto value : values) {
        if (!writer.write(value)) {
            return false;
        }
    }

    return true;
}

template<typename T, size_t N>
bool read_array(
    protocol::BinaryReader& reader,
    T (&values)[N]
)
{
    for (auto& value : values) {
        if (!reader.read(value)) {
            return false;
        }
    }

    return true;
}

} // namespace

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

// ============================================================
// Sensors payload codec
// ============================================================

int serialize_payload(
    const Sensors& sample,
    std::span<uint8_t> output
)
{
    if (!valid(sample)) {
        return -EINVAL;
    }

    if (output.size() < SENSORS_PAYLOAD_SIZE) {
        return -ENOSPC;
    }

    protocol::BinaryWriter writer(output);

    // Sequence and timestamps.
    if (!writer.write(sample.sequence) ||
        !writer.write(sample.time_boot_ms) ||
        !writer.write(sample.temperature_time_ms) ||
        !writer.write(sample.pressure_time_ms) ||
        !writer.write(sample.acceleration_time_ms)) {
        return -ENOSPC;
    }

    // Converted sensor values.
    if (!write_array(writer, sample.temperature_mc) ||
        !write_array(writer, sample.cold_junction_mc) ||
        !write_array(writer, sample.pressure_ua) ||
        !write_array(writer, sample.acceleration_mg)) {
        return -ENOSPC;
    }

    // Raw sensor values and fault indicators.
    if (!write_array(writer, sample.pressure_raw) ||
        !write_array(writer, sample.acceleration_raw) ||
        !write_array(writer, sample.tc_fault)) {
        return -ENOSPC;
    }

    // Validity masks and logging state.
    if (!writer.write(sample.tc_enabled_mask) ||
        !writer.write(sample.tc_valid_mask) ||
        !writer.write(sample.cj_valid_mask) ||
        !writer.write(sample.fault_valid_mask) ||
        !writer.write(sample.pressure_valid_mask) ||
        !writer.write(sample.acceleration_flags) ||
        !writer.write(sample.logging)) {
        return -ENOSPC;
    }

    return static_cast<int>(writer.size());
}

bool deserialize_payload(
    std::span<const uint8_t> input,
    Sensors& sample
)
{
    if (input.size() != SENSORS_PAYLOAD_SIZE) {
        return false;
    }

    protocol::BinaryReader reader(input);

    Sensors candidate{};

    // Sequence and timestamps.
    if (!reader.read(candidate.sequence) ||
        !reader.read(candidate.time_boot_ms) ||
        !reader.read(candidate.temperature_time_ms) ||
        !reader.read(candidate.pressure_time_ms) ||
        !reader.read(candidate.acceleration_time_ms)) {
        return false;
    }

    // Converted sensor values.
    if (!read_array(reader, candidate.temperature_mc) ||
        !read_array(reader, candidate.cold_junction_mc) ||
        !read_array(reader, candidate.pressure_ua) ||
        !read_array(reader, candidate.acceleration_mg)) {
        return false;
    }

    // Raw sensor values and fault indicators.
    if (!read_array(reader, candidate.pressure_raw) ||
        !read_array(reader, candidate.acceleration_raw) ||
        !read_array(reader, candidate.tc_fault)) {
        return false;
    }

    // Validity masks and logging state.
    if (!reader.read(candidate.tc_enabled_mask) ||
        !reader.read(candidate.tc_valid_mask) ||
        !reader.read(candidate.cj_valid_mask) ||
        !reader.read(candidate.fault_valid_mask) ||
        !reader.read(candidate.pressure_valid_mask) ||
        !reader.read(candidate.acceleration_flags) ||
        !reader.read(candidate.logging)) {
        return false;
    }

    if (reader.remaining() != 0 || !valid(candidate)) {
        return false;
    }

    sample = candidate;

    return true;
}

// ============================================================
// Message payload codec
// ============================================================

int serialize_payload(
    const Message& message,
    std::span<uint8_t> output
)
{
    if (!valid(message)) {
        return -EINVAL;
    }

    if (output.size() < MESSAGE_PAYLOAD_SIZE) {
        return -ENOSPC;
    }

    protocol::BinaryWriter writer(output);

    if (!writer.write(message.request_id) ||
        !writer.write(static_cast<uint8_t>(message.type)) ||
        !writer.write(static_cast<uint8_t>(message.result)) ||
        !writer.write(static_cast<uint8_t>(message.command))) {
        return -ENOSPC;
    }

    return static_cast<int>(writer.size());
}

bool deserialize_payload(
    std::span<const uint8_t> input,
    Message& message
)
{
    if (input.size() != MESSAGE_PAYLOAD_SIZE) {
        return false;
    }

    protocol::BinaryReader reader(input);

    Message candidate{};

    uint8_t type{};
    uint8_t result{};
    uint8_t command{};

    if (!reader.read(candidate.request_id) ||
        !reader.read(type) ||
        !reader.read(result) ||
        !reader.read(command)) {
        return false;
    }

    candidate.type = static_cast<MessageType>(type);
    candidate.result = static_cast<Result>(result);
    candidate.command = static_cast<Command>(command);

    if (!valid(candidate)) {
        return false;
    }

    message = candidate;

    return true;
}

// ============================================================
// Status payload codec
// ============================================================

int serialize_payload(
    const Status& status,
    std::span<uint8_t> output
)
{
    if (!valid(status)) {
        return -EINVAL;
    }

    if (output.size() < STATUS_PAYLOAD_SIZE) {
        return -ENOSPC;
    }

    protocol::BinaryWriter writer(output);

    if (!writer.write(status.request_id) ||
        !writer.write(static_cast<uint8_t>(status.state)) ||
        !writer.write(static_cast<uint8_t>(status.sd_mounted))) {
        return -ENOSPC;
    }

    // Serialize the folder and zero-pad its remaining storage.
    bool terminated = false;

    for (const char character : status.folder) {
        uint8_t byte = 0;

        if (!terminated) {
            byte = static_cast<uint8_t>(character);

            if (character == '\0') {
                terminated = true;
            }
        }

        if (!writer.write(byte)) {
            return -ENOSPC;
        }
    }

    if (!writer.write(status.error) ||
        !writer.write(status.sd_error)) {
        return -ENOSPC;
    }

    return static_cast<int>(writer.size());
}

bool deserialize_payload(
    std::span<const uint8_t> input,
    Status& status
)
{
    if (input.size() != STATUS_PAYLOAD_SIZE) {
        return false;
    }

    protocol::BinaryReader reader(input);

    Status candidate{};

    uint8_t state{};
    uint8_t sd_mounted{};

    if (!reader.read(candidate.request_id) ||
        !reader.read(state) ||
        !reader.read(sd_mounted)) {
        return false;
    }

    if (sd_mounted > 1) {
        return false;
    }

    candidate.state = static_cast<DaqState>(state);
    candidate.sd_mounted = sd_mounted != 0;

    if (!read_array(reader, candidate.folder)) {
        return false;
    }

    // Validate the canonical folder representation.
    bool terminated = false;

    for (const char character : candidate.folder) {
        if (terminated && character != '\0') {
            return false;
        }

        if (character == '\0') {
            terminated = true;
        }
    }

    if (!terminated) {
        return false;
    }

    if (!reader.read(candidate.error) ||
        !reader.read(candidate.sd_error)) {
        return false;
    }

    if (reader.remaining() != 0 || !valid(candidate)) {
        return false;
    }

    status = candidate;

    return true;
}

// ============================================================
// Heartbeat payload codec
// ============================================================

int serialize_payload(
    const Heartbeat& heartbeat,
    std::span<uint8_t> output
)
{
    if (output.size() < HEARTBEAT_PAYLOAD_SIZE) {
        return -ENOSPC;
    }

    protocol::BinaryWriter writer(output);

    if (!writer.write(heartbeat.time_boot_ms)) {
        return -ENOSPC;
    }

    return static_cast<int>(writer.size());
}

bool deserialize_payload(
    std::span<const uint8_t> input,
    Heartbeat& heartbeat
)
{
    if (input.size() != HEARTBEAT_PAYLOAD_SIZE) {
        return false;
    }

    protocol::BinaryReader reader(input);

    Heartbeat candidate{};

    if (!reader.read(candidate.time_boot_ms)) {
        return false;
    }

    heartbeat = candidate;

    return true;
}

} // namespace messaging