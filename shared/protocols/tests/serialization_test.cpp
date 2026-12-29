#include "serialization.hpp"
#include "util.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <array>

using protocol::BinaryWriter;
using protocol::BinaryReader;
using testing::run_test;

// ============================================================
// Test helpers
// ============================================================

template<typename T, size_t N>
static void check_encoding(
    T value,
    const std::array<uint8_t, N>& expected)
{
    static_assert(sizeof(T) == N);

    uint8_t buffer[sizeof(T)]{};

    BinaryWriter writer(buffer);

    CHECK(writer.write(value));
    CHECK(writer.good());
    CHECK(writer.size() == sizeof(T));
    CHECK(writer.remaining() == 0);

    CHECK(
        std::memcmp(buffer, expected.data(), N) == 0
    );
}

template<typename T>
static void check_round_trip(T input)
{
    uint8_t buffer[sizeof(T)]{};

    BinaryWriter writer(buffer);

    CHECK(writer.write(input));
    CHECK(writer.good());

    BinaryReader reader(writer.written());

    T output{};

    CHECK(reader.read(output));
    CHECK(reader.good());
    CHECK(output == input);
    CHECK(reader.position() == sizeof(T));
    CHECK(reader.remaining() == 0);
}

template<typename T>
static void check_integer_limits()
{
    check_round_trip<T>(0);
    check_round_trip<T>(1);
    check_round_trip<T>(std::numeric_limits<T>::min());
    check_round_trip<T>(std::numeric_limits<T>::max());
}

// ============================================================
// Writer state tests
// ============================================================

static void test_writer_initial_state()
{
    uint8_t buffer[16]{};

    BinaryWriter writer(buffer);

    CHECK(writer.good());
    CHECK(writer.size() == 0);
    CHECK(writer.capacity() == sizeof(buffer));
    CHECK(writer.remaining() == sizeof(buffer));
}

static void test_writer_empty_buffer()
{
    BinaryWriter writer(std::span<uint8_t>{});

    CHECK(writer.good());
    CHECK(writer.size() == 0);
    CHECK(writer.remaining() == 0);
}

// ============================================================
// Reader state tests
// ============================================================

static void test_reader_initial_state()
{
    const uint8_t buffer[16]{};

    BinaryReader reader(buffer);

    CHECK(reader.good());
    CHECK(reader.position() == 0);
    CHECK(reader.remaining() == sizeof(buffer));
}

static void test_reader_empty_buffer()
{
    BinaryReader reader(std::span<uint8_t>{});

    CHECK(reader.good());
    CHECK(reader.position() == 0);
    CHECK(reader.remaining() == 0);
}

// ============================================================
// Known-answer encoding tests
// ============================================================

static void test_uint8()
{
    check_encoding<uint8_t>(
        0xAB,
        std::array<uint8_t, 1>{0xAB}
    );
}

static void test_uint16()
{
    check_encoding<uint16_t>(
        0x1234,
        std::array<uint8_t, 2>{
            0x34, 0x12
        }
    );
}

static void test_uint32()
{
    check_encoding<uint32_t>(
        0x12345678,
        std::array<uint8_t, 4>{
            0x78, 0x56, 0x34, 0x12
        }
    );
}

static void test_uint64()
{
    check_encoding<uint64_t>(
        0x0123456789ABCDEFULL,
        std::array<uint8_t, 8>{
            0xEF, 0xCD, 0xAB, 0x89,
            0x67, 0x45, 0x23, 0x01
        }
    );
}

static void test_signed_encoding()
{
    check_encoding<int8_t>(
        -1,
        std::array<uint8_t, 1>{0xFF}
    );

    check_encoding<int16_t>(
        -2,
        std::array<uint8_t, 2>{0xFE, 0xFF}
    );

    check_encoding<int32_t>(
        -1,
        std::array<uint8_t, 4>{
            0xFF, 0xFF, 0xFF, 0xFF
        }
    );

    check_encoding<int64_t>(
        -2,
        std::array<uint8_t, 8>{
            0xFE, 0xFF, 0xFF, 0xFF,
            0xFF, 0xFF, 0xFF, 0xFF
        }
    );
}

