#include "packet.hpp"
#include "util.hpp"
#include "serialization.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cerrno>
#include <limits>
#include <span>
#include <type_traits>

using protocol::PacketHeader;
using protocol::PacketView;
using protocol::valid;
using testing::run_test;

// ============================================================
// Serialization test fixtures
// ============================================================

static constexpr std::array<uint8_t, 3> SAMPLE_PAYLOAD{
    0xAB, 0x00, 0xCD
};

static constexpr std::array<uint8_t, 7> SAMPLE_BYTES{
    0x01,       // Version
    0x02,       // Type
    0x03, 0x00, // Payload length
    0xAB, 0x00, 0xCD
};

static constexpr PacketHeader SAMPLE_HEADER{
    .version = 1,
    .type = 2,
    .payload_length = 3
};

// ============================================================
// Header tests
// ============================================================

static void test_default_header()
{
    const PacketHeader header{};

    CHECK(header.version == 0);
    CHECK(header.type == 0);
    CHECK(header.payload_length == 0);
}

static void test_header_size()
{
    CHECK(protocol::PACKET_HEADER_SIZE == 4);
}

static void test_header_properties()
{
    CHECK(std::is_standard_layout_v<PacketHeader>);
    CHECK(std::is_trivially_copyable_v<PacketHeader>);
}

// ============================================================
// Packet representation tests
// ============================================================

static void test_default_packet()
{
    const PacketView packet{};

    CHECK(packet.header.version == 0);
    CHECK(packet.header.type == 0);
    CHECK(packet.header.payload_length == 0);
    CHECK(packet.payload.empty());
    CHECK(packet.payload.size() == 0);
}

static void test_payload_view()
{
    const uint8_t data[] = {
        0xAB, 0x00, 0xCD
    };

    PacketView packet{};

    packet.header.payload_length = sizeof(data);
    packet.payload = data;

    CHECK(packet.payload.data() == data);
    CHECK(packet.payload.size() == 3);
    CHECK(packet.payload[0] == 0xAB);
    CHECK(packet.payload[1] == 0x00);
    CHECK(packet.payload[2] == 0xCD);
}

static void test_packet_properties()
{
    CHECK(std::is_trivially_copyable_v<PacketView>);
    CHECK(std::is_default_constructible_v<PacketView>);
}

// ============================================================
// Structural validation tests
// ============================================================

static void test_empty_packet()
{
    const PacketView packet{};

    CHECK(valid(packet));
}

static void test_nonempty_packet()
{
    const uint8_t data[] = {
        0x12, 0x34
    };

    PacketView packet{};

    packet.header.payload_length = sizeof(data);
    packet.payload = data;

    CHECK(valid(packet));
}

static void test_missing_payload()
{
    PacketView packet{};

    packet.header.payload_length = 4;

    CHECK(!valid(packet));
}

static void test_unexpected_payload()
{
    const uint8_t data[] = {
        0x12, 0x34
    };

    PacketView packet{};

    packet.header.payload_length = 0;
    packet.payload = data;

    CHECK(!valid(packet));
}

static void test_payload_too_short()
{
    const uint8_t data[] = {
        0x12, 0x34
    };

    PacketView packet{};

    packet.header.payload_length = 3;
    packet.payload = data;

    CHECK(!valid(packet));
}

static void test_payload_too_long()
{
    const uint8_t data[] = {
        0x12, 0x34, 0x56
    };

    PacketView packet{};

    packet.header.payload_length = 2;
    packet.payload = data;

    CHECK(!valid(packet));
}

// ============================================================
// Span tests
// ============================================================

static void test_payload_subspan()
{
    const uint8_t data[] = {
        0xAA, 0xBB,
        0x12, 0x34, 0x56,
        0xCC, 0xDD
    };

    const std::span<const uint8_t> bytes(data);

    PacketView packet{};

    packet.header.payload_length = 3;
    packet.payload = bytes.subspan(2, 3);

    CHECK(valid(packet));

    CHECK(packet.payload.size() == 3);
    CHECK(packet.payload.data() == data + 2);

    CHECK(packet.payload[0] == 0x12);
    CHECK(packet.payload[1] == 0x34);
    CHECK(packet.payload[2] == 0x56);
}

