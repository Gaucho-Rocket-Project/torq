#include "demo_protocol.hpp"

#include <assert.h>
#include <stdio.h>
#include <string.h>

using namespace protocol;

namespace {

enum class Scenario {
    SUCCESS,
    INTERNAL_FAILURE,
    INVALID_STATE
};

struct Responses {
    Message messages[2]{};
    size_t count = 0;
};

/**
 * @brief Process a request against a simulated service.
 */
Responses dispatch(const Message& request, Scenario scenario)
{
    Responses responses{};

    if (request.type != MessageType::REQUEST || request.result != Result::NONE) {
        responses.messages[0] = {
            request.request_id,
            MessageType::REJECTED,
            Result::INVALID_REQUEST
        };
        responses.count = 1;
        return responses;
    }

    if (scenario == Scenario::INVALID_STATE) {
        responses.messages[0] = {
            request.request_id,
            MessageType::REJECTED,
            Result::INVALID_STATE
        };
        responses.count = 1;
        return responses;
    }

    // Simulated request acceptance.
    responses.messages[0] = {
        request.request_id,
        MessageType::ACCEPTED,
        Result::NONE
    };

    // Inject a simulated operation result.
    if (scenario == Scenario::INTERNAL_FAILURE) {
        responses.messages[1] = {
            request.request_id,
            MessageType::FAILED,
            Result::INTERNAL_ERROR
        };
    } else {
        responses.messages[1] = {
            request.request_id,
            MessageType::COMPLETED,
            Result::SUCCESS
        };
    }

    responses.count = 2;
    return responses;
}

/**
 * @brief Serialize and display a mock response.
 */
void print_response(const Message& response)
{
    char buffer[128]{};

    const int length = encode(
        response,
        buffer,
        sizeof(buffer)
    );

    assert(length > 0);

    printf("RX: %s", buffer);
}

/**
 * @brief Exercise the complete native simulation.
 */
Responses run_test(const char* text, Scenario scenario)
{
    Message request{};

    printf("TX: %s\n", text);

    assert(decode(text, strlen(text), request));

    const Responses responses = dispatch(
        request,
        scenario
    );

    for (size_t i = 0; i < responses.count; ++i) {
        assert(
            responses.messages[i].request_id ==
            request.request_id
        );

        print_response(responses.messages[i]);
    }

    return responses;
}

} // namespace

int main()
{
    printf("\nTest 1: Success\n");

    const auto success = run_test(
        "42,REQUEST,NONE",
        Scenario::SUCCESS
    );

    assert(success.count == 2);
    assert(success.messages[0].type == MessageType::ACCEPTED);
    assert(success.messages[1].type == MessageType::COMPLETED);
    assert(success.messages[1].result == Result::SUCCESS);

    printf("\nTest 2: Internal failure\n");

    const auto failure = run_test(
        "43,REQUEST,NONE",
        Scenario::INTERNAL_FAILURE
    );

    assert(failure.count == 2);
    assert(failure.messages[0].type == MessageType::ACCEPTED);
    assert(failure.messages[1].type == MessageType::FAILED);
    assert(failure.messages[1].result == Result::INTERNAL_ERROR);

    printf("\nTest 3: Invalid state\n");

    const auto rejected = run_test(
        "44,REQUEST,NONE",
        Scenario::INVALID_STATE
    );

    assert(rejected.count == 1);
    assert(rejected.messages[0].type == MessageType::REJECTED);
    assert(rejected.messages[0].result == Result::INVALID_STATE);

    printf("\nAll dispatcher tests passed\n");

    return 0;
}