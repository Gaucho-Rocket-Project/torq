#include "serialization.hpp"
#include "util.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <span>

using protocol::BinaryWriter;
using protocol::BinaryReader;
using testing::run_test;

namespace {

constexpr std::size_t HEADER_SIZE = 2;

struct BinaryRecord {
    uint16_t length{};
    std::span<const uint8_t> data{};
};

bool serialize_record(
    const BinaryRecord& record,
    std::span<uint8_t> output
)
{
    if (record.length != record.data.size()) {
        return false;
    }

    if (output.size() < HEADER_SIZE) {
        return false;
    }

    if (output.size() - HEADER_SIZE < record.data.size()) {
        return false;
    }

    BinaryWriter writer(output);

    if (!writer.write(record.length)) {
        return false;
    }

    std::copy(
        record.data.begin(),
        record.data.end(),
        output.begin() + HEADER_SIZE
    );

    return true;
}

bool deserialize_record(
    std::span<const uint8_t> input,
    BinaryRecord& output
)
{
    BinaryReader reader(input);
    BinaryRecord candidate{};

    if (!reader.read(candidate.length)) {
        return false;
    }

    if (reader.remaining() != candidate.length) {
        return false;
    }

    candidate.data = reader.unread();

    output = candidate;

    return true;
}

} // namespace

// ============================================================
// Known-answer tests
// ============================================================

static void test_serialize_known_answer()
{
    constexpr std::array<uint8_t, 3> data{
        0xAB, 0x00, 0xCD
    };

    const BinaryRecord record{3, data};

    std::array<uint8_t, 5> output{};

    constexpr std::array<uint8_t, 5> expected{
        0x03, 0x00, 0xAB, 0x00, 0xCD
    };

    CHECK(serialize_record(record, output));
    CHECK(output == expected);
}

static void test_deserialize_known_answer()
{
    constexpr std::array<uint8_t, 5> input{
        0x03, 0x00, 0xAB, 0x00, 0xCD
    };

    BinaryRecord record{};

    CHECK(deserialize_record(input, record));

    CHECK(record.length == 3);
    CHECK(record.data.size() == 3);

    CHECK(record.data[0] == 0xAB);
    CHECK(record.data[1] == 0x00);
    CHECK(record.data[2] == 0xCD);
}

// ============================================================
// Round-trip tests
// ============================================================

static void test_round_trip()
{
    constexpr std::array<uint8_t, 4> data{
        0x11, 0x22, 0x33, 0x44
    };

    const BinaryRecord original{4, data};

    std::array<uint8_t, 6> buffer{};

    CHECK(serialize_record(original, buffer));

    BinaryRecord decoded{};

    CHECK(deserialize_record(buffer, decoded));

    CHECK(decoded.length == original.length);

    CHECK(std::equal(
        decoded.data.begin(),
        decoded.data.end(),
        original.data.begin(),
        original.data.end()
    ));
}

static void test_empty_payload()
{
    const BinaryRecord original{};

    std::array<uint8_t, 2> buffer{};

    CHECK(serialize_record(original, buffer));

    CHECK(buffer[0] == 0);
    CHECK(buffer[1] == 0);

    BinaryRecord decoded{};

    CHECK(deserialize_record(buffer, decoded));

    CHECK(decoded.length == 0);
    CHECK(decoded.data.empty());
}

// ============================================================
// Capacity tests
// ============================================================

static void test_exact_capacity()
{
    constexpr std::array<uint8_t, 2> data{
        0x12, 0x34
    };

    const BinaryRecord record{2, data};

    std::array<uint8_t, 4> buffer{};

    CHECK(serialize_record(record, buffer));
}

static void test_insufficient_capacity()
{
    constexpr std::array<uint8_t, 2> data{
        0x12, 0x34
    };

    const BinaryRecord record{2, data};

    std::array<uint8_t, 3> buffer{
        0xAA, 0xAA, 0xAA
    };

    const auto original = buffer;

    CHECK(!serialize_record(record, buffer));

    CHECK(buffer == original);
}

// ============================================================
// Invalid input tests
// ============================================================

static void test_truncated_header()
{
    constexpr std::array<uint8_t, 1> input{
        0x03
    };

    BinaryRecord decoded{};

    CHECK(!deserialize_record(input, decoded));
}

static void test_truncated_payload()
{
    constexpr std::array<uint8_t, 4> input{
        0x03, 0x00, 0xAB, 0xCD
    };

    BinaryRecord decoded{};

    CHECK(!deserialize_record(input, decoded));
}

static void test_trailing_bytes()
{
    constexpr std::array<uint8_t, 4> input{
        0x01, 0x00, 0xAB, 0xCD
    };

    BinaryRecord decoded{};

    CHECK(!deserialize_record(input, decoded));
}

static void test_inconsistent_length()
{
    constexpr std::array<uint8_t, 2> data{
        0x11, 0x22
    };

    const BinaryRecord record{3, data};

    std::array<uint8_t, 8> buffer{};

    CHECK(!serialize_record(record, buffer));
}