// ============================================================
// Known-answer decoding tests
// ============================================================

static void test_unsigned_decoding()
{
    const uint8_t buffer[] = {
        0x78, 0x56, 0x34, 0x12
    };

    BinaryReader reader(buffer);

    uint32_t value{};

    CHECK(reader.read(value));
    CHECK(value == 0x12345678);
    CHECK(reader.remaining() == 0);
}

static void test_signed_decoding()
{
    const uint8_t buffer[] = {
        0xFE, 0xFF
    };

    BinaryReader reader(buffer);

    int16_t value{};

    CHECK(reader.read(value));
    CHECK(value == -2);
    CHECK(reader.remaining() == 0);
}

// ============================================================
// Round-trip tests
// ============================================================

static void test_unsigned_round_trip()
{
    check_round_trip<uint8_t>(0xAB);
    check_round_trip<uint16_t>(0x1234);
    check_round_trip<uint32_t>(0x12345678);
    check_round_trip<uint64_t>(0x0123456789ABCDEFULL);
}

static void test_signed_round_trip()
{
    check_round_trip<int8_t>(-42);
    check_round_trip<int16_t>(-1234);
    check_round_trip<int32_t>(-12345678);
    check_round_trip<int64_t>(-123456789012345LL);
}

static void test_unsigned_limits()
{
    check_integer_limits<uint8_t>();
    check_integer_limits<uint16_t>();
    check_integer_limits<uint32_t>();
    check_integer_limits<uint64_t>();
}

static void test_signed_limits()
{
    check_integer_limits<int8_t>();
    check_integer_limits<int16_t>();
    check_integer_limits<int32_t>();
    check_integer_limits<int64_t>();
}

static void test_all_uint8_values()
{
    for (unsigned i = 0; i <= 255; ++i) {
        check_round_trip<uint8_t>(
            static_cast<uint8_t>(i)
        );
    }
}

static void test_all_int8_values()
{
    for (int i = -128; i <= 127; ++i) {
        check_round_trip<int8_t>(
            static_cast<int8_t>(i)
        );
    }
}

// ============================================================
// Buffer boundary tests
// ============================================================

static void test_writer_overflow()
{
    uint8_t buffer[2]{0xAA, 0xBB};

    BinaryWriter writer(buffer);

    CHECK(!writer.write<uint32_t>(0x12345678));

    CHECK(!writer.good());
    CHECK(writer.size() == 0);
    CHECK(writer.remaining() == sizeof(buffer));

    // Failed operation must not modify the buffer.
    CHECK(buffer[0] == 0xAA);
    CHECK(buffer[1] == 0xBB);
}

static void test_reader_underflow()
{
    const uint8_t buffer[] = {
        0x12, 0x34
    };

    BinaryReader reader(buffer);

    uint32_t value = 0xDEADBEEF;

    CHECK(!reader.read(value));

    CHECK(!reader.good());
    CHECK(reader.position() == 0);
    CHECK(reader.remaining() == sizeof(buffer));

    // Failed operation must not modify the output.
    CHECK(value == 0xDEADBEEF);
}

static void test_exact_write_capacity()
{
    uint8_t buffer[4]{};

    BinaryWriter writer(buffer);

    CHECK(writer.write<uint32_t>(0x12345678));
    CHECK(writer.good());
    CHECK(writer.size() == 4);
    CHECK(writer.remaining() == 0);
}

static void test_exact_read_capacity()
{
    const uint8_t buffer[] = {
        0x78, 0x56, 0x34, 0x12
    };

    BinaryReader reader(buffer);

    uint32_t value{};

    CHECK(reader.read(value));
    CHECK(value == 0x12345678);
    CHECK(reader.good());
    CHECK(reader.position() == 4);
    CHECK(reader.remaining() == 0);
}

static void test_write_empty_buffer()
{
    BinaryWriter writer(std::span<uint8_t>{});

    CHECK(!writer.write<uint8_t>(0xAB));
    CHECK(!writer.good());
    CHECK(writer.size() == 0);
}

