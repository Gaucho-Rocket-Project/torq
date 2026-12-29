#include "crc.hpp"

#include <array>
#include <cstddef>

namespace protocol::crc {

namespace {

// ============================================================
// Compile-time lookup table generation
// ============================================================

constexpr uint16_t table_entry(uint8_t value)
{
    uint16_t crc = static_cast<uint16_t>(value) << 8;

    for (int bit = 0; bit < 8; ++bit) {
        if (crc & 0x8000) {
            crc = static_cast<uint16_t>(
                (crc << 1) ^ POLYNOMIAL
            );
        } else {
            crc = static_cast<uint16_t>(crc << 1);
        }
    }

    return crc;
}

constexpr std::array<uint16_t, 256> generate_table()
{
    std::array<uint16_t, 256> table{};

    for (size_t i = 0; i < table.size(); ++i) {
        table[i] = table_entry(
            static_cast<uint8_t>(i)
        );
    }

    return table;
}

constexpr auto CRC_TABLE = generate_table();

static_assert(CRC_TABLE[0] == 0x0000);
static_assert(CRC_TABLE[1] == 0x1021);

} // namespace

// ============================================================
// Bitwise CRC implementation
// ============================================================

uint16_t crc16(std::span<const uint8_t> data)
{
    uint16_t crc = INITIAL_VALUE;

    for (const uint8_t byte : data) {
        crc ^= static_cast<uint16_t>(byte) << 8;

        for (int bit = 0; bit < 8; ++bit) {
            if (crc & 0x8000) {
                crc = static_cast<uint16_t>(
                    (crc << 1) ^ POLYNOMIAL
                );
            } else {
                crc = static_cast<uint16_t>(crc << 1);
            }
        }
    }

    return crc ^ XOR_OUT;
}

// ============================================================
// Lookup-table CRC implementation
// ============================================================

uint16_t crc16_table(std::span<const uint8_t> data)
{
    uint16_t crc = INITIAL_VALUE;

    for (const uint8_t byte : data) {
        const uint8_t index = static_cast<uint8_t>(
            (crc >> 8) ^ byte
        );

        crc = static_cast<uint16_t>(
            (crc << 8) ^ CRC_TABLE[index]
        );
    }

    return crc ^ XOR_OUT;
}

// ============================================================
// Verification
// ============================================================

bool verify(
    std::span<const uint8_t> data,
    uint16_t expected
)
{
    return crc16_table(data) == expected;
}

} // namespace protocol::crc