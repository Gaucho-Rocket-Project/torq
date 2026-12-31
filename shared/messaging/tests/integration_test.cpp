#include "typed_packet.hpp"
#include "frame.hpp"
#include "parser.hpp"
#include "cobs.hpp"
#include "util.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <span>

using messaging::Heartbeat;
using messaging::Message;
using messaging::Status;
using messaging::Sensors;
using messaging::LoadCell;

using protocol::PacketView;
using protocol::StreamParser;
using protocol::StreamResult;

using testing::run_test;

// ============================================================
// Integration test helpers
// ============================================================

template<messaging::PacketPayload T>
static void check_integration(const T& original)
{
    constexpr size_t payload_size =
        messaging::PacketTraits<T>::payload_size;

    constexpr size_t packet_size =
        protocol::PACKET_HEADER_SIZE +
        payload_size +
        protocol::PACKET_CRC_SIZE;

    constexpr size_t frame_size =
        protocol::cobs::encoded_capacity(packet_size);

    // Encoding storage.
    std::array<uint8_t, payload_size> payload{};
    std::array<uint8_t, packet_size> tx_workspace{};
    std::array<uint8_t, frame_size> encoded{};

    // Decoding storage.
    std::array<uint8_t, frame_size> parser_storage{};
    std::array<uint8_t, packet_size> rx_workspace{};

    // Construct a typed packet.
    PacketView tx_packet{};

    CHECK(messaging::make_packet(
        original,
        payload,
        tx_packet
    ) == static_cast<int>(payload_size));

    CHECK(protocol::frame_capacity(tx_packet) ==
          frame_size);

    // Encode the packet.
    const int length = protocol::encode_frame(
        tx_packet,
        tx_workspace,
        encoded
    );

    CHECK(length > 0);
    CHECK(static_cast<size_t>(length) <= frame_size);

    const auto frame =
        std::span<const uint8_t>(encoded).first(
            static_cast<size_t>(length)
        );

    CHECK(frame.back() == 0x00);

    // Process the synthetic byte stream.
    StreamParser parser(parser_storage, 0x00);

    for (size_t i = 0; i < frame.size() - 1; ++i) {
        CHECK(parser.push(frame[i]) ==
              StreamResult::INCOMPLETE);
    }

    CHECK(parser.push(frame.back()) ==
          StreamResult::COMPLETE);

    CHECK(parser.frame().size() == frame.size());

    // Decode and validate the frame.
    PacketView rx_packet{};

    CHECK(protocol::decode_frame(
        parser.frame(),
        rx_workspace,
        rx_packet
    ));

    CHECK(rx_packet.header.version ==
          tx_packet.header.version);

    CHECK(rx_packet.header.type ==
          tx_packet.header.type);

    CHECK(rx_packet.header.payload_length ==
          tx_packet.header.payload_length);

    // Recover the original typed object.
    T decoded{};

    CHECK(messaging::decode_packet(
        rx_packet,
        decoded
    ));

    // Compare the recovered binary representation.
    std::array<uint8_t, payload_size> recovered{};

    CHECK(messaging::serialize_payload(
        decoded,
        recovered
    ) == static_cast<int>(payload_size));

    CHECK(recovered == payload);
}

// ============================================================
// Payload integration tests
// ============================================================

static void test_heartbeat_integration()
{
    constexpr Heartbeat heartbeat{
        .time_boot_ms = 0x01020304
    };

    check_integration(heartbeat);
}

static void test_message_integration()
{
    constexpr Message message{
        .request_id = 123,
        .type = messaging::MessageType::COMPLETED,
        .result = messaging::Result::SUCCESS,
        .command = messaging::Command::STATUS
    };

    check_integration(message);
}

static void test_status_integration()
{
    constexpr Status status{
        .request_id = 123,
        .state = messaging::DaqState::IDLE,
        .sd_mounted = true,
        .folder = "TEST_DATA",
        .error = 0,
        .sd_error = 0
    };

    check_integration(status);
}

static void test_sensors_integration()
{
    constexpr Sensors sample{
        .sequence = 123,
        .time_boot_ms = 1000,
        .temperature_time_ms = 990,
        .temperature_mc = {
            25000, 26000, -1000, 0
        },
        .tc_enabled_mask = 0x0F,
        .tc_valid_mask = 0x0F
    };

    check_integration(sample);
}

static void test_load_cell_integration()
{
    constexpr LoadCell sample{
        .sequence = 123,
        .time_boot_ms = 1000,
        .sample_time_ms = 990,
        .raw = -200,
        .input_uv = 50,
        .force_mn = -100,
        .error = 0,
        .flags = messaging::LOAD_ENABLED |
                 messaging::LOAD_RAW_VALID |
                 messaging::LOAD_FORCE_VALID
    };

    check_integration(sample);
}

// ============================================================
// Test runner
// ============================================================

int main()
{
    // Payload integration tests
    run_test("heartbeat_integration", test_heartbeat_integration);
    run_test("message_integration", test_message_integration);
    run_test("status_integration", test_status_integration);
    run_test("sensors_integration", test_sensors_integration);
    run_test("load_cell_integration", test_load_cell_integration);

    std::printf("\nAll 5 integration tests passed.\n");

    return 0;
}