static void test_read_empty_buffer()
{
    BinaryReader reader(std::span<uint8_t>{});

    uint8_t value = 0xAB;

    CHECK(!reader.read(value));
    CHECK(!reader.good());
    CHECK(reader.position() == 0);
    CHECK(value == 0xAB);
}

// ============================================================
// Persistent error-state tests
// ============================================================

static void test_writer_persistent_error()
{
    uint8_t buffer[2]{};

    BinaryWriter writer(buffer);

    CHECK(!writer.write<uint32_t>(0x12345678));
    CHECK(!writer.good());

    // This would normally fit, but the writer has failed.
    CHECK(!writer.write<uint8_t>(0xAB));

    CHECK(writer.size() == 0);
    CHECK(buffer[0] == 0x00);
    CHECK(buffer[1] == 0x00);
}

static void test_reader_persistent_error()
{
    const uint8_t buffer[] = {
        0xAB, 0xCD
    };

    BinaryReader reader(buffer);

    uint32_t large_value{};
    uint8_t small_value{};

    CHECK(!reader.read(large_value));
    CHECK(!reader.good());

    // This would normally fit, but the reader has failed.
    CHECK(!reader.read(small_value));

    CHECK(reader.position() == 0);
    CHECK(small_value == 0);
}

// ============================================================
// Sequential operation tests
// ============================================================

static void test_multiple_values()
{
    uint8_t buffer[7]{};

    BinaryWriter writer(buffer);

    CHECK(writer.write<uint8_t>(0xAB));
    CHECK(writer.write<uint16_t>(0x1234));
    CHECK(writer.write<int32_t>(-1));

    CHECK(writer.good());
    CHECK(writer.size() == 7);
    CHECK(writer.remaining() == 0);

    const uint8_t expected[] = {
        0xAB,
        0x34, 0x12,
        0xFF, 0xFF, 0xFF, 0xFF
    };

    CHECK(
        std::memcmp(buffer, expected, sizeof(expected)) == 0
    );

    BinaryReader reader(buffer);

    uint8_t a{};
    uint16_t b{};
    int32_t c{};

    CHECK(reader.read(a));
    CHECK(reader.read(b));
    CHECK(reader.read(c));

    CHECK(a == 0xAB);
    CHECK(b == 0x1234);
    CHECK(c == -1);

    CHECK(reader.good());
    CHECK(reader.remaining() == 0);
}

// ============================================================
// Span tests
// ============================================================

static void test_writer_written()
{
    uint8_t buffer[16]{};

    BinaryWriter writer(buffer);

    CHECK(writer.write<uint32_t>(0x12345678));

    const auto written = writer.written();

    CHECK(written.data() == buffer);
    CHECK(written.size() == 4);

    CHECK(written[0] == 0x78);
    CHECK(written[1] == 0x56);
    CHECK(written[2] == 0x34);
    CHECK(written[3] == 0x12);
}

static void test_writer_written_empty()
{
    uint8_t buffer[16]{};

    BinaryWriter writer(buffer);

    CHECK(writer.written().empty());
    CHECK(writer.written().size() == 0);
}

static void test_writer_written_after_failure()
{
    uint8_t buffer[4]{};

    BinaryWriter writer(buffer);

    CHECK(writer.write<uint16_t>(0x1234));
    CHECK(!writer.write<uint32_t>(0x12345678));

    const auto written = writer.written();

    CHECK(!writer.good());
    CHECK(written.size() == 2);
    CHECK(written[0] == 0x34);
    CHECK(written[1] == 0x12);
}

static void test_reader_unread()
{
    const uint8_t buffer[] = {
        0xAB, 0xCD, 0xEF
    };

    BinaryReader reader(buffer);

    uint8_t value{};

    CHECK(reader.read(value));
    CHECK(value == 0xAB);

    const auto unread = reader.unread();

    CHECK(unread.size() == 2);
    CHECK(unread.data() == buffer + 1);
    CHECK(unread[0] == 0xCD);
    CHECK(unread[1] == 0xEF);
}

static void test_reader_unread_empty()
{
    const uint8_t buffer[] = {
        0x34, 0x12
    };

    BinaryReader reader(buffer);

    uint16_t value{};

    CHECK(reader.read(value));
    CHECK(value == 0x1234);
    CHECK(reader.unread().empty());
    CHECK(reader.good());
}