static void test_empty_subspan()
{
    const uint8_t data[] = {
        0x12, 0x34
    };

    const std::span<const uint8_t> bytes(data);

    PacketView packet{};

    packet.header.payload_length = 0;
    packet.payload = bytes.first(0);

    CHECK(packet.payload.empty());
    CHECK(valid(packet));
}

static void test_mutable_buffer()
{
    uint8_t data[] = {
        0x12, 0x34
    };

    PacketView packet{};

    packet.header.payload_length = sizeof(data);
    packet.payload = std::span<uint8_t>(data);

    CHECK(valid(packet));
    CHECK(packet.payload[0] == 0x12);
}

static void test_nonowning_payload()
{
    uint8_t data[] = {
        0x12, 0x34
    };

    PacketView packet{};

    packet.header.payload_length = sizeof(data);
    packet.payload = data;

    data[0] = 0xAB;

    CHECK(packet.payload[0] == 0xAB);
}

static void test_copy_packet()
{
    const uint8_t data[] = {
        0x12, 0x34
    };

    PacketView original{};

    original.header.version = 1;
    original.header.type = 2;
    original.header.payload_length = sizeof(data);
    original.payload = data;

    const PacketView copy = original;

    CHECK(copy.header.version == original.header.version);
    CHECK(copy.header.type == original.header.type);

    CHECK(
        copy.header.payload_length ==
        original.header.payload_length
    );

    CHECK(copy.payload.data() == original.payload.data());
    CHECK(copy.payload.size() == original.payload.size());

    CHECK(valid(copy));
}

// ============================================================
// Length boundary tests
// ============================================================

static void test_single_byte_payload()
{
    const uint8_t data[] = {
        0xAB
    };

    PacketView packet{};

    packet.header.payload_length = 1;
    packet.payload = data;

    CHECK(valid(packet));
}

static void test_maximum_representable_payload()
{
    constexpr size_t max_length =
        std::numeric_limits<uint16_t>::max();

    static const std::array<uint8_t, max_length> data{};

    PacketView packet{};

    packet.header.payload_length =
        static_cast<uint16_t>(max_length);

    packet.payload = data;

    CHECK(valid(packet));
}

static void test_unrepresentable_payload()
{
    constexpr size_t length =
        static_cast<size_t>(
            std::numeric_limits<uint16_t>::max()
        ) + 1;

    static const std::array<uint8_t, length> data{};

    PacketView packet{};

    packet.header.payload_length =
        std::numeric_limits<uint16_t>::max();

    packet.payload = data;

    CHECK(!valid(packet));
}

// ============================================================
// Packet size and length tests
// ============================================================

static void test_max_payload_constant()
{
    CHECK(
        protocol::PACKET_MAX_PAYLOAD_SIZE ==
        std::numeric_limits<uint16_t>::max()
    );
}

static void test_header_field_widths()
{
    const PacketHeader header{};

    CHECK(sizeof(header.version) == 1);
    CHECK(sizeof(header.type) == 1);
    CHECK(sizeof(header.payload_length) == 2);

    CHECK(
        sizeof(header.version) +
        sizeof(header.type) +
        sizeof(header.payload_length) ==
        protocol::PACKET_HEADER_SIZE
    );
}

static void test_maximum_header_values()
{
    const PacketHeader header{
        .version = std::numeric_limits<uint8_t>::max(),
        .type = std::numeric_limits<uint8_t>::max(),
        .payload_length = std::numeric_limits<uint16_t>::max()
    };

    CHECK(header.version == 255);
    CHECK(header.type == 255);
    CHECK(header.payload_length == 65535);
}

// ============================================================
// Structural validation independence
// ============================================================

static void test_version_independent_validation()
{
    PacketView packet{};

    for (unsigned value = 0; value <= 255; ++value) {
        packet.header.version =
            static_cast<uint8_t>(value);

        CHECK(valid(packet));
    }
}

static void test_type_independent_validation()
{
    PacketView packet{};

    for (unsigned value = 0; value <= 255; ++value) {
        packet.header.type =
            static_cast<uint8_t>(value);

        CHECK(valid(packet));
    }
}

