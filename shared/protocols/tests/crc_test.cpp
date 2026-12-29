#include "crc.hpp"
#include "util.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <array>

namespace crc = protocol::crc;
using testing::run_test;

// ============================================================
// Test helpers
// ============================================================

static void check_crc(
    const uint8_t* data,
    size_t length,
    uint16_t expected)
{
    CHECK(crc::crc16(data, length) == expected);
    CHECK(crc::crc16_table(data, length) == expected);
}

static void check_equivalence(
    const uint8_t* data,
    size_t length)
{
    CHECK(
        crc::crc16(data, length) ==
        crc::crc16_table(data, length)
    );
}

// ============================================================
// Known-answer tests
// ============================================================

static void test_standard_check_value()
{
    const uint8_t data[] = {
        '1', '2', '3',
        '4', '5', '6',
        '7', '8', '9'
    };

    check_crc(data, sizeof(data), 0x29B1);
}

static void test_empty_payload()
{
    const uint8_t data[] = {0x00};

    check_crc(data, 0, 0xFFFF);
}

static void test_single_zero()
{
    const uint8_t data[] = {0x00};

    check_crc(data, sizeof(data), 0xE1F0);
}

static void test_single_ff()
{
    const uint8_t data[] = {0xFF};

    check_crc(data, sizeof(data), 0xFF00);
}

// ============================================================
// Backend equivalence tests
// ============================================================

static void test_all_single_byte_values()
{
    for (unsigned int i = 0; i < 256; ++i) {
        const uint8_t data =
            static_cast<uint8_t>(i);

        check_equivalence(&data, 1);
    }
}

static void test_all_byte_values()
{
    std::array<uint8_t, 256> data{};

    for (size_t i = 0; i < data.size(); ++i) {
        data[i] = static_cast<uint8_t>(i);
    }

    check_equivalence(data.data(), data.size());
}

static void test_all_zeros()
{
    std::array<uint8_t, 1024> data{};

    check_equivalence(data.data(), data.size());
}

static void test_all_ones()
{
    std::array<uint8_t, 1024> data{};

    data.fill(0xFF);

    check_equivalence(data.data(), data.size());
}

static void test_alternating_bits()
{
    std::array<uint8_t, 1024> data{};

    for (size_t i = 0; i < data.size(); ++i) {
        data[i] = (i % 2 == 0) ? 0xAA : 0x55;
    }

    check_equivalence(data.data(), data.size());
}

static void test_variable_lengths()
{
    std::array<uint8_t, 1024> data{};

    for (size_t i = 0; i < data.size(); ++i) {
        data[i] = static_cast<uint8_t>(i & 0xFF);
    }

    for (size_t length = 0;
         length <= data.size();
         ++length) {

        check_equivalence(data.data(), length);
    }
}

// ============================================================
// Verification tests
// ============================================================

static void test_verify_valid()
{
    const uint8_t data[] = {
        '1', '2', '3',
        '4', '5', '6',
        '7', '8', '9'
    };

    CHECK(
        crc::verify(data, sizeof(data), 0x29B1)
    );
}

static void test_verify_invalid()
{
    const uint8_t data[] = {
        '1', '2', '3',
        '4', '5', '6',
        '7', '8', '9'
    };

    CHECK(
        !crc::verify(data, sizeof(data), 0x0000)
    );
}

static void test_deterministic()
{
    const uint8_t data[] = {
        0xAB, 0xCD, 0xEF, 0x00
    };

    const uint16_t expected =
        crc::crc16(data, sizeof(data));

    for (int i = 0; i < 100; ++i) {
        CHECK(
            crc::crc16(data, sizeof(data)) == expected
        );
    }
}

int main()
{
    // Known-answer tests
    run_test("standard_check_value",
             test_standard_check_value);

    run_test("empty_payload",
             test_empty_payload);

    run_test("single_zero",
             test_single_zero);

    run_test("single_ff",
             test_single_ff);

    // Backend equivalence tests
    run_test("all_single_byte_values",
             test_all_single_byte_values);

    run_test("all_byte_values",
             test_all_byte_values);

    run_test("all_zeros",
             test_all_zeros);

    run_test("all_ones",
             test_all_ones);

    run_test("alternating_bits",
             test_alternating_bits);

    run_test("variable_lengths",
             test_variable_lengths);

    // Verification tests
    run_test("verify_valid",
             test_verify_valid);

    run_test("verify_invalid",
             test_verify_invalid);

    run_test("deterministic",
             test_deterministic);

    printf("\nAll 13 CRC tests passed.\n");

    return 0;
}