#include "typed_packet.hpp"
#include "util.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <span>

using messaging::Heartbeat;
using messaging::Message;
using messaging::Status;
using messaging::Sensors;
using messaging::LoadCell;
using messaging::PacketType;
using messaging::MessageType;
using messaging::Result;
using messaging::Command;

using messaging::make_packet;
using messaging::decode_packet;

using protocol::PacketView;
using testing::run_test;

// ============================================================
// Compile-time validation
// ============================================================

static_assert(messaging::PacketPayload<Heartbeat>);
static_assert(messaging::PacketPayload<Message>);
static_assert(messaging::PacketPayload<Status>);
static_assert(messaging::PacketPayload<Sensors>);
static_assert(messaging::PacketPayload<LoadCell>);

static_assert(!messaging::PacketPayload<int>);
static_assert(!messaging::PacketPayload<PacketView>);

// ============================================================
// Typed packet test helpers
// ============================================================

template<typename T, size_t N>
static void check_round_trip(
    const T& original,
    PacketType expected_type
)
{
    std::array<uint8_t, N + 1> storage{};
    storage.fill(0xAA);

    PacketView packet{};

    const int length = make_packet(
        original,
        storage,
        packet
    );

    CHECK(length == static_cast<int>(N));

    CHECK(packet.header.version ==
          messaging::INTERFACE_VERSION);

    CHECK(packet.header.type ==
          static_cast<uint8_t>(expected_type));

    CHECK(packet.header.payload_length == N);
    CHECK(packet.payload.size() == N);
    CHECK(packet.payload.data() == storage.data());

    CHECK(protocol::valid(packet));

    // Unused storage must remain unchanged.
    CHECK(storage.back() == 0xAA);

    // Verify the payload against the existing codec.
    std::array<uint8_t, N> expected{};

    CHECK(messaging::serialize_payload(
        original, expected
    ) == static_cast<int>(N));

    CHECK(std::equal(
        packet.payload.begin(),
        packet.payload.end(),
        expected.begin(),
        expected.end()
    ));

    // Decode the typed packet.
    T decoded{};

    CHECK(decode_packet(packet, decoded));

    // Compare the decoded object's serialized representation.
    std::array<uint8_t, N> recovered{};

    CHECK(messaging::serialize_payload(
        decoded, recovered
    ) == static_cast<int>(N));

    CHECK(recovered == expected);
}

// ============================================================
// Typed packet round-trip tests
// ============================================================

static void test_heartbeat_packet()
{
    constexpr Heartbeat heartbeat{
        .time_boot_ms = 123456
    };

    check_round_trip<Heartbeat, 4>(
        heartbeat,
        PacketType::HEARTBEAT
    );
}

static void test_message_packet()
{
    constexpr Message message{
        .request_id = 123,
        .type = MessageType::REQUEST,
        .result = Result::NONE,
        .command = Command::STATUS
    };

    check_round_trip<Message, 7>(
        message,
        PacketType::MESSAGE
    );
}

static void test_status_packet()
{
    constexpr Status status{
        .request_id = 123,
        .sd_mounted = true,
        .folder = "TEST_DATA",
        .error = -5,
        .sd_error = 0
    };

    check_round_trip<Status, 54>(
        status,
        PacketType::STATUS
    );
}

static void test_sensors_packet()
{
    Sensors sensors{};

    sensors.sequence = 123;
    sensors.time_boot_ms = 1000;
    sensors.temperature_mc[0] = 25000;

    check_round_trip<Sensors, 105>(
        sensors,
        PacketType::SENSORS
    );
}

static void test_load_cell_packet()
{
    LoadCell sample{};

    sample.sequence = 123;
    sample.time_boot_ms = 1000;

    check_round_trip<LoadCell, 29>(
        sample,
        PacketType::LOAD_CELL
    );
}

// ============================================================
// Packet construction failure tests
// ============================================================

