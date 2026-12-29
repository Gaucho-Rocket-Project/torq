#ifndef COBS_HPP
#define COBS_HPP

#include <stddef.h>
#include <stdint.h>

namespace protocol::cobs {

inline constexpr uint8_t DELIMITER = 0x00;

/**
 * @brief Maximum encoded frame size, including delimiter.
 */
constexpr size_t encoded_capacity(size_t length)
{
    return length + length / 254 + 2;
}

/**
 * @brief Encode a binary payload into a COBS frame.
 *
 * The resulting frame includes the trailing delimiter.
 * Input and output buffers must not overlap.
 *
 * @return Number of bytes written, or negative errno.
 */
int encode(
    const uint8_t* input,
    size_t length,
    uint8_t* output,
    size_t capacity
);

/**
 * @brief Decode one complete COBS frame.
 *
 * Input must include the trailing delimiter.
 * Input and output buffers must not overlap.
 *
 * @return Number of decoded bytes, or negative errno.
 */
int decode(
    const uint8_t* input,
    size_t length,
    uint8_t* output,
    size_t capacity
);

} // namespace protocol::cobs

#endif // COBS_HPP