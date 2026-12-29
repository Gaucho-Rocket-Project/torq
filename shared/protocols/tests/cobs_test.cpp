#include "cobs.hpp"
#include "util.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <span>

using protocol::cobs::encode;
using protocol::cobs::decode;
using protocol::cobs::encoded_capacity;
using testing::run_test;

// ============================================================
// Test helpers
// ============================================================

template<size_t N, size_t M>
static void check_encoding(
    const std::array<uint8_t, N>& input,
    const std::array<uint8_t, M>& expected)
{
    std::array<uint8_t, encoded_capacity(N)> output{};

    const int result = encode(input, output);

    CHECK(result == static_cast<int>(M));

    CHECK(std::equal(
        expected.begin(),
        expected.end(),
        output.begin()
    ));
}

template<size_t N>
static void check_round_trip(
    const std::array<uint8_t, N>& input)
{
    std::array<uint8_t, encoded_capacity(N)> encoded{};
    std::array<uint8_t, N> decoded{};

    const int encoded_size = encode(input, encoded);

    CHECK(encoded_size > 0);
    CHECK(static_cast<size_t>(encoded_size) <= encoded.size());

    const auto frame =
        std::span<const uint8_t>(encoded)
            .first(static_cast<size_t>(encoded_size));

    CHECK(frame.back() == 0x00);

    for (size_t i = 0; i + 1 < frame.size(); ++i) {
        CHECK(frame[i] != 0x00);
    }

    const int decoded_size = decode(frame, decoded);

    CHECK(decoded_size == static_cast<int>(N));
    CHECK(decoded == input);
}

// ============================================================
// Capacity tests
// ============================================================

static void test_capacity_empty()
{
    CHECK(encoded_capacity(0) == 2);
}

static void test_capacity_small()
{
    CHECK(encoded_capacity(1) == 3);
    CHECK(encoded_capacity(10) == 12);
}

static void test_capacity_boundary()
{
    CHECK(encoded_capacity(253) == 255);
    CHECK(encoded_capacity(254) == 257);
    CHECK(encoded_capacity(255) == 258);
}

static void test_capacity_large()
{
    CHECK(encoded_capacity(508) == 512);
    CHECK(encoded_capacity(1024) == 1030);
}

// ============================================================
// Known-answer encoding tests
// ============================================================

static void test_encode_empty()
{
    check_encoding(
        std::array<uint8_t, 0>{},
        std::array<uint8_t, 2>{
            0x01, 0x00
        }
    );
}

static void test_encode_single_byte()
{
    check_encoding(
        std::array<uint8_t, 1>{
            0xAB
        },
        std::array<uint8_t, 3>{
            0x02, 0xAB, 0x00
        }
    );
}

static void test_encode_single_zero()
{
    check_encoding(
        std::array<uint8_t, 1>{
            0x00
        },
        std::array<uint8_t, 3>{
            0x01, 0x01, 0x00
        }
    );
}

static void test_encode_no_zeros()
{
    check_encoding(
        std::array<uint8_t, 3>{
            0x11, 0x22, 0x33
        },
        std::array<uint8_t, 5>{
            0x04, 0x11, 0x22, 0x33, 0x00
        }
    );
}

static void test_encode_embedded_zero()
{
    check_encoding(
        std::array<uint8_t, 3>{
            0x11, 0x00, 0x22
        },
        std::array<uint8_t, 5>{
            0x02, 0x11,
            0x02, 0x22,
            0x00
        }
    );
}

static void test_encode_multiple_zeros()
{
    check_encoding(
        std::array<uint8_t, 3>{
            0x00, 0x00, 0x00
        },
        std::array<uint8_t, 5>{
            0x01, 0x01, 0x01, 0x01, 0x00
        }
    );
}

// ============================================================
// Known-answer decoding tests
// ============================================================

static void test_decode_empty()
{
    const uint8_t input[] = {
        0x01, 0x00
    };

    CHECK(decode(input, {}) == 0);
}

static void test_decode_known_answer()
{
    const uint8_t input[] = {
        0x02, 0x11,
        0x02, 0x22,
        0x00
    };

    uint8_t output[3]{};

    CHECK(decode(input, output) == 3);

    CHECK(output[0] == 0x11);
    CHECK(output[1] == 0x00);
    CHECK(output[2] == 0x22);
}

// ============================================================
// Round-trip tests
// ============================================================

static void test_round_trip_empty()
{
    check_round_trip(std::array<uint8_t, 0>{});
}

static void test_round_trip_all_zeros()
{
    std::array<uint8_t, 128> input{};

    check_round_trip(input);
}

static void test_round_trip_all_nonzero()
{
    std::array<uint8_t, 128> input{};

    input.fill(0xAB);

    check_round_trip(input);
}

static void test_round_trip_mixed()
{
    const std::array<uint8_t, 8> input{
        0x00, 0x12, 0x34, 0x00,
        0x56, 0x00, 0x78, 0x00
    };

    check_round_trip(input);
}

static void test_round_trip_all_byte_values()
{
    std::array<uint8_t, 256> input{};

    for (size_t i = 0; i < input.size(); ++i) {
        input[i] = static_cast<uint8_t>(i);
    }

    check_round_trip(input);
}

static void test_round_trip_253_bytes()
{
    std::array<uint8_t, 253> input{};

    input.fill(0xAA);

    check_round_trip(input);
}