static void test_validation_does_not_modify_packet()
{
    const std::array<uint8_t, 3> data{
        0x11, 0x22, 0x33
    };

    const PacketView packet{
        .header = {
            .version = 1,
            .type = 2,
            .payload_length = 3
        },
        .payload = data
    };

    const PacketView original = packet;

    CHECK(valid(packet));

    CHECK(packet.header.version == original.header.version);
    CHECK(packet.header.type == original.header.type);

    CHECK(
        packet.header.payload_length ==
        original.header.payload_length
    );

    CHECK(packet.payload.data() == original.payload.data());
    CHECK(packet.payload.size() == original.payload.size());
}

// ============================================================
// Buffer and ownership tests
// ============================================================

static void test_binary_payload_contents()
{
    const std::array<uint8_t, 6> data{
        0x00, 0xFF, 0x00, 0x7F, 0x80, 0x00
    };

    const PacketView packet{
        .header = {
            .payload_length =
                static_cast<uint16_t>(data.size())
        },
        .payload = data
    };

    CHECK(valid(packet));

    CHECK(std::equal(
        packet.payload.begin(),
        packet.payload.end(),
        data.begin(),
        data.end()
    ));
}

static void test_payload_storage_boundaries()
{
    const std::array<uint8_t, 6> storage{
        0xAA,
        0x11, 0x22, 0x33, 0x44,
        0xBB
    };

    const PacketView packet{
        .header = {
            .payload_length = 4
        },
        .payload =
            std::span<const uint8_t>(storage).subspan(1, 4)
    };

    CHECK(valid(packet));

    CHECK(packet.payload.size() == 4);
    CHECK(packet.payload.front() == 0x11);
    CHECK(packet.payload.back() == 0x44);

    CHECK(storage.front() == 0xAA);
    CHECK(storage.back() == 0xBB);
}

static void test_reassigned_payload()
{
    const std::array<uint8_t, 2> first{
        0x11, 0x22
    };

    const std::array<uint8_t, 3> second{
        0x33, 0x44, 0x55
    };

    PacketView packet{
        .header = {
            .payload_length = 2
        },
        .payload = first
    };

    CHECK(valid(packet));

    packet.payload = second;

    CHECK(!valid(packet));

    packet.header.payload_length = 3;

    CHECK(valid(packet));
    CHECK(packet.payload.data() == second.data());
}

static void test_independent_packet_views()
{
    const std::array<uint8_t, 4> storage{
        0x11, 0x22, 0x33, 0x44
    };

    const std::span<const uint8_t> bytes(storage);

    const PacketView first{
        .header = {
            .payload_length = 2
        },
        .payload = bytes.first(2)
    };

    const PacketView second{
        .header = {
            .payload_length = 2
        },
        .payload = bytes.last(2)
    };

    CHECK(valid(first));
    CHECK(valid(second));

    CHECK(first.payload[0] == 0x11);
    CHECK(first.payload[1] == 0x22);

    CHECK(second.payload[0] == 0x33);
    CHECK(second.payload[1] == 0x44);
}

// ============================================================
// Binary representation tests
// ============================================================

static void test_header_serialization_known_answer()
{
    std::array<uint8_t, 4> storage{};

    protocol::BinaryWriter writer(storage);

    CHECK(writer.write(SAMPLE_HEADER.version));
    CHECK(writer.write(SAMPLE_HEADER.type));
    CHECK(writer.write(SAMPLE_HEADER.payload_length));

    CHECK(writer.good());
    CHECK(writer.size() == 4);

    constexpr std::array<uint8_t, 4> expected{
        0x01, 0x02, 0x03, 0x00
    };

    CHECK(storage == expected);
}

static void test_header_deserialization_known_answer()
{
    constexpr std::array<uint8_t, 4> input{
        0x01, 0x02, 0x03, 0x00
    };

    protocol::BinaryReader reader(input);

    PacketHeader header{};

    CHECK(reader.read(header.version));
    CHECK(reader.read(header.type));
    CHECK(reader.read(header.payload_length));

    CHECK(reader.good());
    CHECK(reader.remaining() == 0);

    CHECK(header.version == 1);
    CHECK(header.type == 2);
    CHECK(header.payload_length == 3);
}

static void test_header_little_endian()
{
    std::array<uint8_t, 4> storage{};

    protocol::BinaryWriter writer(storage);

    CHECK(writer.write(uint8_t{0x12}));
    CHECK(writer.write(uint8_t{0x34}));
    CHECK(writer.write(uint16_t{0x5678}));

    constexpr std::array<uint8_t, 4> expected{
        0x12, 0x34, 0x78, 0x56
    };

    CHECK(storage == expected);
}

