#include "demo_protocol.hpp"

#include <assert.h>
#include <stdio.h>
#include <string.h>

using namespace protocol;

namespace {

void test_valid(const char* text)
{
    Message message{};

    assert(decode(text, strlen(text), message));

    printf("PASS valid: %s\n", text);
}

void test_invalid(const char* text)
{
    Message message{};

    assert(!decode(text, strlen(text), message));

    printf("PASS invalid: %s\n", text);
}

void test_roundtrip(const Message& original)
{
    char buffer[128]{};

    const int length = encode(
        original, buffer, sizeof(buffer)
    );

    assert(length > 0);

    Message decoded{};

    assert(decode(buffer, length, decoded));

    assert(decoded.request_id == original.request_id);
    assert(decoded.type == original.type);
    assert(decoded.result == original.result);
    assert(decoded.command == original.command);

    printf("PASS roundtrip: %s", buffer);
}

} // namespace

int main()
{
    // Valid messages.
    test_valid("1,REQUEST,NONE");
    test_valid("1,ACCEPTED,NONE");
    test_valid("1,COMPLETED,SUCCESS");
    test_valid("2,FAILED,INTERNAL_ERROR");
    test_valid("3,REJECTED,INVALID_STATE");
    test_valid("4294967295,REQUEST,NONE");
    test_valid("1,REQUEST,NONE\r\n");
    test_valid("42,REQUEST,NONE,START_LOGGING\n");
    test_valid("43,REQUEST,NONE,STOP_LOGGING\r\n");
    test_valid("44,REQUEST,NONE,EJECT_SD\n");

    // Invalid request IDs.
    test_invalid("abc,REQUEST,NONE");
    test_invalid("-1,REQUEST,NONE");
    test_invalid("+1,REQUEST,NONE");
    test_invalid("4294967296,REQUEST,NONE");
    test_invalid(",REQUEST,NONE");

    // Invalid message types and results.
    test_invalid("1,INVALID,NONE");
    test_invalid("1,REQUEST,INVALID");
    test_invalid("1,REQUEST,SUCCESS");
    test_invalid("1,COMPLETED,NONE");
    test_invalid("1,FAILED,SUCCESS");

    // Malformed messages.
    test_invalid("");
    test_invalid("1");
    test_invalid("1,REQUEST");
    test_invalid("1,,NONE");
    test_invalid("1,REQUEST,");
    test_invalid("1,REQUEST,NONE,EXTRA");
    test_invalid("1,REQUEST,NONE garbage");
    test_invalid("1,REQUEST,NONE\nEXTRA");
    test_invalid(" 1,REQUEST,NONE");
    test_invalid("1,REQUEST,NONE,");
    test_invalid("1,REQUEST,NONE,NONE");
    test_invalid("1,REQUEST,NONE,START_LOGGING,EXTRA");
    test_invalid("1,ACCEPTED,NONE,START_LOGGING");
    test_invalid("1,COMPLETED,SUCCESS,EJECT_SD");
    test_invalid("1,REQUEST,,START_LOGGING");
    test_invalid("1,REQUEST,NONE,START_LOGGING garbage");

    // A failed decode must not partially overwrite the caller's message.
    Message unchanged{99, MessageType::REQUEST, Result::NONE, Command::STOP_LOGGING};
    const char malformed[] = "42,REQUEST,NONE,BAD_COMMAND";
    assert(!decode(malformed, sizeof(malformed) - 1, unchanged));
    assert(unchanged.request_id == 99 && unchanged.command == Command::STOP_LOGGING);

    test_roundtrip({42, MessageType::REQUEST, Result::NONE, Command::START_LOGGING});
    test_roundtrip({43, MessageType::REQUEST, Result::NONE, Command::STOP_LOGGING});
    test_roundtrip({44, MessageType::REQUEST, Result::NONE, Command::EJECT_SD});

    // Roundtrip validation.
    test_roundtrip({
        1, MessageType::REQUEST, Result::NONE
    });

    test_roundtrip({
        2, MessageType::ACCEPTED, Result::NONE
    });

    test_roundtrip({
        3, MessageType::COMPLETED, Result::SUCCESS
    });

    test_roundtrip({
        4, MessageType::FAILED, Result::INTERNAL_ERROR
    });

    test_roundtrip({
        5, MessageType::REJECTED, Result::INVALID_STATE
    });

    // Invalid encoder input.
    char buffer[128]{};

    assert(encode({1, MessageType::ACCEPTED, Result::NONE, Command::START_LOGGING},
                  buffer, sizeof(buffer)) < 0);
    assert(encode({1, MessageType::REQUEST, Result::NONE, static_cast<Command>(255)},
                  buffer, sizeof(buffer)) < 0);

    assert(encode(
        {1, MessageType::REQUEST, Result::SUCCESS},
        buffer,
        sizeof(buffer)
    ) < 0);

    // Insufficient buffer capacity.
    char small[4]{};

    assert(encode(
        {1, MessageType::REQUEST, Result::NONE},
        small,
        sizeof(small)
    ) < 0);

    printf("\nAll protocol validation tests passed\n");

    return 0;
}
