#include "cobs.hpp"
#include "cobs.h"

#include <errno.h>
#include <limits.h>

namespace protocol::cobs {

namespace {

int translate_error(cobs_ret_t result)
{
    switch (result) {
        case COBS_RET_SUCCESS:
            return 0;

        case COBS_RET_ERR_BAD_ARG:
            return -EINVAL;

        case COBS_RET_ERR_BAD_PAYLOAD:
            return -EBADMSG;

        case COBS_RET_ERR_EXHAUSTED:
            return -ENOSPC;

        default:
            return -EIO;
    }
}

} // namespace

int encode(const uint8_t* input, size_t length, uint8_t* output, size_t capacity)
{
    if (input == nullptr || output == nullptr) {
        return -EINVAL;
    }
    if (length > INT_MAX) {
        return -EOVERFLOW;
    }
    if (capacity < 2) {
        return -ENOSPC;
    }

    size_t encoded_length = 0;
    const auto result = cobs_encode(input, length, output, capacity, &encoded_length);
    if (result != COBS_RET_SUCCESS) {
        return translate_error(result);
    }
    if (encoded_length > INT_MAX) {
        return -EOVERFLOW;
    }
    return static_cast<int>(encoded_length);
}

int decode(const uint8_t* input, size_t length, uint8_t* output, size_t capacity)
{
    if (input == nullptr || output == nullptr) {
        return -EINVAL;
    }
    if (length > INT_MAX) {
        return -EOVERFLOW;
    }
    if (length < 2 || input[length - 1] != DELIMITER) {
        return -EBADMSG;
    }

    size_t decoded_length = 0;
    size_t consumed = 0;
    const auto result = cobs_decode(input, length, output, capacity,
                                    &decoded_length, &consumed);
    if (result != COBS_RET_SUCCESS) {
        return translate_error(result);
    }
    // The wrapper accepts exactly one frame, not a prefix of a stream.
    if (consumed != length) {
        return -EBADMSG;
    }
    return static_cast<int>(decoded_length);
}

} // namespace protocol::cobs
