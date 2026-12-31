#include "frame.hpp"
#include "util.hpp"
#include "parser.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <span>

using protocol::PacketView;
using testing::run_test;

// ============================================================
// Frame known-answer tests
// ============================================================

static void test_encode_known_answer()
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

    std::array<uint8_t, 9> workspace{};
    std::array<uint8_t, 11> output{};

    constexpr std::array<uint8_t, 11> expected{
        0x04, 0x01, 0x02, 0x03,
        0x02, 0xAB,
        0x04, 0xCD, 0xB1, 0x69,
        0x00
    };

    CHECK(protocol::frame_capacity(packet) == 11);

    CHECK(protocol::encode_frame(
        packet, workspace, output
    ) == 11);

    CHECK(output == expected);
}

static void test_decode_known_answer()
{
    constexpr std::array<uint8_t, 11> input{
        0x04, 0x01, 0x02, 0x03,
        0x02, 0xAB,
        0x04, 0xCD, 0xB1, 0x69,
        0x00
    };

    std::array<uint8_t, 9> workspace{};

    PacketView packet{};

    CHECK(protocol::decode_frame(
        input, workspace, packet
    ));

    CHECK(packet.header.version == 1);
    CHECK(packet.header.type == 2);
    CHECK(packet.header.payload_length == 3);

    CHECK(packet.payload.size() == 3);
    CHECK(packet.payload[0] == 0xAB);
    CHECK(packet.payload[1] == 0x00);
    CHECK(packet.payload[2] == 0xCD);

    CHECK(packet.payload.data() ==
          workspace.data() + protocol::PACKET_HEADER_SIZE);
}

// ============================================================
// Frame round-trip tests
// ============================================================

static void test_round_trip()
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

    std::array<uint8_t, 32> tx_workspace{};
    std::array<uint8_t, 32> rx_workspace{};
    std::array<uint8_t, 32> frame{};

    const int length = protocol::encode_frame(
        original, tx_workspace, frame
    );

    CHECK(length > 0);

    const auto encoded =
        std::span<const uint8_t>(frame).first(
            static_cast<size_t>(length)
        );

    CHECK(encoded.back() == 0x00);

    PacketView decoded{};

    CHECK(protocol::decode_frame(
        encoded, rx_workspace, decoded
    ));

    CHECK(decoded.header.version == original.header.version);
    CHECK(decoded.header.type == original.header.type);
    CHECK(decoded.header.payload_length ==
          original.header.payload_length);

    CHECK(std::equal(
        decoded.payload.begin(),
        decoded.payload.end(),
        payload.begin(),
        payload.end()
    ));
}

// ============================================================
// Frame capacity tests
// ============================================================

static void test_insufficient_capacity()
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

    std::array<uint8_t, 9> workspace{};
    std::array<uint8_t, 11> output{};

    output.fill(0xAA);

    const auto original = output;

    CHECK(protocol::encode_frame(
        packet,
        std::span<uint8_t>(workspace).first(8),
        output
    ) == -ENOSPC);

    CHECK(output == original);

    CHECK(protocol::encode_frame(
        packet,
        workspace,
        std::span<uint8_t>(output).first(10)
    ) == -ENOSPC);

    CHECK(output == original);
}

// ============================================================
// Invalid frame tests
// ============================================================

static void test_corrupted_frame()
{
    // Valid COBS representation with an incorrect CRC.
    constexpr std::array<uint8_t, 11> input{
        0x04, 0x01, 0x02, 0x03,
        0x02, 0xAB,
        0x04, 0xCD, 0xB0, 0x69,
        0x00
    };

    std::array<uint8_t, 16> workspace{};

    PacketView packet{};

    CHECK(!protocol::decode_frame(
        input, workspace, packet
    ));
}

static void test_malformed_frame()
{
    constexpr std::array<uint8_t, 2> missing_delimiter{
        0x02, 0xAB
    };

    constexpr std::array<uint8_t, 3> invalid_cobs{
        0x05, 0xAB, 0x00
    };

    std::array<uint8_t, 16> workspace{};

    PacketView packet{};

    CHECK(!protocol::decode_frame(
        missing_delimiter, workspace, packet
    ));

    CHECK(!protocol::decode_frame(
        invalid_cobs, workspace, packet
    ));

    CHECK(!protocol::decode_frame(
        {}, workspace, packet
    ));
}

// ============================================================
// Stream parser integration tests
// ============================================================

static void test_stream_parser_integration()
{
    constexpr std::array<uint8_t, 11> input{
        0x04, 0x01, 0x02, 0x03,
        0x02, 0xAB,
        0x04, 0xCD, 0xB1, 0x69,
        0x00
    };

    std::array<uint8_t, 11> storage{};
    std::array<uint8_t, 9> workspace{};

    protocol::StreamParser parser(storage, 0x00);

    for (size_t i = 0; i < input.size() - 1; ++i) {
        CHECK(parser.push(input[i]) ==
              protocol::StreamResult::INCOMPLETE);
    }

    CHECK(parser.push(input.back()) ==
          protocol::StreamResult::COMPLETE);

    const auto frame = parser.frame();

    CHECK(frame.size() == input.size());

    CHECK(std::equal(
        frame.begin(),
        frame.end(),
        input.begin(),
        input.end()
    ));

    PacketView packet{};

    CHECK(protocol::decode_frame(frame, workspace, packet));

    CHECK(packet.header.version == 1);
    CHECK(packet.header.type == 2);
    CHECK(packet.header.payload_length == 3);

    CHECK(packet.payload.size() == 3);
    CHECK(packet.payload[0] == 0xAB);
    CHECK(packet.payload[1] == 0x00);
    CHECK(packet.payload[2] == 0xCD);
}

int main()
{
    // Frame known-answer tests
    run_test("encode_known_answer", test_encode_known_answer);
    run_test("decode_known_answer", test_decode_known_answer);

    // Frame round-trip tests
    run_test("round_trip", test_round_trip);

    // Frame capacity tests
    run_test("insufficient_capacity", test_insufficient_capacity);

    // Invalid frame tests
    run_test("corrupted_frame", test_corrupted_frame);
    run_test("malformed_frame", test_malformed_frame);

    // Stream parser integration tests
    run_test("stream_parser_integration", test_stream_parser_integration);

    std::printf("\nAll 7 frame tests passed.\n");

    return 0;
}