static void test_reader_unread_after_failure()
{
    const uint8_t buffer[] = {
        0xAB, 0xCD
    };

    BinaryReader reader(buffer);

    uint32_t value{};

    CHECK(!reader.read(value));

    const auto unread = reader.unread();

    CHECK(!reader.good());
    CHECK(unread.size() == 2);
    CHECK(unread.data() == buffer);
    CHECK(unread[0] == 0xAB);
    CHECK(unread[1] == 0xCD);
}

static void test_writer_subspan()
{
    uint8_t buffer[8]{};

    auto bytes = std::span<uint8_t>(buffer);

    BinaryWriter writer(bytes.subspan(2, 4));

    CHECK(writer.write<uint32_t>(0x12345678));
    CHECK(writer.capacity() == 4);
    CHECK(writer.remaining() == 0);

    CHECK(buffer[0] == 0x00);
    CHECK(buffer[1] == 0x00);
    CHECK(buffer[2] == 0x78);
    CHECK(buffer[3] == 0x56);
    CHECK(buffer[4] == 0x34);
    CHECK(buffer[5] == 0x12);
    CHECK(buffer[6] == 0x00);
    CHECK(buffer[7] == 0x00);
}

static void test_reader_subspan()
{
    const uint8_t buffer[] = {
        0xAA, 0xBB,
        0x78, 0x56, 0x34, 0x12,
        0xCC, 0xDD
    };

    auto bytes = std::span<const uint8_t>(buffer);

    BinaryReader reader(bytes.subspan(2, 4));

    uint32_t value{};

    CHECK(reader.read(value));
    CHECK(value == 0x12345678);
    CHECK(reader.position() == 4);
    CHECK(reader.remaining() == 0);
    CHECK(reader.good());
}

// ============================================================
// Test runner
// ============================================================

int main()
{
    // Writer state
    run_test("writer_initial_state", test_writer_initial_state);
    run_test("writer_empty_buffer", test_writer_empty_buffer);

    // Reader state
    run_test("reader_initial_state", test_reader_initial_state);
    run_test("reader_empty_buffer", test_reader_empty_buffer);

    // Known-answer encoding
    run_test("uint8", test_uint8);
    run_test("uint16", test_uint16);
    run_test("uint32", test_uint32);
    run_test("uint64", test_uint64);
    run_test("signed_encoding", test_signed_encoding);

    // Known-answer decoding
    run_test("unsigned_decoding", test_unsigned_decoding);
    run_test("signed_decoding", test_signed_decoding);

    // Round trips
    run_test("unsigned_round_trip", test_unsigned_round_trip);
    run_test("signed_round_trip", test_signed_round_trip);
    run_test("unsigned_limits", test_unsigned_limits);
    run_test("signed_limits", test_signed_limits);
    run_test("all_uint8_values", test_all_uint8_values);
    run_test("all_int8_values", test_all_int8_values);

    // Buffer boundaries
    run_test("writer_overflow", test_writer_overflow);
    run_test("reader_underflow", test_reader_underflow);
    run_test("exact_write_capacity", test_exact_write_capacity);
    run_test("exact_read_capacity", test_exact_read_capacity);
    run_test("write_empty_buffer", test_write_empty_buffer);
    run_test("read_empty_buffer", test_read_empty_buffer);

    // Persistent errors
    run_test("writer_persistent_error", test_writer_persistent_error);
    run_test("reader_persistent_error", test_reader_persistent_error);

    // Sequential operations
    run_test("multiple_values", test_multiple_values);

    // Span operations
    run_test("writer_written", test_writer_written);
    run_test("writer_written_empty", test_writer_written_empty);
    run_test("writer_written_after_failure", test_writer_written_after_failure);

    run_test("reader_unread", test_reader_unread);
    run_test("reader_unread_empty", test_reader_unread_empty);
    run_test("reader_unread_after_failure", test_reader_unread_after_failure);

    run_test("writer_subspan", test_writer_subspan);
    run_test("reader_subspan", test_reader_subspan);

    std::printf("\nAll 34 serialization tests passed.\n");

    return 0;
}