static void test_header_exact_capacity()
{
    std::array<
        uint8_t,
        protocol::PACKET_HEADER_SIZE
    > storage{};

    protocol::BinaryWriter writer(storage);

    CHECK(writer.write(SAMPLE_HEADER.version));
    CHECK(writer.write(SAMPLE_HEADER.type));
    CHECK(writer.write(SAMPLE_HEADER.payload_length));

    CHECK(writer.good());
    CHECK(writer.remaining() == 0);
    CHECK(writer.size() == protocol::PACKET_HEADER_SIZE);
}

static void test_header_insufficient_capacity()
{
    std::array<uint8_t, 3> storage{};

    protocol::BinaryWriter writer(storage);

    CHECK(writer.write(SAMPLE_HEADER.version));
    CHECK(writer.write(SAMPLE_HEADER.type));

    CHECK(!writer.write(SAMPLE_HEADER.payload_length));
    CHECK(!writer.good());

    CHECK(writer.size() == 2);
}

static void test_header_truncated_input()
{
    constexpr std::array<uint8_t, 3> input{
        0x01, 0x02, 0x03
    };

    protocol::BinaryReader reader(input);

    PacketHeader header{};

    CHECK(reader.read(header.version));
    CHECK(reader.read(header.type));

    CHECK(!reader.read(header.payload_length));
    CHECK(!reader.good());
}

static void test_header_buffer_guard()
{
    std::array<uint8_t, 6> storage{
        0xAA,
        0x00, 0x00, 0x00, 0x00,
        0xBB
    };

    protocol::BinaryWriter writer(
        std::span<uint8_t>(storage).subspan(1, 4)
    );

    CHECK(writer.write(SAMPLE_HEADER.version));
    CHECK(writer.write(SAMPLE_HEADER.type));
    CHECK(writer.write(SAMPLE_HEADER.payload_length));

    CHECK(writer.good());

    CHECK(storage.front() == 0xAA);
    CHECK(storage.back() == 0xBB);

    CHECK(storage[1] == 0x01);
    CHECK(storage[2] == 0x02);
    CHECK(storage[3] == 0x03);
    CHECK(storage[4] == 0x00);
}

// ============================================================
// Serialized size tests
// ============================================================

static void test_serialized_size_empty()
{
    const PacketView packet{};

    CHECK(protocol::serialized_size(packet) == 4);
}

static void test_serialized_size_single_byte()
{
    constexpr std::array<uint8_t, 1> payload{
        0xAB
    };

    const PacketView packet{
        .header = {
            .payload_length = 1
        },
        .payload = payload
    };

    CHECK(protocol::serialized_size(packet) == 5);
}

static void test_serialized_size_nonempty()
{
    constexpr std::array<uint8_t, 3> payload{
        0xAB, 0x00, 0xCD
    };

    const PacketView packet{
        .header = {
            .version = 1,
            .type = 2,
            .payload_length = 3
        },
        .payload = payload
    };

    CHECK(protocol::serialized_size(packet) == 7);
}

static void test_serialized_size_invalid()
{
    constexpr std::array<uint8_t, 2> payload{
        0x11, 0x22
    };

    const PacketView packet{
        .header = {
            .payload_length = 3
        },
        .payload = payload
    };

    CHECK(!valid(packet));
    CHECK(protocol::serialized_size(packet) == 0);
}

static void test_serialized_size_maximum()
{
    static const std::array<
        uint8_t,
        protocol::PACKET_MAX_PAYLOAD_SIZE
    > payload{};

    const PacketView packet{
        .header = {
            .payload_length =
                std::numeric_limits<uint16_t>::max()
        },
        .payload = payload
    };

    CHECK(valid(packet));

    CHECK(
        protocol::serialized_size(packet) ==
        protocol::PACKET_HEADER_SIZE +
        protocol::PACKET_MAX_PAYLOAD_SIZE
    );
}

static void test_serialized_size_missing_payload()
{
    const PacketView packet{
        .header = {
            .payload_length = 10
        }
    };

    CHECK(protocol::serialized_size(packet) == 0);
}

// ============================================================
// Packet API contract tests
// ============================================================

static void test_serialize_signature()
{
    using Expected = int (*)(
        const PacketView&,
        std::span<uint8_t>
    );

    static_assert(
        std::is_same_v<
            decltype(&protocol::serialize),
            Expected
        >
    );
}

