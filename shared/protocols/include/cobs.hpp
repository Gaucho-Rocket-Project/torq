#ifndef COBS_HPP
#define COBS_HPP

#include <cstdint>
#include <cstddef>
#include <span>

namespace protocol::cobs {

// Maximum encoded capacity, including the frame delimiter.
constexpr size_t encoded_capacity(size_t input_size)
{
    return input_size + input_size / 254 + 2;
}

// Encode a byte buffer, including the terminating delimiter.
int encode(std::span<const uint8_t> input, std::span<uint8_t> output);

// Decode a byte buffer containing a complete COBS frame.
int decode(std::span<const uint8_t> input, std::span<uint8_t> output);

} // namespace protocol::cobs

#endif // COBS_HPP