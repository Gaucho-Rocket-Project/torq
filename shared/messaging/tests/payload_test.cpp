#include "catalog.hpp"
#include "payload.hpp"
#include "interface.hpp"
#include "util.hpp"

#include <array>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <span>
#include <type_traits>

using messaging::LoadCell;
using messaging::PacketType;
using messaging::serialize_payload;
using messaging::deserialize_payload;
using testing::run_test;

// ============================================================
// Test data
// ============================================================

static constexpr LoadCell SAMPLE{
    .sequence = 0x01020304,
    .time_boot_ms = 1000,
    .sample_time_ms = 990,
    .raw = -2,
    .input_uv = 0x1234,
    .force_mn = -100,
    .error = 0,
    .flags = messaging::LOAD_ENABLED |
             messaging::LOAD_RAW_VALID |
             messaging::LOAD_FORCE_VALID
};

static constexpr std::array<uint8_t, 29> EXPECTED{
    0x04, 0x03, 0x02, 0x01, // sequence
    0xE8, 0x03, 0x00, 0x00, // time_boot_ms
    0xDE, 0x03, 0x00, 0x00, // sample_time_ms
    0xFE, 0xFF, 0xFF, 0xFF, // raw
    0x34, 0x12, 0x00, 0x00, // input_uv
    0x9C, 0xFF, 0xFF, 0xFF, // force_mn
    0x00, 0x00, 0x00, 0x00, // error
    0x0B                    // flags
};

static void check_equal(
    const LoadCell& actual,
    const LoadCell& expected
)
{
    CHECK(actual.sequence == expected.sequence);
    CHECK(actual.time_boot_ms == expected.time_boot_ms);
    CHECK(actual.sample_time_ms == expected.sample_time_ms);
    CHECK(actual.raw == expected.raw);
    CHECK(actual.input_uv == expected.input_uv);
    CHECK(actual.force_mn == expected.force_mn);
    CHECK(actual.error == expected.error);
    CHECK(actual.flags == expected.flags);
}

// ============================================================
// Message catalog tests
// ============================================================

static void test_catalog()
{
    static_assert(
        std::is_same_v<
            std::underlying_type_t<PacketType>,
            uint8_t
        >
    );

    CHECK(messaging::INTERFACE_VERSION == 1);

    CHECK(static_cast<uint8_t>(PacketType::UNKNOWN) == 0);
    CHECK(static_cast<uint8_t>(PacketType::HEARTBEAT) == 1);
    CHECK(static_cast<uint8_t>(PacketType::MESSAGE) == 2);
    CHECK(static_cast<uint8_t>(PacketType::STATUS) == 3);
    CHECK(static_cast<uint8_t>(PacketType::SENSORS) == 4);
    CHECK(static_cast<uint8_t>(PacketType::LOAD_CELL) == 5);
}

// ============================================================
// Load cell known-answer tests
// ============================================================

static void test_load_cell_serialize_known_answer()
{
    std::array<uint8_t, messaging::LOAD_CELL_PAYLOAD_SIZE> output{};

    CHECK(messaging::valid(SAMPLE));
    CHECK(messaging::LOAD_CELL_PAYLOAD_SIZE == EXPECTED.size());

    CHECK(serialize_payload(SAMPLE, output) == 29);
    CHECK(output == EXPECTED);
}

static void test_load_cell_deserialize_known_answer()
{
    LoadCell sample{};

    CHECK(deserialize_payload(EXPECTED, sample));

    check_equal(sample, SAMPLE);
}

// ============================================================
// Load cell round-trip tests
// ============================================================

static void test_load_cell_round_trip()
{
    std::array<uint8_t, 64> output{};
    output.fill(0xAA);

    const int length = serialize_payload(SAMPLE, output);

    CHECK(length == 29);

    LoadCell decoded{};

    CHECK(deserialize_payload(
        std::span<const uint8_t>(output).first(
            static_cast<size_t>(length)
        ),
        decoded
    ));

    check_equal(decoded, SAMPLE);

    // Unused output storage remains unchanged.
    for (size_t i = static_cast<size_t>(length);
         i < output.size(); ++i) {
        CHECK(output[i] == 0xAA);
    }
}

// ============================================================
// Load cell failure tests
// ============================================================

static void test_load_cell_serialize_failure()
{
    std::array<uint8_t, 29> output{};
    output.fill(0xAA);

    const auto original = output;

    CHECK(serialize_payload(
        SAMPLE,
        std::span<uint8_t>(output).first(28)
    ) == -ENOSPC);

    CHECK(output == original);

    LoadCell invalid = SAMPLE;
    invalid.flags = 0xFF;

    CHECK(serialize_payload(invalid, output) == -EINVAL);
    CHECK(output == original);
}

static void test_load_cell_deserialize_failure()
{
    LoadCell sample = SAMPLE;

    // Truncated input.
    CHECK(!deserialize_payload(
        std::span<const uint8_t>(EXPECTED).first(28),
        sample
    ));

    check_equal(sample, SAMPLE);

    // Unexpected trailing bytes.
    std::array<uint8_t, 30> oversized{};

    CHECK(!deserialize_payload(oversized, sample));

    check_equal(sample, SAMPLE);

    // Semantically invalid flags.
    auto invalid = EXPECTED;
    invalid.back() = 0xFF;

    CHECK(!deserialize_payload(invalid, sample));

    check_equal(sample, SAMPLE);
}

// ============================================================
// Test runner
// ============================================================

int main()
{
    // Message catalog tests
    run_test("catalog", test_catalog);

    // Load cell known-answer tests
    run_test("load_cell_serialize_known_answer", test_load_cell_serialize_known_answer);
    run_test("load_cell_deserialize_known_answer", test_load_cell_deserialize_known_answer);

    // Load cell round-trip tests
    run_test("load_cell_round_trip", test_load_cell_round_trip);

    // Load cell failure tests
    run_test("load_cell_serialize_failure", test_load_cell_serialize_failure);
    run_test("load_cell_deserialize_failure", test_load_cell_deserialize_failure);

    std::printf("\nAll 6 payload tests passed.\n");

    return 0;
}