static void test_deserialize_signature()
{
    using Expected = bool (*)(
        std::span<const uint8_t>,
        PacketView&
    );

    static_assert(
        std::is_same_v<
            decltype(&protocol::deserialize),
            Expected
        >
    );
}

// ============================================================
// Exhaustive structural validation tests
// ============================================================

static void test_payload_length_combinations()
{
    constexpr std::array<uint8_t, 16> storage{};
    const std::span<const uint8_t> bytes(storage);

    for (size_t actual = 0; actual <= storage.size(); ++actual) {
        for (size_t declared = 0; declared <= storage.size(); ++declared) {
            const PacketView packet{
                .header = {
                    .payload_length = static_cast<uint16_t>(declared)
                },
                .payload = bytes.first(actual)
            };

            CHECK(valid(packet) == (actual == declared));
        }
    }
}

static void test_serialized_size_combinations()
{
    constexpr std::array<uint8_t, 16> storage{};
    const std::span<const uint8_t> bytes(storage);

    for (size_t actual = 0; actual <= storage.size(); ++actual) {
        for (size_t declared = 0; declared <= storage.size(); ++declared) {
            const PacketView packet{
                .header = {
                    .payload_length = static_cast<uint16_t>(declared)
                },
                .payload = bytes.first(actual)
            };

            const size_t expected = actual == declared
                ? protocol::PACKET_HEADER_SIZE + actual
                : 0;

            CHECK(protocol::serialized_size(packet) == expected);
        }
    }
}

// ============================================================
// Packet codec known-answer tests
// ============================================================

static void test_packet_codec_serialize_known_answer()
{
    constexpr std::array<uint8_t, 3> payload{
        0xAB, 0x00, 0xCD
    };

    const PacketView packet{
        .header = {
            .version = 1,
            .type = 2,
            .payload_length = 3
        },
        .payload = payload
    };

    std::array<uint8_t, 7> output{};

    constexpr std::array<uint8_t, 7> expected{
        0x01, 0x02, 0x03, 0x00,
        0xAB, 0x00, 0xCD
    };

    CHECK(protocol::serialize(packet, output) == 7);
    CHECK(output == expected);
}

static void test_packet_codec_deserialize_known_answer()
{
    constexpr std::array<uint8_t, 7> input{
        0x01, 0x02, 0x03, 0x00,
        0xAB, 0x00, 0xCD
    };

    PacketView packet{};

    CHECK(protocol::deserialize(input, packet));

    CHECK(packet.header.version == 1);
    CHECK(packet.header.type == 2);
    CHECK(packet.header.payload_length == 3);

    CHECK(packet.payload.size() == 3);
    CHECK(packet.payload[0] == 0xAB);
    CHECK(packet.payload[1] == 0x00);
    CHECK(packet.payload[2] == 0xCD);

    // Verify zero-copy deserialization.
    CHECK(packet.payload.data() == input.data() + 4);
}

// ============================================================
// Packet codec round-trip tests
// ============================================================

static void test_packet_codec_round_trip()
{
    constexpr std::array<uint8_t, 5> payload{
        0x00, 0x12, 0x34, 0xFF, 0x00
    };

    const PacketView original{
        .header = {
            .version = 1,
            .type = 7,
            .payload_length = 5
        },
        .payload = payload
    };

    std::array<uint8_t, 16> buffer{};
    buffer.fill(0xAA);

    const int length = protocol::serialize(original, buffer);

    CHECK(length == 9);

    PacketView decoded{};

    CHECK(protocol::deserialize(
        std::span<const uint8_t>(buffer).first(
            static_cast<size_t>(length)
        ),
        decoded
    ));

    CHECK(decoded.header.version == original.header.version);
    CHECK(decoded.header.type == original.header.type);
    CHECK(decoded.header.payload_length ==
          original.header.payload_length);

    CHECK(std::equal(
        decoded.payload.begin(),
        decoded.payload.end(),
        original.payload.begin(),
        original.payload.end()
    ));

    // Unused output storage remains unchanged.
    for (size_t i = static_cast<size_t>(length);
         i < buffer.size(); ++i) {
        CHECK(buffer[i] == 0xAA);
    }
}

