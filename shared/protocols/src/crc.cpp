#include "crc.hpp"

#include <array>

namespace protocol::crc {

namespace {

// Generate the CRC lookup table at compile time.
constexpr std::array<uint16_t, 256> generate_crc_table()
{
    std::array<uint16_t, 256> table{};

    for (size_t i = 0; i < table.size(); ++i) {
        uint16_t crc = static_cast<uint16_t>(i << 8);

        for (int bit = 0; bit < 8; ++bit) {
            crc = static_cast<uint16_t>(
                (crc & 0x8000)
                    ? (crc << 1) ^ CRC16_POLYNOMIAL
                    : (crc << 1)
            );
        }

        table[i] = crc;
    }

    return table;
}

constexpr auto CRC_TABLE = generate_crc_table();

static_assert(CRC_TABLE.size() == 256);
static_assert(CRC_TABLE[0] == 0x0000);
static_assert(CRC_TABLE[1] == 0x1021);

} // namespace

uint16_t crc16(const uint8_t* data, size_t length)
{
    uint16_t crc = CRC16_INITIAL;

    for (size_t i = 0; i < length; ++i) {
        crc ^= static_cast<uint16_t>(data[i]) << 8;

        for (int bit = 0; bit < 8; ++bit) {
            crc = static_cast<uint16_t>(
                (crc & 0x8000)
                    ? (crc << 1) ^ CRC16_POLYNOMIAL
                    : (crc << 1)
            );
        }
    }

    return crc ^ CRC16_XOR_OUT;
}

uint16_t crc16_table(const uint8_t* data, size_t length)
{
    uint16_t crc = CRC16_INITIAL;

    for (size_t i = 0; i < length; ++i) {
        const uint8_t index =
            static_cast<uint8_t>((crc >> 8) ^ data[i]);

        crc = static_cast<uint16_t>(
            (crc << 8) ^ CRC_TABLE[index]
        );
    }

    return crc ^ CRC16_XOR_OUT;
}

bool verify(const uint8_t* data, size_t length, uint16_t expected)
{
    return crc16(data, length) == expected;
}

} // namespace protocol::crc