#include "parser.hpp"
#include "util.hpp"

#include <array>
#include <cstdint>
#include <cstdio>
#include <span>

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
    CHECK(parser.size() == 3);
    CHECK(parser.frame().size() == 3);
    CHECK(parser.frame().back() == DELIMITER);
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

    CHECK(frame.size() == 4);
    CHECK(frame[0] == 0x11);
    CHECK(frame[1] == 0x22);
    CHECK(frame[2] == 0x33);
    CHECK(frame[3] == DELIMITER);
}

static void test_empty_frame()
{
    std::array<uint8_t, 8> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(DELIMITER) == StreamResult::EMPTY_FRAME);
    CHECK(parser.size() == 0);
    CHECK(!parser.complete());
    CHECK(parser.frame().empty());
}

static void test_delimiter_included()
{
    std::array<uint8_t, 8> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(0x12) == StreamResult::INCOMPLETE);
    CHECK(parser.push(DELIMITER) == StreamResult::COMPLETE);

    CHECK(parser.size() == 2);
    CHECK(parser.frame().size() == 2);
    CHECK(parser.frame()[0] == 0x12);
    CHECK(parser.frame()[1] == DELIMITER);
}

// ============================================================
// Capacity
// ============================================================

static void test_exact_capacity()
{
    std::array<uint8_t, 4> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(0x01) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x02) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x03) == StreamResult::INCOMPLETE);

    CHECK(parser.size() == parser.capacity() - 1);
    CHECK(parser.push(DELIMITER) == StreamResult::COMPLETE);

    CHECK(parser.size() == parser.capacity());
    CHECK(parser.frame().size() == storage.size());
    CHECK(parser.frame().back() == DELIMITER);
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

    CHECK(parser.size() == 0);
    CHECK(!parser.complete());
    CHECK(parser.frame().empty());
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

static void test_delimiter_capacity_exceeded()
{
    std::array<uint8_t, 2> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(0x11) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x22) == StreamResult::INCOMPLETE);

    CHECK(parser.push(DELIMITER) == StreamResult::BUFFER_OVERFLOW);

    CHECK(parser.size() == 0);
    CHECK(!parser.complete());
    CHECK(parser.frame().empty());

    // Verify recovery.
    CHECK(parser.push(0x33) == StreamResult::INCOMPLETE);
    CHECK(parser.push(DELIMITER) == StreamResult::COMPLETE);

    CHECK(parser.frame().size() == 2);
    CHECK(parser.frame()[0] == 0x33);
    CHECK(parser.frame()[1] == DELIMITER);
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
    CHECK(storage[1] == DELIMITER);

    CHECK(parser.frame().size() == 2);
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

    CHECK(parser_a.frame().size() == 2);
    CHECK(parser_b.frame().size() == 2);

    CHECK(parser_a.frame()[0] == 0x11);
    CHECK(parser_b.frame()[0] == 0x22);

    CHECK(parser_a.frame()[1] == DELIMITER);
    CHECK(parser_b.frame()[1] == DELIMITER);

    CHECK(parser_a.frame().data() == storage_a.data());
    CHECK(parser_b.frame().data() == storage_b.data());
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
// Consecutive frames
// ============================================================

static void test_consecutive_frames()
{
    std::array<uint8_t, 8> storage{};
    StreamParser parser(storage, DELIMITER);

    // First frame.
    CHECK(parser.push(0x11) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x22) == StreamResult::INCOMPLETE);
    CHECK(parser.push(DELIMITER) == StreamResult::COMPLETE);

    CHECK(parser.frame().size() == 3);
    CHECK(parser.frame()[0] == 0x11);
    CHECK(parser.frame()[1] == 0x22);
    CHECK(parser.frame()[2] == DELIMITER);

    // Second frame, without an explicit reset.
    CHECK(parser.push(0x33) == StreamResult::INCOMPLETE);

    CHECK(!parser.complete());
    CHECK(parser.frame().empty());
    CHECK(parser.size() == 1);

    CHECK(parser.push(DELIMITER) == StreamResult::COMPLETE);

    CHECK(parser.frame().size() == 2);
    CHECK(parser.frame()[0] == 0x33);
    CHECK(parser.frame()[1] == DELIMITER);
}