static void test_round_trip_254_bytes()
{
    std::array<uint8_t, 254> input{};

    input.fill(0xAA);

    check_round_trip(input);
}

static void test_round_trip_255_bytes()
{
    std::array<uint8_t, 255> input{};

    input.fill(0xAA);

    check_round_trip(input);
}

// ============================================================
// Error handling tests
// ============================================================

static void test_encode_insufficient_capacity()
{
    const uint8_t input[] = {
        0x11, 0x22, 0x33
    };

    uint8_t output[2]{};

    CHECK(encode(input, output) == -ENOSPC);
}

static void test_encode_empty_output()
{
    const uint8_t input[] = {0xAB};

    CHECK(encode(input, {}) == -ENOSPC);
}

static void test_decode_empty_input()
{
    uint8_t output[8]{};

    CHECK(decode({}, output) < 0);
}

static void test_decode_missing_delimiter()
{
    const uint8_t input[] = {
        0x02, 0xAB
    };

    uint8_t output[8]{};

    CHECK(decode(input, output) < 0);
}

static void test_decode_embedded_delimiter()
{
    const uint8_t input[] = {
        0x02, 0x00, 0xAB, 0x00
    };

    uint8_t output[8]{};

    CHECK(decode(input, output) < 0);
}

static void test_decode_truncated_block()
{
    const uint8_t input[] = {
        0x05, 0xAB, 0x00
    };

    uint8_t output[8]{};

    CHECK(decode(input, output) < 0);
}

static void test_decode_insufficient_capacity()
{
    const uint8_t input[] = {
        0x04, 0x11, 0x22, 0x33, 0x00
    };

    uint8_t output[2]{};

    CHECK(decode(input, output) < 0);
}

// ============================================================
// Span tests
// ============================================================

static void test_encode_input_subspan()
{
    const uint8_t input[] = {
        0xFF,
        0x11, 0x22,
        0xFF
    };

    uint8_t output[8]{};

    const auto subset =
        std::span<const uint8_t>(input).subspan(1, 2);

    CHECK(encode(subset, output) == 4);

    CHECK(output[0] == 0x03);
    CHECK(output[1] == 0x11);
    CHECK(output[2] == 0x22);
    CHECK(output[3] == 0x00);
}

static void test_encode_output_subspan()
{
    const uint8_t input[] = {
        0x11, 0x22
    };

    std::array<uint8_t, 8> output{};

    output.fill(0xAA);

    auto subset =
        std::span<uint8_t>(output).subspan(2, 4);

    CHECK(encode(input, subset) == 4);

    CHECK(output[0] == 0xAA);
    CHECK(output[1] == 0xAA);

    CHECK(output[2] == 0x03);
    CHECK(output[3] == 0x11);
    CHECK(output[4] == 0x22);
    CHECK(output[5] == 0x00);

    CHECK(output[6] == 0xAA);
    CHECK(output[7] == 0xAA);
}

static void test_input_unchanged()
{
    const std::array<uint8_t, 4> input{
        0x11, 0x00, 0x22, 0x33
    };

    const auto original = input;

    std::array<uint8_t, 8> encoded{};

    CHECK(encode(input, encoded) > 0);
    CHECK(input == original);
}

// ============================================================
// Test runner
// ============================================================

int main()
{
    // Capacity
    run_test("capacity_empty", test_capacity_empty);
    run_test("capacity_small", test_capacity_small);
    run_test("capacity_boundary", test_capacity_boundary);
    run_test("capacity_large", test_capacity_large);

    // Encoding
    run_test("encode_empty", test_encode_empty);
    run_test("encode_single_byte", test_encode_single_byte);
    run_test("encode_single_zero", test_encode_single_zero);
    run_test("encode_no_zeros", test_encode_no_zeros);
    run_test("encode_embedded_zero", test_encode_embedded_zero);
    run_test("encode_multiple_zeros", test_encode_multiple_zeros);

    // Decoding
    run_test("decode_empty", test_decode_empty);
    run_test("decode_known_answer", test_decode_known_answer);

    // Round trips
    run_test("round_trip_empty", test_round_trip_empty);
    run_test("round_trip_all_zeros", test_round_trip_all_zeros);
    run_test("round_trip_all_nonzero", test_round_trip_all_nonzero);
    run_test("round_trip_mixed", test_round_trip_mixed);
    run_test("round_trip_all_byte_values", test_round_trip_all_byte_values);
    run_test("round_trip_253_bytes", test_round_trip_253_bytes);
    run_test("round_trip_254_bytes", test_round_trip_254_bytes);
    run_test("round_trip_255_bytes", test_round_trip_255_bytes);

    // Error handling
    run_test("encode_insufficient_capacity", test_encode_insufficient_capacity);
    run_test("encode_empty_output", test_encode_empty_output);
    run_test("decode_empty_input", test_decode_empty_input);
    run_test("decode_missing_delimiter", test_decode_missing_delimiter);
    run_test("decode_embedded_delimiter", test_decode_embedded_delimiter);
    run_test("decode_truncated_block", test_decode_truncated_block);
    run_test("decode_insufficient_capacity", test_decode_insufficient_capacity);

    // Spans
    run_test("encode_input_subspan", test_encode_input_subspan);
    run_test("encode_output_subspan", test_encode_output_subspan);
    run_test("input_unchanged", test_input_unchanged);

    std::printf("\nAll 30 COBS tests passed.\n");

    return 0;
}