static void test_packet_codec_empty_payload()
{
    const PacketView original{
        .header = {
            .version = 1,
            .type = 3,
            .payload_length = 0
        },
        .payload = {}
    };

    std::array<uint8_t, 4> buffer{};

    constexpr std::array<uint8_t, 4> expected{
        0x01, 0x03, 0x00, 0x00
    };

    CHECK(protocol::serialize(original, buffer) == 4);
    CHECK(buffer == expected);

    PacketView decoded{};

    CHECK(protocol::deserialize(buffer, decoded));

    CHECK(decoded.header.version == 1);
    CHECK(decoded.header.type == 3);
    CHECK(decoded.header.payload_length == 0);
    CHECK(decoded.payload.empty());
}

// ============================================================
// Packet serialization failure tests
// ============================================================

static void test_packet_codec_invalid_packet()
{
    constexpr std::array<uint8_t, 2> payload{
        0xAB, 0xCD
    };

    const PacketView packet{
        .header = {
            .version = 1,
            .type = 2,
            .payload_length = 3
        },
        .payload = payload
    };

    std::array<uint8_t, 8> output{};
    output.fill(0xAA);

    const auto original = output;

    CHECK(protocol::serialize(packet, output) == -EINVAL);
    CHECK(output == original);
}

static void test_packet_codec_insufficient_capacity()
{
    constexpr std::array<uint8_t, 3> payload{
        0xAB, 0xCD, 0xEF
    };

    const PacketView packet{
        .header = {
            .version = 1,
            .type = 2,
            .payload_length = 3
        },
        .payload = payload
    };

    std::array<uint8_t, 6> output{};
    output.fill(0xAA);

    const auto original = output;

    CHECK(protocol::serialize(packet, output) == -ENOSPC);
    CHECK(output == original);
}

// ============================================================
// Packet deserialization failure tests
// ============================================================

static void test_packet_codec_malformed_input()
{
    constexpr std::array<uint8_t, 3> truncated_header{
        0x01, 0x02, 0x03
    };

    constexpr std::array<uint8_t, 6> truncated_payload{
        0x01, 0x02, 0x03, 0x00,
        0xAB, 0xCD
    };

    constexpr std::array<uint8_t, 8> trailing_bytes{
        0x01, 0x02, 0x03, 0x00,
        0xAB, 0xCD, 0xEF, 0xFF
    };

    PacketView packet{};

    CHECK(!protocol::deserialize(truncated_header, packet));
    CHECK(!protocol::deserialize(truncated_payload, packet));
    CHECK(!protocol::deserialize(trailing_bytes, packet));
    CHECK(!protocol::deserialize({}, packet));
}

static void test_packet_codec_failed_decode_unchanged()
{
    constexpr std::array<uint8_t, 2> payload{
        0xAB, 0xCD
    };

    constexpr std::array<uint8_t, 5> invalid_input{
        0x01, 0x02, 0x03, 0x00, 0xFF
    };

    PacketView packet{
        .header = {
            .version = 9,
            .type = 8,
            .payload_length = 2
        },
        .payload = payload
    };

    CHECK(!protocol::deserialize(invalid_input, packet));

    CHECK(packet.header.version == 9);
    CHECK(packet.header.type == 8);
    CHECK(packet.header.payload_length == 2);

    CHECK(packet.payload.size() == 2);
    CHECK(packet.payload.data() == payload.data());
    CHECK(packet.payload[0] == 0xAB);
    CHECK(packet.payload[1] == 0xCD);
}

// ============================================================
// Packet integrity known-answer tests
// ============================================================

static void test_checked_serialize_known_answer()
{
    constexpr std::array<uint8_t, 3> payload{
        0xAB, 0x00, 0xCD
    };

    const PacketView packet{
        .header = {
            .version = 1,
            .type = 2,
            .payload_length = 3
        },
        .payload = payload
    };

    std::array<uint8_t, 9> output{};

    constexpr std::array<uint8_t, 9> expected{
        0x01, 0x02, 0x03, 0x00,
        0xAB, 0x00, 0xCD,
        0xB1, 0x69
    };

    CHECK(protocol::checked_serialized_size(packet) == 9);
    CHECK(protocol::serialize_checked(packet, output) == 9);
    CHECK(output == expected);
}