static void test_consecutive_delimiters()
{
    std::array<uint8_t, 8> storage{};
    StreamParser parser(storage, DELIMITER);

    for (unsigned i = 0; i < 5; ++i) {
        CHECK(parser.push(DELIMITER) == StreamResult::EMPTY_FRAME);
        CHECK(parser.size() == 0);
        CHECK(!parser.complete());
        CHECK(parser.frame().empty());
    }

    CHECK(parser.push(0x42) == StreamResult::INCOMPLETE);
    CHECK(parser.push(DELIMITER) == StreamResult::COMPLETE);

    CHECK(parser.frame().size() == 2);
    CHECK(parser.frame()[0] == 0x42);
    CHECK(parser.frame()[1] == DELIMITER);

    CHECK(parser.push(DELIMITER) == StreamResult::EMPTY_FRAME);
    CHECK(parser.size() == 0);
    CHECK(!parser.complete());
    CHECK(parser.frame().empty());
}

// ============================================================
// Overflow recovery
// ============================================================

static void test_overflow_recovery()
{
    std::array<uint8_t, 3> storage{};
    StreamParser parser(storage, DELIMITER);

    for (unsigned i = 0; i < 10; ++i) {
        CHECK(parser.push(0x11) == StreamResult::INCOMPLETE);
    }

    CHECK(parser.push(DELIMITER) == StreamResult::BUFFER_OVERFLOW);

    CHECK(parser.size() == 0);
    CHECK(!parser.complete());
    CHECK(parser.frame().empty());

    // Process a new, valid synthetic record.
    CHECK(parser.push(0x22) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x33) == StreamResult::INCOMPLETE);
    CHECK(parser.push(DELIMITER) == StreamResult::COMPLETE);

    CHECK(parser.frame().size() == 3);
    CHECK(parser.frame()[0] == 0x22);
    CHECK(parser.frame()[1] == 0x33);
    CHECK(parser.frame()[2] == DELIMITER);
}

static void test_reset_during_overflow()
{
    std::array<uint8_t, 2> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(0x11) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x22) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x33) == StreamResult::INCOMPLETE);

    CHECK(!parser.complete());

    parser.reset();

    CHECK(parser.size() == 0);
    CHECK(parser.frame().empty());
    CHECK(!parser.complete());

    CHECK(parser.push(DELIMITER) == StreamResult::EMPTY_FRAME);

    CHECK(parser.push(0x44) == StreamResult::INCOMPLETE);
    CHECK(parser.push(DELIMITER) == StreamResult::COMPLETE);

    CHECK(parser.frame().size() == 2);
    CHECK(parser.frame()[0] == 0x44);
    CHECK(parser.frame()[1] == DELIMITER);
}

// ============================================================
// Zero-capacity storage
// ============================================================

static void test_zero_capacity_push()
{
    std::span<uint8_t> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(DELIMITER) == StreamResult::EMPTY_FRAME);

    CHECK(parser.push(0x11) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x22) == StreamResult::INCOMPLETE);

    CHECK(parser.size() == 0);
    CHECK(parser.capacity() == 0);
    CHECK(!parser.complete());
    CHECK(parser.frame().empty());

    CHECK(parser.push(DELIMITER) == StreamResult::BUFFER_OVERFLOW);

    CHECK(parser.push(DELIMITER) == StreamResult::EMPTY_FRAME);
    CHECK(parser.size() == 0);
    CHECK(!parser.complete());
}

// ============================================================
// Delimiter configuration
// ============================================================