static void test_make_packet_failure()
{
    constexpr Heartbeat heartbeat{
        .time_boot_ms = 1000
    };

    constexpr std::array<uint8_t, 2> previous_payload{
        0xAB, 0xCD
    };

    PacketView packet{
        .header = {
            .version = 9,
            .type = 8,
            .payload_length = 2
        },
        .payload = previous_payload
    };

    std::array<uint8_t, 8> storage{};
    storage.fill(0xAA);

    const auto original_storage = storage;

    // Insufficient capacity.
    CHECK(make_packet(
        heartbeat,
        std::span<uint8_t>(storage).first(3),
        packet
    ) == -ENOSPC);

    CHECK(storage == original_storage);

    // Invalid payload.
    const Message invalid{};

    CHECK(make_packet(
        invalid,
        storage,
        packet
    ) == -EINVAL);

    CHECK(storage == original_storage);

    // Previous packet remains unchanged.
    CHECK(packet.header.version == 9);
    CHECK(packet.header.type == 8);
    CHECK(packet.header.payload_length == 2);

    CHECK(packet.payload.data() ==
          previous_payload.data());

    CHECK(packet.payload.size() ==
          previous_payload.size());
}

// ============================================================
// Packet decoding failure tests
// ============================================================

static void test_decode_packet_failure()
{
    constexpr Heartbeat original{
        .time_boot_ms = 1000
    };

    std::array<uint8_t, 4> storage{};

    PacketView packet{};

    CHECK(make_packet(
        original, storage, packet
    ) == 4);

    Heartbeat decoded{
        .time_boot_ms = 999
    };

    // Incorrect interface version.
    auto invalid = packet;
    invalid.header.version = 0xFF;

    CHECK(!decode_packet(invalid, decoded));
    CHECK(decoded.time_boot_ms == 999);

    // Incorrect packet type.
    invalid = packet;
    invalid.header.type =
        static_cast<uint8_t>(PacketType::STATUS);

    CHECK(!decode_packet(invalid, decoded));
    CHECK(decoded.time_boot_ms == 999);

    // Inconsistent header length.
    invalid = packet;
    invalid.header.payload_length = 3;

    CHECK(!decode_packet(invalid, decoded));
    CHECK(decoded.time_boot_ms == 999);

    // Structurally valid but incorrect typed payload length.
    invalid = packet;
    invalid.header.payload_length = 3;
    invalid.payload = packet.payload.first(3);

    CHECK(!decode_packet(invalid, decoded));
    CHECK(decoded.time_boot_ms == 999);

    // Valid packet succeeds.
    CHECK(decode_packet(packet, decoded));
    CHECK(decoded.time_boot_ms == 1000);
}

static void test_decode_invalid_payload()
{
    // Structurally valid status payload with an invalid Boolean.
    std::array<uint8_t, 54> storage{};

    storage[5] = 0x02;

    const PacketView packet{
        .header = {
            .version = messaging::INTERFACE_VERSION,
            .type = static_cast<uint8_t>(PacketType::STATUS),
            .payload_length = 54
        },
        .payload = storage
    };

    Status status{
        .request_id = 999
    };

    CHECK(protocol::valid(packet));

    CHECK(!decode_packet(packet, status));

    CHECK(status.request_id == 999);
}

// ============================================================
// Test runner
// ============================================================

int main()
{
    // Typed packet round-trip tests
    run_test("heartbeat_packet", test_heartbeat_packet);
    run_test("message_packet", test_message_packet);
    run_test("status_packet", test_status_packet);
    run_test("sensors_packet", test_sensors_packet);
    run_test("load_cell_packet", test_load_cell_packet);

    // Packet construction failure tests
    run_test("make_packet_failure", test_make_packet_failure);

    // Packet decoding failure tests
    run_test("decode_packet_failure", test_decode_packet_failure);
    run_test("decode_invalid_payload", test_decode_invalid_payload);

    std::printf("\nAll 8 typed packet tests passed.\n");

    return 0;
}