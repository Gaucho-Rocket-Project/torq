#include "packet.hpp"
#include "util.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <span>
#include <type_traits>

using protocol::PacketHeader;
using protocol::PacketView;
using protocol::valid;
using testing::run_test;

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

    run_test(
        "maximum_representable_payload",
        test_maximum_representable_payload
    );

    run_test(
        "unrepresentable_payload",
        test_unrepresentable_payload
    );

    std::printf("\nAll 20 packet tests passed.\n");

    return 0;
}