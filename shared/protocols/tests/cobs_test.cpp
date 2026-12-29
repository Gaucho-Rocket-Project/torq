#include "cobs.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cerrno>
#include <array>

namespace cobs = protocol::cobs;

// Unlike assert(), CHECK remains enabled in Release builds.
#define CHECK(condition)                                       \
    do {                                                       \
        if (!(condition)) {                                    \
            fprintf(stderr,                                    \
                    "[ FAIL ] %s:%d: %s\n",                    \
                    __FILE__, __LINE__, #condition);           \
            std::abort();                                      \
        }                                                      \
    } while (false)

static void check_encoding(
    const uint8_t* input,
    size_t input_length,
    const uint8_t* expected,
    size_t expected_length)
{
    uint8_t encoded[1024]{};

    const int result = cobs::encode(
        input,
        input_length,
        encoded,
        sizeof(encoded)
    );

    CHECK(result >= 0);
    CHECK(static_cast<size_t>(result) == expected_length);
    CHECK(memcmp(encoded, expected, expected_length) == 0);
}

static void check_round_trip(
    const uint8_t* input,
    size_t input_length)
{
    uint8_t encoded[1024]{};
    uint8_t decoded[1024]{};

    const int encoded_length = cobs::encode(
        input,
        input_length,
        encoded,
        sizeof(encoded)
    );

    CHECK(encoded_length > 0);

    CHECK(
        static_cast<size_t>(encoded_length)
        <= cobs::encoded_capacity(input_length)
    );

    CHECK(encoded[encoded_length - 1] == cobs::DELIMITER);

    const int decoded_length = cobs::decode(
        encoded,
        static_cast<size_t>(encoded_length),
        decoded,
        sizeof(decoded)
    );

    CHECK(decoded_length >= 0);
    CHECK(static_cast<size_t>(decoded_length) == input_length);
    CHECK(memcmp(input, decoded, input_length) == 0);
}

// ============================================================
// Encoding tests
// ============================================================

static void test_empty_payload()
{
    const uint8_t input[] = {0x00};

    const uint8_t expected[] = {
        0x01, 0x00
    };

    check_encoding(
        input,
        0,
        expected,
        sizeof(expected)
    );

    check_round_trip(input, 0);
}

static void test_single_byte()
{
    const uint8_t input[] = {
        0xAB
    };

    const uint8_t expected[] = {
        0x02, 0xAB, 0x00
    };

    check_encoding(
        input,
        sizeof(input),
        expected,
        sizeof(expected)
    );
}

static void test_embedded_zero()
{
    const uint8_t input[] = {
        0xAB, 0x00, 0xCD
    };

    const uint8_t expected[] = {
        0x02, 0xAB,
        0x02, 0xCD,
        0x00
    };

    check_encoding(
        input,
        sizeof(input),
        expected,
        sizeof(expected)
    );
}

static void test_all_zeros()
{
    const uint8_t input[] = {
        0x00, 0x00, 0x00
    };

    const uint8_t expected[] = {
        0x01, 0x01, 0x01, 0x01, 0x00
    };

    check_encoding(
        input,
        sizeof(input),
        expected,
        sizeof(expected)
    );
}

static void test_leading_zero()
{
    const uint8_t input[] = {
        0x00, 0xAB
    };

    const uint8_t expected[] = {
        0x01, 0x02, 0xAB, 0x00
    };

    check_encoding(
        input,
        sizeof(input),
        expected,
        sizeof(expected)
    );
}

static void test_trailing_zero()
{
    const uint8_t input[] = {
        0xAB, 0x00
    };

    const uint8_t expected[] = {
        0x02, 0xAB, 0x01, 0x00
    };

    check_encoding(
        input,
        sizeof(input),
        expected,
        sizeof(expected)
    );
}

// ============================================================
// Round-trip tests
// ============================================================

static void test_round_trip()
{
    const uint8_t input[] = {
        0x00, 0xAB, 0xCD, 0x00,
        0xEF, 0xFF, 0x00
    };

    check_round_trip(input, sizeof(input));
}

static void test_block_boundary()
{
    constexpr size_t lengths[] = {
        253,
        254,
        255,
        508,
        509
    };

    std::array<uint8_t, 509> input{};

    input.fill(0xAB);

    for (const size_t length : lengths) {
        check_round_trip(input.data(), length);
    }
}

static void test_all_byte_values()
{
    std::array<uint8_t, 256> input{};

    for (size_t i = 0; i < input.size(); ++i) {
        input[i] = static_cast<uint8_t>(i);
    }

    check_round_trip(
        input.data(),
        input.size()
    );
}

// ============================================================
// Buffer capacity tests
// ============================================================

static void test_insufficient_capacity()
{
    const uint8_t input[] = {
        0xAB, 0xCD, 0xEF
    };

    uint8_t encoded[2]{};

    const int result = cobs::encode(
        input,
        sizeof(input),
        encoded,
        sizeof(encoded)
    );

    CHECK(result == -ENOSPC);
}

static void test_insufficient_decode_capacity()
{
    const uint8_t encoded[] = {
        0x04, 0xAB, 0xCD, 0xEF, 0x00
    };

    uint8_t decoded[2]{};

    const int result = cobs::decode(
        encoded,
        sizeof(encoded),
        decoded,
        sizeof(decoded)
    );

    CHECK(result == -ENOSPC);
}

static void test_exact_encode_capacity()
{
    const uint8_t input[] = {
        0xAB, 0xCD, 0xEF
    };

    std::array<
        uint8_t,
        cobs::encoded_capacity(sizeof(input))
    > encoded{};

    const int result = cobs::encode(
        input,
        sizeof(input),
        encoded.data(),
        encoded.size()
    );

    CHECK(result == 5);
}

static void test_exact_decode_capacity()
{
    const uint8_t encoded[] = {
        0x04, 0xAB, 0xCD, 0xEF, 0x00
    };

    const uint8_t expected[] = {
        0xAB, 0xCD, 0xEF
    };

    uint8_t decoded[3]{};

    const int result = cobs::decode(
        encoded,
        sizeof(encoded),
        decoded,
        sizeof(decoded)
    );

    CHECK(result == 3);
    CHECK(memcmp(decoded, expected, sizeof(expected)) == 0);
}

// ============================================================
// Malformed frame tests
// ============================================================

static void test_missing_delimiter()
{
    const uint8_t encoded[] = {
        0x03, 0xAB, 0xCD
    };

    uint8_t decoded[32]{};

    CHECK(cobs::decode(
        encoded,
        sizeof(encoded),
        decoded,
        sizeof(decoded)
    ) == -EBADMSG);
}

static void test_malformed_frame()
{
    const uint8_t encoded[] = {
        0x05, 0xAB, 0x00
    };

    uint8_t decoded[32]{};

    CHECK(cobs::decode(
        encoded,
        sizeof(encoded),
        decoded,
        sizeof(decoded)
    ) == -EBADMSG);
}

static void test_multiple_frames()
{
    const uint8_t encoded[] = {
        0x02, 0xAB, 0x00,
        0x02, 0xCD, 0x00
    };

    uint8_t decoded[32]{};

    CHECK(cobs::decode(
        encoded,
        sizeof(encoded),
        decoded,
        sizeof(decoded)
    ) == -EBADMSG);
}

static void test_invalid_code_byte()
{
    const uint8_t encoded[] = {
        0x00, 0xAB, 0x00
    };

    uint8_t decoded[32]{};

    CHECK(cobs::decode(
        encoded,
        sizeof(encoded),
        decoded,
        sizeof(decoded)
    ) == -EBADMSG);
}

// ============================================================
// Invalid argument tests
// ============================================================

static void test_null_encode_input()
{
    uint8_t encoded[32]{};

    CHECK(cobs::encode(
        nullptr,
        1,
        encoded,
        sizeof(encoded)
    ) == -EINVAL);
}

static void test_null_encode_output()
{
    const uint8_t input[] = {0xAB};

    CHECK(cobs::encode(
        input,
        sizeof(input),
        nullptr,
        32
    ) == -EINVAL);
}

static void test_null_decode_input()
{
    uint8_t decoded[32]{};

    CHECK(cobs::decode(
        nullptr,
        1,
        decoded,
        sizeof(decoded)
    ) == -EINVAL);
}

static void test_null_decode_output()
{
    const uint8_t encoded[] = {
        0x02, 0xAB, 0x00
    };

    CHECK(cobs::decode(
        encoded,
        sizeof(encoded),
        nullptr,
        32
    ) == -EINVAL);
}

static void run_test(const char* name, void (*test)())
{
    printf("[ RUN  ] %s\n", name);

    test();

    printf("[ PASS ] %s\n", name);
}

int main()
{
    // Encoding tests
    run_test("empty_payload", test_empty_payload);
    run_test("single_byte", test_single_byte);
    run_test("embedded_zero", test_embedded_zero);
    run_test("all_zeros", test_all_zeros);
    run_test("leading_zero", test_leading_zero);
    run_test("trailing_zero", test_trailing_zero);

    // Round-trip tests
    run_test("round_trip", test_round_trip);
    run_test("block_boundary", test_block_boundary);
    run_test("all_byte_values", test_all_byte_values);

    // Buffer capacity tests
    run_test("insufficient_capacity", test_insufficient_capacity);
    run_test("insufficient_decode_capacity", test_insufficient_decode_capacity);
    run_test("exact_encode_capacity", test_exact_encode_capacity);
    run_test("exact_decode_capacity", test_exact_decode_capacity);

    // Malformed frame tests
    run_test("missing_delimiter", test_missing_delimiter);
    run_test("malformed_frame", test_malformed_frame);
    run_test("multiple_frames", test_multiple_frames);
    run_test("invalid_code_byte", test_invalid_code_byte);

    // Invalid argument tests
    run_test("null_encode_input", test_null_encode_input);
    run_test("null_encode_output", test_null_encode_output);
    run_test("null_decode_input", test_null_decode_input);
    run_test("null_decode_output", test_null_decode_output);

    printf("\nAll 21 COBS wrapper tests passed.\n");

    return 0;
}