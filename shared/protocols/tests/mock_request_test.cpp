#include "demo_protocol.hpp"

#include <assert.h>
#include <stdio.h>

using namespace protocol;

namespace {

void validate_response(const Message& response,
                       uint32_t expected_id,
                       MessageType expected_type,
                       Result expected_result)
{
    char buffer[128]{};

    const int length = encode(
        response,
        buffer,
        sizeof(buffer)
    );

    assert(length > 0);

    Message decoded{};

    assert(decode(buffer, length, decoded));

    assert(decoded.request_id == expected_id);
    assert(decoded.type == expected_type);
    assert(decoded.result == expected_result);

    printf("PASS: %s", buffer);
}

} // namespace

int main()
{
    // Successful simulated operation.
    validate_response(
        {1, MessageType::ACCEPTED, Result::NONE},
        1, MessageType::ACCEPTED, Result::NONE
    );

    validate_response(
        {1, MessageType::COMPLETED, Result::SUCCESS},
        1, MessageType::COMPLETED, Result::SUCCESS
    );

    // Failed simulated operation.
    validate_response(
        {2, MessageType::ACCEPTED, Result::NONE},
        2, MessageType::ACCEPTED, Result::NONE
    );

    validate_response(
        {2, MessageType::FAILED, Result::INTERNAL_ERROR},
        2, MessageType::FAILED, Result::INTERNAL_ERROR
    );

    // Rejected simulated operation.
    validate_response(
        {3, MessageType::REJECTED, Result::INVALID_STATE},
        3, MessageType::REJECTED, Result::INVALID_STATE
    );

    printf("\nAll response validation tests passed\n");

    return 0;
}