// ============================================================
// Memory ownership tests
// ============================================================

static void test_failed_decode_unchanged()
{
    constexpr std::array<uint8_t, 2> original_data{
        0xAA, 0xBB
    };

    BinaryRecord decoded{2, original_data};

    constexpr std::array<uint8_t, 3> invalid{
        0x04, 0x00, 0x11
    };

    CHECK(!deserialize_record(invalid, decoded));

    CHECK(decoded.length == 2);
    CHECK(decoded.data.data() == original_data.data());
    CHECK(decoded.data.size() == 2);
}

static void test_nonowning_payload()
{
    std::array<uint8_t, 4> input{
        0x02, 0x00, 0x11, 0x22
    };

    BinaryRecord decoded{};

    CHECK(deserialize_record(input, decoded));

    CHECK(decoded.data.data() == input.data() + 2);

    input[2] = 0x33;

    CHECK(decoded.data[0] == 0x33);
}

static void test_buffer_guard()
{
    constexpr std::array<uint8_t, 2> data{
        0x11, 0x22
    };

    const BinaryRecord record{2, data};

    std::array<uint8_t, 6> storage{
        0xAA, 0, 0, 0, 0, 0xBB
    };

    CHECK(serialize_record(
        record,
        std::span<uint8_t>(storage).subspan(1, 4)
    ));

    CHECK(storage.front() == 0xAA);
    CHECK(storage.back() == 0xBB);
}

// ============================================================
// Additional serialization boundary tests
// ============================================================

static void test_oversized_output()
{
    constexpr std::array<uint8_t, 3> payload{
        0xAB, 0x00, 0xCD
    };

    const BinaryRecord record{3, payload};

    std::array<uint8_t, 8> output{};
    output.fill(0xAA);

    CHECK(serialize_record(record, output));

    CHECK(output[0] == 0x03);
    CHECK(output[1] == 0x00);
    CHECK(output[2] == 0xAB);
    CHECK(output[3] == 0x00);
    CHECK(output[4] == 0xCD);

    // Unused output storage must remain unchanged.
    CHECK(output[5] == 0xAA);
    CHECK(output[6] == 0xAA);
    CHECK(output[7] == 0xAA);
}

static void test_empty_output()
{
    const BinaryRecord record{};

    std::span<uint8_t> output{};

    CHECK(!serialize_record(record, output));
}

static void test_empty_input()
{
    std::span<const uint8_t> input{};

    BinaryRecord record{};

    CHECK(!deserialize_record(input, record));
}

static void test_invalid_record_unchanged_output()
{
    constexpr std::array<uint8_t, 2> payload{
        0x11, 0x22
    };

    const BinaryRecord record{3, payload};

    std::array<uint8_t, 8> output{};
    output.fill(0xAA);

    const auto original = output;

    CHECK(!serialize_record(record, output));
    CHECK(output == original);
}

static void test_binary_payload_values()
{
    std::array<uint8_t, 256> payload{};

    for (size_t i = 0; i < payload.size(); ++i) {
        payload[i] = static_cast<uint8_t>(i);
    }

    const BinaryRecord original{
        static_cast<uint16_t>(payload.size()),
        payload
    };

    std::array<uint8_t, 258> output{};

    CHECK(serialize_record(original, output));

    BinaryRecord decoded{};

    CHECK(deserialize_record(output, decoded));
    CHECK(decoded.length == 256);

    CHECK(std::equal(
        decoded.data.begin(),
        decoded.data.end(),
        payload.begin(),
        payload.end()
    ));
}

// ============================================================
// Test runner
// ============================================================

int main()
{
    // Known-answer tests
    run_test("serialize_known_answer", test_serialize_known_answer);
    run_test("deserialize_known_answer", test_deserialize_known_answer);

    // Round-trip tests
    run_test("round_trip", test_round_trip);
    run_test("empty_payload", test_empty_payload);

    // Capacity tests
    run_test("exact_capacity", test_exact_capacity);
    run_test("insufficient_capacity", test_insufficient_capacity);

    // Invalid input tests
    run_test("truncated_header", test_truncated_header);
    run_test("truncated_payload", test_truncated_payload);
    run_test("trailing_bytes", test_trailing_bytes);
    run_test("inconsistent_length", test_inconsistent_length);

    // Memory ownership tests
    run_test("failed_decode_unchanged", test_failed_decode_unchanged);
    run_test("nonowning_payload", test_nonowning_payload);
    run_test("buffer_guard", test_buffer_guard);

    // Additional serialization boundary tests
    run_test("oversized_output", test_oversized_output);
    run_test("empty_output", test_empty_output);
    run_test("empty_input", test_empty_input);
    run_test("invalid_record_unchanged_output", test_invalid_record_unchanged_output);
    run_test("binary_payload_values", test_binary_payload_values);

    std::printf("\nAll 18 record tests passed.\n");

    return 0;
}