static void test_checked_deserialize_known_answer()
{
    constexpr std::array<uint8_t, 9> input{
        0x01, 0x02, 0x03, 0x00,
        0xAB, 0x00, 0xCD,
        0xB1, 0x69
    };

    PacketView packet{};

    CHECK(protocol::deserialize_checked(input, packet));

    CHECK(packet.header.version == 1);
    CHECK(packet.header.type == 2);
    CHECK(packet.header.payload_length == 3);

    CHECK(packet.payload.size() == 3);
    CHECK(packet.payload[0] == 0xAB);
    CHECK(packet.payload[1] == 0x00);
    CHECK(packet.payload[2] == 0xCD);

    CHECK(packet.payload.data() == input.data() + 4);
}

// ============================================================
// Packet integrity round-trip tests
// ============================================================

static void test_checked_empty_payload()
{
    const PacketView original{
        .header = {
            .version = 1,
            .type = 3,
            .payload_length = 0
        },
        .payload = {}
    };

    std::array<uint8_t, 6> output{};

    constexpr std::array<uint8_t, 6> expected{
        0x01, 0x03, 0x00, 0x00,
        0x24, 0xAB
    };

    CHECK(protocol::checked_serialized_size(original) == 6);
    CHECK(protocol::serialize_checked(original, output) == 6);
    CHECK(output == expected);

    PacketView decoded{};

    CHECK(protocol::deserialize_checked(output, decoded));

    CHECK(decoded.header.version == 1);
    CHECK(decoded.header.type == 3);
    CHECK(decoded.header.payload_length == 0);
    CHECK(decoded.payload.empty());
}

// ============================================================
// Packet corruption detection tests
// ============================================================

static void test_checked_corrupted_packet()
{
    constexpr std::array<uint8_t, 9> original{
        0x01, 0x02, 0x03, 0x00,
        0xAB, 0x00, 0xCD,
        0xB1, 0x69
    };

    PacketView decoded{};

    CHECK(protocol::deserialize_checked(original, decoded));

    // Corrupt one byte at each position.
    // Covers header, payload, and CRC.
    for (size_t i = 0; i < original.size(); ++i) {
        auto corrupted = original;

        corrupted[i] ^= 0x01;

        CHECK(!protocol::deserialize_checked(
            corrupted, decoded
        ));

        // Failed decoding preserves the previous packet.
        CHECK(decoded.header.version == 1);
        CHECK(decoded.header.type == 2);
        CHECK(decoded.header.payload_length == 3);
        CHECK(decoded.payload.data() == original.data() + 4);
    }
}

// ============================================================
// Packet integrity invalid input tests
// ============================================================

static void test_checked_serialization_failure()
{
    constexpr std::array<uint8_t, 3> payload{
        0xAB, 0x00, 0xCD
    };

    PacketView packet{
        .header = {
            .version = 1,
            .type = 2,
            .payload_length = 3
        },
        .payload = payload
    };

    std::array<uint8_t, 8> output{};
    output.fill(0xAA);

    const auto original = output;

    CHECK(protocol::serialize_checked(packet, output) == -ENOSPC);
    CHECK(output == original);

    packet.header.payload_length = 4;

    CHECK(protocol::checked_serialized_size(packet) == 0);
    CHECK(protocol::serialize_checked(packet, output) == -EINVAL);
    CHECK(output == original);
}

static void test_checked_malformed_packet()
{
    // Declares three payload bytes but contains only two.
    // CRC is valid for the actual serialized bytes.
    constexpr std::array<uint8_t, 8> malformed{
        0x01, 0x02, 0x03, 0x00,
        0xAB, 0x00,
        0x6B, 0x55
    };

    constexpr std::array<uint8_t, 5> truncated{
        0x01, 0x02, 0x00, 0x00, 0xAA
    };

    PacketView packet{};

    CHECK(!protocol::deserialize_checked(malformed, packet));
    CHECK(!protocol::deserialize_checked(truncated, packet));
    CHECK(!protocol::deserialize_checked({}, packet));
}

// ============================================================
// Test runner
// ============================================================

