#ifndef PROTOCOLS_CRC_HPP
#define PROTOCOLS_CRC_HPP

#include <stddef.h>
#include <stdint.h>

namespace protocol::crc {

inline constexpr uint16_t CRC16_POLYNOMIAL = 0x1021;
inline constexpr uint16_t CRC16_INITIAL = 0xFFFF;
inline constexpr uint16_t CRC16_XOR_OUT = 0x0000;
inline constexpr uint16_t CRC16_CHECK = 0x29B1;

inline constexpr size_t CRC16_TABLE_SIZE = 256;

/**
 * @brief Software lookup-table CRC implementation.
 */
uint16_t crc16_table(const uint8_t* data, size_t length);

/**
 * @brief Default CRC implementation.
 */
uint16_t crc16(const uint8_t* data, size_t length);

/**
 * @brief Verify a checksum.
 */
bool verify(const uint8_t* data, size_t length, uint16_t expected);

} // namespace protocol::crc

#endif // PROTOCOLS_CRC_HPP
