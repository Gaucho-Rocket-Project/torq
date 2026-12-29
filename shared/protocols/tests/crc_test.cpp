#include "crc.hpp"
#include "util.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <span>

using protocol::crc::crc16;
using protocol::crc::crc16_table;
using protocol::crc::verify;
using testing::run_test;

namespace {

constexpr uint8_t CHECK_DATA[] = {
    '1', '2', '3', '4', '5',
    '6', '7', '8', '9'
};

} // namespace

// ============================================================
// Known-answer tests
// ============================================================

static void test_bitwise_known_answer()
{
    CHECK(crc16(CHECK_DATA) == 0x29B1);
}

static void test_table_known_answer()
{
    CHECK(crc16_table(CHECK_DATA) == 0x29B1);
}

static void test_bitwise_empty()
{
    const std::span<const uint8_t> data{};

    CHECK(crc16(data) == 0xFFFF);
}

static void test_table_empty()
{
    const std::span<const uint8_t> data{};

    CHECK(crc16_table(data) == 0xFFFF);
}

static void test_single_zero()
{
    const uint8_t data[] = {0x00};

    CHECK(crc16(data) == 0xE1F0);
    CHECK(crc16_table(data) == 0xE1F0);
}

static void test_single_ff()
{
    const uint8_t data[] = {0xFF};

    CHECK(crc16(data) == 0xFF00);
    CHECK(crc16_table(data) == 0xFF00);
}

// ============================================================
// Implementation equivalence
// ============================================================

static void test_all_single_byte_values()
{
    uint8_t data[1]{};

    for (unsigned i = 0; i <= 255; ++i) {
        data[0] = static_cast<uint8_t>(i);

        CHECK(crc16(data) == crc16_table(data));
    }
}

static void test_sequential_bytes()
{
    std::array<uint8_t, 256> data{};

    for (size_t i = 0; i < data.size(); ++i) {
        data[i] = static_cast<uint8_t>(i);
    }

    CHECK(crc16(data) == crc16_table(data));
}

static void test_embedded_zeros()
{
    const uint8_t data[] = {
        0x12, 0x00, 0x34, 0x00,
        0x56, 0x00, 0x78, 0x00
    };

    CHECK(crc16(data) == crc16_table(data));
}

static void test_repeated_bytes()
{
    std::array<uint8_t, 128> data{};

    data.fill(0xAA);

    CHECK(crc16(data) == crc16_table(data));

    data.fill(0x55);

    CHECK(crc16(data) == crc16_table(data));

    data.fill(0xFF);

    CHECK(crc16(data) == crc16_table(data));
}

static void test_variable_lengths()
{
    std::array<uint8_t, 256> data{};

    for (size_t i = 0; i < data.size(); ++i) {
        data[i] = static_cast<uint8_t>(i);
    }

    const std::span<const uint8_t> bytes(data);

    for (size_t n = 0; n <= bytes.size(); ++n) {
        const auto subset = bytes.first(n);

        CHECK(crc16(subset) == crc16_table(subset));
    }
}

// ============================================================
// Verification tests
// ============================================================

static void test_verify_valid()
{
    CHECK(verify(CHECK_DATA, 0x29B1));
}

static void test_verify_invalid()
{
    CHECK(!verify(CHECK_DATA, 0x0000));
}

static void test_verify_empty()
{
    const std::span<const uint8_t> data{};

    CHECK(verify(data, 0xFFFF));
    CHECK(!verify(data, 0x0000));
}

static void test_corrupted_data()
{
    uint8_t data[] = {
        0x12, 0x34, 0x56, 0x78
    };

    const uint16_t expected = crc16(data);

    CHECK(verify(data, expected));

    data[2] ^= 0x01;

    CHECK(!verify(data, expected));
}

static void test_corrupted_crc()
{
    const uint16_t expected = crc16(CHECK_DATA);

    const uint16_t corrupted =
        static_cast<uint16_t>(expected ^ 0x0001);

    CHECK(!verify(CHECK_DATA, corrupted));
}

// ============================================================
// Span-specific tests
// ============================================================

static void test_subspan()
{
    const uint8_t buffer[] = {
        0xAA, 0xBB,
        '1', '2', '3', '4', '5',
        '6', '7', '8', '9',
        0xCC, 0xDD
    };

    const std::span<const uint8_t> bytes(buffer);

    const auto subset = bytes.subspan(2, 9);

    CHECK(subset.size() == 9);
    CHECK(crc16(subset) == 0x29B1);
    CHECK(crc16_table(subset) == 0x29B1);
}

static void test_empty_subspan()
{
    const uint8_t buffer[] = {
        0x12, 0x34
    };

    const std::span<const uint8_t> bytes(buffer);

    const auto subset = bytes.first(0);

    CHECK(subset.empty());
    CHECK(crc16(subset) == 0xFFFF);
    CHECK(crc16_table(subset) == 0xFFFF);
}

static void test_mutable_span()
{
    uint8_t buffer[] = {
        '1', '2', '3', '4', '5',
        '6', '7', '8', '9'
    };

    std::span<uint8_t> bytes(buffer);

    CHECK(crc16(bytes) == 0x29B1);
    CHECK(crc16_table(bytes) == 0x29B1);
}

static void test_input_unchanged()
{
    std::array<uint8_t, 4> data{
        0x12, 0x34, 0x56, 0x78
    };

    const auto original = data;

    const auto bitwise = crc16(data);
    const auto table = crc16_table(data);

    CHECK(bitwise == table);
    CHECK(verify(data, bitwise));
    CHECK(data == original);
}

// ============================================================
// Test runner
// ============================================================

int main()
{
    // Known-answer tests
    run_test("bitwise_known_answer", test_bitwise_known_answer);
    run_test("table_known_answer", test_table_known_answer);
    run_test("bitwise_empty", test_bitwise_empty);
    run_test("table_empty", test_table_empty);
    run_test("single_zero", test_single_zero);
    run_test("single_ff", test_single_ff);

    // Implementation equivalence
    run_test("all_single_byte_values", test_all_single_byte_values);
    run_test("sequential_bytes", test_sequential_bytes);
    run_test("embedded_zeros", test_embedded_zeros);
    run_test("repeated_bytes", test_repeated_bytes);
    run_test("variable_lengths", test_variable_lengths);

    // Verification
    run_test("verify_valid", test_verify_valid);
    run_test("verify_invalid", test_verify_invalid);
    run_test("verify_empty", test_verify_empty);
    run_test("corrupted_data", test_corrupted_data);
    run_test("corrupted_crc", test_corrupted_crc);

    // Span-specific tests
    run_test("subspan", test_subspan);
    run_test("empty_subspan", test_empty_subspan);
    run_test("mutable_span", test_mutable_span);
    run_test("input_unchanged", test_input_unchanged);

    std::printf("\nAll 20 CRC tests passed.\n");

    return 0;
}