int main()
{
    // Header
    run_test("default_header", test_default_header);
    run_test("header_size", test_header_size);
    run_test("header_properties", test_header_properties);

    // Representation
    run_test("default_packet", test_default_packet);
    run_test("payload_view", test_payload_view);
    run_test("packet_properties", test_packet_properties);

    // Structural validation
    run_test("empty_packet", test_empty_packet);
    run_test("nonempty_packet", test_nonempty_packet);
    run_test("missing_payload", test_missing_payload);
    run_test("unexpected_payload", test_unexpected_payload);
    run_test("payload_too_short", test_payload_too_short);
    run_test("payload_too_long", test_payload_too_long);

    // Span behavior
    run_test("payload_subspan", test_payload_subspan);
    run_test("empty_subspan", test_empty_subspan);
    run_test("mutable_buffer", test_mutable_buffer);
    run_test("nonowning_payload", test_nonowning_payload);
    run_test("copy_packet", test_copy_packet);

    // Length boundaries
    run_test("single_byte_payload", test_single_byte_payload);
    run_test("maximum_representable_payload", test_maximum_representable_payload);
    run_test("unrepresentable_payload", test_unrepresentable_payload);

    // Packet size and length
    run_test("max_payload_constant", test_max_payload_constant);
    run_test("header_field_widths", test_header_field_widths);
    run_test("maximum_header_values", test_maximum_header_values);

    // Structural validation independence
    run_test("version_independent_validation", test_version_independent_validation);
    run_test("type_independent_validation", test_type_independent_validation);
    run_test("validation_does_not_modify_packet", test_validation_does_not_modify_packet);

    // Buffer and ownership
    run_test("binary_payload_contents", test_binary_payload_contents);
    run_test("payload_storage_boundaries", test_payload_storage_boundaries);
    run_test("reassigned_payload", test_reassigned_payload);
    run_test("independent_packet_views", test_independent_packet_views);

    // Binary representation
    run_test("header_serialization_known_answer", test_header_serialization_known_answer);
    run_test("header_deserialization_known_answer", test_header_deserialization_known_answer);
    run_test("header_little_endian", test_header_little_endian);
    run_test("header_exact_capacity", test_header_exact_capacity);
    run_test("header_insufficient_capacity", test_header_insufficient_capacity);
    run_test("header_truncated_input", test_header_truncated_input);
    run_test("header_buffer_guard", test_header_buffer_guard);

    // Serialized size
    run_test("serialized_size_empty", test_serialized_size_empty);
    run_test("serialized_size_single_byte", test_serialized_size_single_byte);
    run_test("serialized_size_nonempty", test_serialized_size_nonempty);
    run_test("serialized_size_invalid", test_serialized_size_invalid);
    run_test("serialized_size_maximum", test_serialized_size_maximum);
    run_test("serialized_size_missing_payload", test_serialized_size_missing_payload);
    run_test("serialize_signature", test_serialize_signature);
    run_test("deserialize_signature", test_deserialize_signature);

    // Exhaustive structural validation tests
    run_test("payload_length_combinations", test_payload_length_combinations);
    run_test("serialized_size_combinations", test_serialized_size_combinations);

    // Packet codec known-answer tests
    run_test("packet_codec_serialize_known_answer", test_packet_codec_serialize_known_answer);
    run_test("packet_codec_deserialize_known_answer", test_packet_codec_deserialize_known_answer);

    // Packet codec round-trip tests
    run_test("packet_codec_round_trip", test_packet_codec_round_trip);
    run_test("packet_codec_empty_payload", test_packet_codec_empty_payload);

    // Packet serialization failure tests
    run_test("packet_codec_invalid_packet", test_packet_codec_invalid_packet);
    run_test("packet_codec_insufficient_capacity", test_packet_codec_insufficient_capacity);

    // Packet deserialization failure tests
    run_test("packet_codec_malformed_input", test_packet_codec_malformed_input);
    run_test("packet_codec_failed_decode_unchanged", test_packet_codec_failed_decode_unchanged);

    // Packet integrity known-answer tests
    run_test("checked_serialize_known_answer", test_checked_serialize_known_answer);
    run_test("checked_deserialize_known_answer", test_checked_deserialize_known_answer);

    // Packet integrity round-trip tests
    run_test("checked_empty_payload", test_checked_empty_payload);

    // Packet corruption detection tests
    run_test("checked_corrupted_packet", test_checked_corrupted_packet);

    // Packet integrity invalid input tests
    run_test("checked_serialization_failure", test_checked_serialization_failure);
    run_test("checked_malformed_packet", test_checked_malformed_packet);

    std::printf("\nAll 61 packet tests passed.\n");

    return 0;
}