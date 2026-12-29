#include "cobs.hpp"
#include "cobs.h"

#include <algorithm>
#include <cerrno>
#include <limits>

namespace protocol::cobs {

namespace {

constexpr auto MAX_RESULT =
    static_cast<size_t>(std::numeric_limits<int>::max());

} // namespace

int encode(std::span<const uint8_t> input, std::span<uint8_t> output)
{
    if (input.size() > MAX_RESULT) {
        return -EOVERFLOW;
    }

    if (output.size() < encoded_capacity(input.size())) {
        return -ENOSPC;
    }

    if (input.empty()) {
        output[0] = 0x01;
        output[1] = 0x00;
        return 2;
    }

    size_t written = 0;

    const auto result = ::cobs_encode(
        input.data(),
        input.size(),
        output.data(),
        output.size(),
        &written
    );

    if (result != COBS_RET_SUCCESS) {
        return -EINVAL;
    }

    if (written > MAX_RESULT) {
        return -EOVERFLOW;
    }

    return static_cast<int>(written);
}

int decode(std::span<const uint8_t> input, std::span<uint8_t> output)
{
    if (input.size() < 2 || input.back() != 0x00) {
        return -EBADMSG;
    }

    // Reject embedded delimiters.
    const auto body = input.first(input.size() - 1);

    if (std::find(body.begin(), body.end(), 0x00)
        != body.end()) {
        return -EBADMSG;
    }

    // Empty encoded payload.
    if (input.size() == 2 && input[0] == 0x01) {
        return 0;
    }

    if (output.empty()) {
        return -ENOSPC;
    }

    size_t written = 0;
    size_t consumed = 0;

    const auto result = ::cobs_decode(
        input.data(),
        input.size(),
        output.data(),
        output.size(),
        &written,
        &consumed
    );

    if (result != COBS_RET_SUCCESS) {
        return -EBADMSG;
    }

    if (consumed != input.size()) {
        return -EBADMSG;
    }

    if (written > MAX_RESULT) {
        return -EOVERFLOW;
    }

    return static_cast<int>(written);
}

} // namespace protocol::cobs