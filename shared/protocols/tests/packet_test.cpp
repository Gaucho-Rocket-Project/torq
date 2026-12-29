#include "packet.hpp"
#include "util.hpp"

#include <cstdint>
#include <cstdio>

using protocol::PacketHeader;
using protocol::PacketView;
using testing::run_test;

static void test_default_header()
{
    PacketHeader header{};

    CHECK(header.version == 0);
    CHECK(header.type == 0);
    CHECK(header.payload_length == 0);
}

static void test_default_packet()
{
    PacketView packet{};

    CHECK(packet.header.payload_length == 0);
    CHECK(packet.payload == nullptr);
}

static void test_payload_view()
{
    const uint8_t data[] = {
        0xAB, 0x00, 0xCD
    };

    PacketView packet{};

    packet.payload = data;
    packet.header.payload_length = sizeof(data);

    CHECK(packet.payload == data);
    CHECK(packet.header.payload_length == 3);
    CHECK(packet.payload[0] == 0xAB);
    CHECK(packet.payload[1] == 0x00);
    CHECK(packet.payload[2] == 0xCD);
}

int main()
{
    run_test("default_header", test_default_header);
    run_test("default_packet", test_default_packet);
    run_test("payload_view", test_payload_view);

    std::printf("\nAll 3 packet representation tests passed.\n");

    return 0;
}