#ifndef PROTOCOLS_CRC_HPP
#define PROTOCOLS_CRC_HPP

#include <stddef.h>
#include <stdint.h>
#include <span>

namespace protocol::crc {

inline constexpr uint16_t POLYNOMIAL = 0x1021;
inline constexpr uint16_t INITIAL_VALUE = 0xFFFF;
inline constexpr uint16_t XOR_OUT = 0x0000;
inline constexpr uint16_t CHECK_VALUE = 0x29B1;

/**
 * @brief Software lookup-table CRC implementation.
 */
uint16_t crc16_table(std::span<const uint8_t> data);

/**
 * @brief Default CRC implementation.
 */
uint16_t crc16(std::span<const uint8_t> data);

/**
 * @brief Verify a checksum.
 */
bool verify(std::span<const uint8_t> data, uint16_t expected);

} // namespace protocol::crc

#endif // PROTOCOLS_CRC_HPP