static void test_configurable_delimiter()
{
    std::array<uint8_t, 8> storage{};

    constexpr uint8_t alternate_delimiter = 0xFF;

    StreamParser parser(storage, alternate_delimiter);

    // The default test delimiter must be treated as ordinary data.
    CHECK(parser.push(DELIMITER) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x42) == StreamResult::INCOMPLETE);

    CHECK(parser.size() == 2);
    CHECK(!parser.complete());

    CHECK(
        parser.push(alternate_delimiter) ==
        StreamResult::COMPLETE
    );

    CHECK(parser.frame().size() == 3);
    CHECK(parser.frame()[0] == DELIMITER);
    CHECK(parser.frame()[1] == 0x42);
    CHECK(parser.frame()[2] == alternate_delimiter);
}

// ============================================================
// Frame view lifetime
// ============================================================

static void test_frame_view_invalidation()
{
    std::array<uint8_t, 8> storage{};
    StreamParser parser(storage, DELIMITER);

    CHECK(parser.push(0x11) == StreamResult::INCOMPLETE);
    CHECK(parser.push(0x22) == StreamResult::INCOMPLETE);
    CHECK(parser.push(DELIMITER) == StreamResult::COMPLETE);

    {
        const auto frame = parser.frame();

        CHECK(frame.size() == 3);
        CHECK(frame.data() == storage.data());
        CHECK(frame[0] == 0x11);
        CHECK(frame[1] == 0x22);
        CHECK(frame[2] == DELIMITER);
    }

    // Beginning another frame invalidates the previous
    // completed-frame state.
    CHECK(parser.push(0x33) == StreamResult::INCOMPLETE);

    CHECK(!parser.complete());
    CHECK(parser.frame().empty());
    CHECK(parser.size() == 1);

    CHECK(parser.push(DELIMITER) == StreamResult::COMPLETE);

    CHECK(parser.frame().size() == 2);
    CHECK(parser.frame()[0] == 0x33);
    CHECK(parser.frame()[1] == DELIMITER);
    CHECK(parser.frame().data() == storage.data());

    parser.reset();

    CHECK(parser.frame().empty());
    CHECK(!parser.complete());
}

// ============================================================
// Test runner
// ============================================================

int main()
{
    // Initialization
    run_test("initial_state", test_initial_state);
    run_test("zero_capacity", test_zero_capacity);

    // Frame processing
    run_test("single_frame", test_single_frame);
    run_test("partial_frame", test_partial_frame);
    run_test("frame_contents", test_frame_contents);
    run_test("empty_frame", test_empty_frame);
    run_test("delimiter_included", test_delimiter_included);

    // Capacity
    run_test("exact_capacity", test_exact_capacity);
    run_test("capacity_exceeded", test_capacity_exceeded);
    run_test("capacity_guard", test_capacity_guard);
    run_test("delimiter_capacity_exceeded", test_delimiter_capacity_exceeded);

    // Memory ownership
    run_test("caller_owned_storage", test_caller_owned_storage);
    run_test("independent_instances", test_independent_instances);

    // Reset
    run_test("reset", test_reset);
    run_test("reset_partial_frame", test_reset_partial_frame);
    run_test("repeated_reset", test_repeated_reset);

    // Consecutive frames
    run_test("consecutive_frames", test_consecutive_frames);
    run_test("consecutive_delimiters", test_consecutive_delimiters);

    // Overflow recovery
    run_test("overflow_recovery", test_overflow_recovery);
    run_test("reset_during_overflow", test_reset_during_overflow);

    // Zero-capacity storage
    run_test("zero_capacity_push", test_zero_capacity_push);

    // Delimiter configuration
    run_test("configurable_delimiter", test_configurable_delimiter);

    // Frame view lifetime
    run_test("frame_view_invalidation", test_frame_view_invalidation);

    std::printf("\nAll 23 stream parser tests passed.\n");

    return 0;
}