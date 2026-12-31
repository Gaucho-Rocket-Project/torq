#include "parser.hpp"
#include "util.hpp"

#include <array>
#include <cstdint>
#include <cstdio>

using protocol::StreamParser;
using protocol::StreamResult;
using testing::run_test;

static constexpr uint8_t DELIMITER = 0x7E;

// ============================================================
// Initialization
// ============================================================

static void test_initial_state()
{
    std::array<uint8_t, 16> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.size() == 0);
    CHECK(parser.capacity() == storage.size());
    CHECK(!parser.complete());
    CHECK(parser.frame().empty());
}

static void test_zero_capacity()
{
    std::span<uint8_t> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.capacity() == 0);
    CHECK(parser.size() == 0);
    CHECK(!parser.complete());
    CHECK(parser.frame().empty());
}

// ============================================================
// Frame processing
// ============================================================

static void test_single_frame()
{
    std::array<uint8_t, 8> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(0x41) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x42) == StreamResult::INCOMPLETE);
    CHECK(parser.push(DELIMITER) == StreamResult::COMPLETE);

    CHECK(parser.complete());
    CHECK(parser.frame().size() == 2);
}

static void test_partial_frame()
{
    std::array<uint8_t, 8> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(0x41) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x42) == StreamResult::INCOMPLETE);

    CHECK(parser.size() == 2);
    CHECK(!parser.complete());
    CHECK(parser.frame().empty());
}

static void test_frame_contents()
{
    std::array<uint8_t, 8> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(0x11) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x22) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x33) == StreamResult::INCOMPLETE);
    CHECK(parser.push(DELIMITER) == StreamResult::COMPLETE);

    const auto frame = parser.frame();

    CHECK(frame.size() == 3);
    CHECK(frame[0] == 0x11);
    CHECK(frame[1] == 0x22);
    CHECK(frame[2] == 0x33);
}

static void test_empty_frame()
{
    std::array<uint8_t, 8> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(DELIMITER) == StreamResult::EMPTY);
    CHECK(parser.size() == 0);
    CHECK(!parser.complete());
    CHECK(parser.frame().empty());
}

static void test_delimiter_excluded()
{
    std::array<uint8_t, 8> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(0x12) == StreamResult::INCOMPLETE);
    CHECK(parser.push(DELIMITER) == StreamResult::COMPLETE);

    CHECK(parser.frame().size() == 1);
    CHECK(parser.frame()[0] == 0x12);
}

// ============================================================
// Capacity
// ============================================================

static void test_exact_capacity()
{
    std::array<uint8_t, 3> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(0x01) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x02) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x03) == StreamResult::INCOMPLETE);

    CHECK(parser.size() == parser.capacity());
    CHECK(parser.push(DELIMITER) == StreamResult::COMPLETE);

    CHECK(parser.frame().size() == storage.size());
}

static void test_capacity_exceeded()
{
    std::array<uint8_t, 2> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(0x01) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x02) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x03) == StreamResult::INCOMPLETE);

    CHECK(!parser.complete());
    CHECK(parser.frame().empty());

    CHECK(parser.push(DELIMITER) == StreamResult::BUFFER_OVERFLOW);
    CHECK(!parser.complete());
}

static void test_capacity_guard()
{
    std::array<uint8_t, 5> storage{
        0xAA, 0, 0, 0, 0xBB
    };

    StreamParser parser(
        std::span<uint8_t>(storage).subspan(1, 3),
        DELIMITER
    );

    for (unsigned i = 0; i < 10; ++i) {
        CHECK(parser.push(0x11) == StreamResult::INCOMPLETE);
    }

    CHECK(parser.push(DELIMITER) == StreamResult::BUFFER_OVERFLOW);

    CHECK(storage.front() == 0xAA);
    CHECK(storage.back() == 0xBB);
}

// ============================================================
// Memory ownership
// ============================================================

static void test_caller_owned_storage()
{
    std::array<uint8_t, 8> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(0xAB) == StreamResult::INCOMPLETE);
    CHECK(parser.push(DELIMITER) == StreamResult::COMPLETE);

    CHECK(storage[0] == 0xAB);
    CHECK(parser.frame().data() == storage.data());
}

static void test_independent_instances()
{
    std::array<uint8_t, 8> storage_a{};
    std::array<uint8_t, 8> storage_b{};

    StreamParser parser_a(storage_a, DELIMITER);
    StreamParser parser_b(storage_b, DELIMITER);

    CHECK(parser_a.push(0x11) == StreamResult::INCOMPLETE);
    CHECK(parser_b.push(0x22) == StreamResult::INCOMPLETE);

    CHECK(parser_a.push(DELIMITER) == StreamResult::COMPLETE);
    CHECK(parser_b.push(DELIMITER) == StreamResult::COMPLETE);

    CHECK(parser_a.frame()[0] == 0x11);
    CHECK(parser_b.frame()[0] == 0x22);
}

// ============================================================
// Reset
// ============================================================

static void test_reset()
{
    std::array<uint8_t, 8> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(0x01) == StreamResult::INCOMPLETE);
    CHECK(parser.push(DELIMITER) == StreamResult::COMPLETE);

    parser.reset();

    CHECK(parser.size() == 0);
    CHECK(!parser.complete());
    CHECK(parser.frame().empty());
    CHECK(parser.capacity() == storage.size());
}

static void test_reset_partial_frame()
{
    std::array<uint8_t, 8> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(0x01) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x02) == StreamResult::INCOMPLETE);

    parser.reset();

    CHECK(parser.size() == 0);
    CHECK(parser.frame().empty());
    CHECK(!parser.complete());
}

static void test_repeated_reset()
{
    std::array<uint8_t, 8> storage{};
    StreamParser parser(storage, DELIMITER);

    parser.reset();
    parser.reset();
    parser.reset();

    CHECK(parser.size() == 0);
    CHECK(!parser.complete());
    CHECK(parser.frame().empty());
}

// ============================================================
// Test runner
// ============================================================

int main()
{
    run_test("initial_state", test_initial_state);
    run_test("zero_capacity", test_zero_capacity);

    run_test("single_frame", test_single_frame);
    run_test("partial_frame", test_partial_frame);
    run_test("frame_contents", test_frame_contents);
    run_test("empty_frame", test_empty_frame);
    run_test("delimiter_excluded", test_delimiter_excluded);

    run_test("exact_capacity", test_exact_capacity);
    run_test("capacity_exceeded", test_capacity_exceeded);
    run_test("capacity_guard", test_capacity_guard);

    run_test("caller_owned_storage", test_caller_owned_storage);
    run_test("independent_instances", test_independent_instances);

    run_test("reset", test_reset);
    run_test("reset_partial_frame", test_reset_partial_frame);
    run_test("repeated_reset", test_repeated_reset);

    std::printf("\nAll 15 stream parser tests passed.\n");

    return 0;
}