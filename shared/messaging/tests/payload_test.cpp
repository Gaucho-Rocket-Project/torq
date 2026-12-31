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
#include <algorithm>
#include <limits>

using messaging::LoadCell;
using messaging::Sensors;
using messaging::PacketType;
using messaging::serialize_payload;
using messaging::deserialize_payload;
using testing::run_test;

using messaging::Message;
using messaging::MessageType;
using messaging::Result;
using messaging::Command;

using messaging::Status;
using messaging::DaqState;

using messaging::Heartbeat;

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
// Sensors test data
// ============================================================

static constexpr Sensors SENSOR_SAMPLE{
    .sequence = 0x01020304,
    .time_boot_ms = 1000,
    .temperature_time_ms = 990,
    .pressure_time_ms = 980,
    .acceleration_time_ms = 970,

    .temperature_mc = {1, -2, 3, -4},
    .cold_junction_mc = {5, 6, 7, 8},
    .pressure_ua = {9, 10, 11, 12},
    .acceleration_mg = {-13, 14, -15},

    .pressure_raw = {
        0x1234, 0x5678, 0x9ABC, 0xDEF0
    },

    .acceleration_raw = {
        -1, 0x1234, -32768
    },

    .tc_fault = {0, 1, 2, 3},

    .tc_enabled_mask = 0x0F,
    .tc_valid_mask = 0x05,
    .cj_valid_mask = 0x0A,
    .fault_valid_mask = 0x03,
    .pressure_valid_mask = 0x0F,
    .acceleration_flags = 0x03,
    .logging = 1
};

static constexpr std::array<uint8_t, 105> SENSOR_EXPECTED{
    // Sequence and timestamps.
    0x04, 0x03, 0x02, 0x01,
    0xE8, 0x03, 0x00, 0x00,
    0xDE, 0x03, 0x00, 0x00,
    0xD4, 0x03, 0x00, 0x00,
    0xCA, 0x03, 0x00, 0x00,

    // temperature_mc
    0x01, 0x00, 0x00, 0x00,
    0xFE, 0xFF, 0xFF, 0xFF,
    0x03, 0x00, 0x00, 0x00,
    0xFC, 0xFF, 0xFF, 0xFF,

    // cold_junction_mc
    0x05, 0x00, 0x00, 0x00,
    0x06, 0x00, 0x00, 0x00,
    0x07, 0x00, 0x00, 0x00,
    0x08, 0x00, 0x00, 0x00,

    // pressure_ua
    0x09, 0x00, 0x00, 0x00,
    0x0A, 0x00, 0x00, 0x00,
    0x0B, 0x00, 0x00, 0x00,
    0x0C, 0x00, 0x00, 0x00,

    // acceleration_mg
    0xF3, 0xFF, 0xFF, 0xFF,
    0x0E, 0x00, 0x00, 0x00,
    0xF1, 0xFF, 0xFF, 0xFF,

    // pressure_raw
    0x34, 0x12,
    0x78, 0x56,
    0xBC, 0x9A,
    0xF0, 0xDE,

    // acceleration_raw
    0xFF, 0xFF,
    0x34, 0x12,
    0x00, 0x80,

    // tc_fault
    0x00, 0x01, 0x02, 0x03,

    // Validity masks and logging.
    0x0F,
    0x05,
    0x0A,
    0x03,
    0x0F,
    0x03,
    0x01
};

static void check_equal(
    const Sensors& actual,
    const Sensors& expected
)
{
    CHECK(actual.sequence == expected.sequence);
    CHECK(actual.time_boot_ms == expected.time_boot_ms);

    CHECK(actual.temperature_time_ms ==
          expected.temperature_time_ms);

    CHECK(actual.pressure_time_ms ==
          expected.pressure_time_ms);

    CHECK(actual.acceleration_time_ms ==
          expected.acceleration_time_ms);

    for (size_t i = 0; i < 4; ++i) {
        CHECK(actual.temperature_mc[i] ==
              expected.temperature_mc[i]);

        CHECK(actual.cold_junction_mc[i] ==
              expected.cold_junction_mc[i]);

        CHECK(actual.pressure_ua[i] ==
              expected.pressure_ua[i]);

        CHECK(actual.pressure_raw[i] ==
              expected.pressure_raw[i]);

        CHECK(actual.tc_fault[i] ==
              expected.tc_fault[i]);
    }

    for (size_t i = 0; i < 3; ++i) {
        CHECK(actual.acceleration_mg[i] ==
              expected.acceleration_mg[i]);

        CHECK(actual.acceleration_raw[i] ==
              expected.acceleration_raw[i]);
    }

    CHECK(actual.tc_enabled_mask == expected.tc_enabled_mask);
    CHECK(actual.tc_valid_mask == expected.tc_valid_mask);
    CHECK(actual.cj_valid_mask == expected.cj_valid_mask);
    CHECK(actual.fault_valid_mask == expected.fault_valid_mask);

    CHECK(actual.pressure_valid_mask ==
          expected.pressure_valid_mask);

    CHECK(actual.acceleration_flags ==
          expected.acceleration_flags);

    CHECK(actual.logging == expected.logging);
}

// ============================================================
// Sensors known-answer tests
// ============================================================

static void test_sensors_serialize_known_answer()
{
    std::array<uint8_t, messaging::SENSORS_PAYLOAD_SIZE> output{};

    CHECK(messaging::valid(SENSOR_SAMPLE));

    CHECK(messaging::SENSORS_PAYLOAD_SIZE ==
          SENSOR_EXPECTED.size());

    CHECK(serialize_payload(SENSOR_SAMPLE, output) == 105);

    CHECK(output == SENSOR_EXPECTED);
}

static void test_sensors_deserialize_known_answer()
{
    Sensors sample{};

    CHECK(deserialize_payload(SENSOR_EXPECTED, sample));

    check_equal(sample, SENSOR_SAMPLE);
}

// ============================================================
// Sensors round-trip tests
// ============================================================

static void test_sensors_round_trip()
{
    std::array<uint8_t, 128> output{};
    output.fill(0xAA);

    const int length = serialize_payload(
        SENSOR_SAMPLE, output
    );

    CHECK(length == 105);

    Sensors decoded{};

    CHECK(deserialize_payload(
        std::span<const uint8_t>(output).first(
            static_cast<size_t>(length)
        ),
        decoded
    ));

    check_equal(decoded, SENSOR_SAMPLE);

    // Unused output storage remains unchanged.
    for (size_t i = static_cast<size_t>(length);
         i < output.size(); ++i) {
        CHECK(output[i] == 0xAA);
    }
}

// ============================================================
// Sensors failure tests
// ============================================================

static void test_sensors_serialize_failure()
{
    std::array<uint8_t, messaging::SENSORS_PAYLOAD_SIZE> output{};

    output.fill(0xAA);

    const auto original = output;

    // Insufficient capacity.
    CHECK(serialize_payload(
        SENSOR_SAMPLE,
        std::span<uint8_t>(output).first(
            output.size() - 1
        )
    ) == -ENOSPC);

    CHECK(output == original);

    // Invalid logging state.
    Sensors invalid = SENSOR_SAMPLE;
    invalid.logging = 2;

    CHECK(serialize_payload(invalid, output) == -EINVAL);
    CHECK(output == original);

    // Invalid thermocouple validity mask.
    invalid = SENSOR_SAMPLE;
    invalid.tc_enabled_mask = 0;

    CHECK(serialize_payload(invalid, output) == -EINVAL);
    CHECK(output == original);
}

static void test_sensors_deserialize_failure()
{
    Sensors sample = SENSOR_SAMPLE;
    sample.sequence = 999;

    const Sensors original = sample;

    // Truncated input.
    CHECK(!deserialize_payload(
        std::span<const uint8_t>(SENSOR_EXPECTED).first(
            SENSOR_EXPECTED.size() - 1
        ),
        sample
    ));

    check_equal(sample, original);

    // Unexpected trailing bytes.
    std::array<uint8_t, 106> oversized{};

    CHECK(!deserialize_payload(oversized, sample));

    check_equal(sample, original);

    // Invalid logging state.
    auto invalid = SENSOR_EXPECTED;
    invalid.back() = 2;

    CHECK(!deserialize_payload(invalid, sample));

    check_equal(sample, original);

    // Invalid thermocouple validity mask.
    invalid = SENSOR_EXPECTED;
    invalid[98] = 0;

    CHECK(!deserialize_payload(invalid, sample));

    check_equal(sample, original);
}

// ============================================================
// Message test data
// ============================================================

static constexpr Message MESSAGE_SAMPLE{
    .request_id = 0x01020304,
    .type = MessageType::COMPLETED,
    .result = Result::SUCCESS,
    .command = Command::STATUS
};

static constexpr std::array<uint8_t, 7> MESSAGE_EXPECTED{
    0x04, 0x03, 0x02, 0x01, // request_id
    0x03,                   // type
    0x01,                   // result
    0x04                    // command
};

static void check_equal(
    const Message& actual,
    const Message& expected
)
{
    CHECK(actual.request_id == expected.request_id);
    CHECK(actual.type == expected.type);
    CHECK(actual.result == expected.result);
    CHECK(actual.command == expected.command);
}

// ============================================================
// Message known-answer tests
// ============================================================

static void test_message_serialize_known_answer()
{
    std::array<uint8_t, messaging::MESSAGE_PAYLOAD_SIZE> output{};

    CHECK(messaging::valid(MESSAGE_SAMPLE));

    CHECK(messaging::MESSAGE_PAYLOAD_SIZE ==
          MESSAGE_EXPECTED.size());

    CHECK(serialize_payload(MESSAGE_SAMPLE, output) == 7);
    CHECK(output == MESSAGE_EXPECTED);
}

static void test_message_deserialize_known_answer()
{
    Message message{};

    CHECK(deserialize_payload(MESSAGE_EXPECTED, message));

    check_equal(message, MESSAGE_SAMPLE);
}

// ============================================================
// Message round-trip tests
// ============================================================

static void test_message_round_trip()
{
    constexpr std::array<Message, 6> messages{{
        {
            1,
            MessageType::REQUEST,
            Result::NONE,
            Command::STATUS
        },
        {
            2,
            MessageType::ACCEPTED,
            Result::NONE,
            Command::STATUS
        },
        {
            3,
            MessageType::COMPLETED,
            Result::SUCCESS,
            Command::STATUS
        },
        {
            4,
            MessageType::FAILED,
            Result::INTERNAL_ERROR,
            Command::STATUS
        },
        {
            5,
            MessageType::REJECTED,
            Result::INVALID_REQUEST,
            Command::NONE
        },
        {
            6,
            MessageType::REJECTED,
            Result::INVALID_STATE,
            Command::STATUS
        }
    }};

    for (const auto& original : messages) {
        std::array<uint8_t, 16> output{};
        output.fill(0xAA);

        CHECK(messaging::valid(original));

        const int length = serialize_payload(
            original, output
        );

        CHECK(length == 7);

        Message decoded{};

        CHECK(deserialize_payload(
            std::span<const uint8_t>(output).first(
                static_cast<size_t>(length)
            ),
            decoded
        ));

        check_equal(decoded, original);

        for (size_t i = static_cast<size_t>(length);
             i < output.size(); ++i) {
            CHECK(output[i] == 0xAA);
        }
    }
}

// ============================================================
// Message failure tests
// ============================================================

static void test_message_serialize_failure()
{
    std::array<uint8_t, messaging::MESSAGE_PAYLOAD_SIZE> output{};
    output.fill(0xAA);

    const auto original = output;

    // Insufficient capacity.
    CHECK(serialize_payload(
        MESSAGE_SAMPLE,
        std::span<uint8_t>(output).first(6)
    ) == -ENOSPC);

    CHECK(output == original);

    // Invalid type/result combination.
    Message invalid = MESSAGE_SAMPLE;
    invalid.result = Result::NONE;

    CHECK(serialize_payload(invalid, output) == -EINVAL);
    CHECK(output == original);

    // Unknown message type.
    invalid = MESSAGE_SAMPLE;
    invalid.type = static_cast<MessageType>(0xFF);

    CHECK(serialize_payload(invalid, output) == -EINVAL);
    CHECK(output == original);

    // Unknown command.
    invalid = MESSAGE_SAMPLE;
    invalid.command = static_cast<Command>(0xFF);

    CHECK(serialize_payload(invalid, output) == -EINVAL);
    CHECK(output == original);
}

static void test_message_deserialize_failure()
{
    Message message = MESSAGE_SAMPLE;
    message.request_id = 999;

    const Message original = message;

    // Truncated input.
    CHECK(!deserialize_payload(
        std::span<const uint8_t>(MESSAGE_EXPECTED).first(6),
        message
    ));

    check_equal(message, original);

    // Unexpected trailing bytes.
    std::array<uint8_t, 8> oversized{};

    CHECK(!deserialize_payload(oversized, message));

    check_equal(message, original);

    // Unknown message type.
    auto invalid = MESSAGE_EXPECTED;
    invalid[4] = 0xFF;

    CHECK(!deserialize_payload(invalid, message));

    check_equal(message, original);

    // Invalid type/result combination.
    invalid = MESSAGE_EXPECTED;
    invalid[5] = static_cast<uint8_t>(Result::NONE);

    CHECK(!deserialize_payload(invalid, message));

    check_equal(message, original);

    // Unknown result.
    invalid = MESSAGE_EXPECTED;
    invalid[5] = 0xFF;

    CHECK(!deserialize_payload(invalid, message));

    check_equal(message, original);

    // Unknown command.
    invalid = MESSAGE_EXPECTED;
    invalid[6] = 0xFF;

    CHECK(!deserialize_payload(invalid, message));

    check_equal(message, original);
}

// ============================================================
// Status test data
// ============================================================

static constexpr Status STATUS_SAMPLE{
    .request_id = 0x01020304,
    .state = DaqState::IDLE,
    .sd_mounted = true,
    .folder = "RUN_001",
    .error = -5,
    .sd_error = -2
};

static constexpr auto STATUS_EXPECTED = [] {
    std::array<uint8_t, 54> bytes{};

    // Request ID.
    bytes[0] = 0x04;
    bytes[1] = 0x03;
    bytes[2] = 0x02;
    bytes[3] = 0x01;

    // State and SD mounted.
    bytes[4] = 0x00;
    bytes[5] = 0x01;

    // Folder name.
    bytes[6]  = 0x52; // R
    bytes[7]  = 0x55; // U
    bytes[8]  = 0x4E; // N
    bytes[9]  = 0x5F; // _
    bytes[10] = 0x30; // 0
    bytes[11] = 0x30; // 0
    bytes[12] = 0x31; // 1

    // Bytes 13 through 45 remain zero.

    // Error: -5.
    bytes[46] = 0xFB;
    bytes[47] = 0xFF;
    bytes[48] = 0xFF;
    bytes[49] = 0xFF;

    // SD error: -2.
    bytes[50] = 0xFE;
    bytes[51] = 0xFF;
    bytes[52] = 0xFF;
    bytes[53] = 0xFF;

    return bytes;
}();

static void check_equal(
    const Status& actual,
    const Status& expected
)
{
    CHECK(actual.request_id == expected.request_id);
    CHECK(actual.state == expected.state);
    CHECK(actual.sd_mounted == expected.sd_mounted);
    CHECK(actual.error == expected.error);
    CHECK(actual.sd_error == expected.sd_error);

    CHECK(std::equal(
        actual.folder,
        actual.folder + sizeof(actual.folder),
        expected.folder
    ));
}

// ============================================================
// Status known-answer tests
// ============================================================

static void test_status_serialize_known_answer()
{
    std::array<uint8_t, messaging::STATUS_PAYLOAD_SIZE> output{};

    CHECK(messaging::valid(STATUS_SAMPLE));

    CHECK(messaging::STATUS_PAYLOAD_SIZE ==
          STATUS_EXPECTED.size());

    CHECK(serialize_payload(STATUS_SAMPLE, output) == 54);
    CHECK(output == STATUS_EXPECTED);
}

static void test_status_deserialize_known_answer()
{
    Status status{};

    CHECK(deserialize_payload(STATUS_EXPECTED, status));

    check_equal(status, STATUS_SAMPLE);
}

// ============================================================
// Status round-trip tests
// ============================================================

static void test_status_round_trip()
{
    std::array<uint8_t, 64> output{};
    output.fill(0xAA);

    const int length = serialize_payload(
        STATUS_SAMPLE,
        output
    );

    CHECK(length == 54);

    Status decoded{};

    CHECK(deserialize_payload(
        std::span<const uint8_t>(output).first(
            static_cast<size_t>(length)
        ),
        decoded
    ));

    check_equal(decoded, STATUS_SAMPLE);

    for (size_t i = static_cast<size_t>(length);
         i < output.size(); ++i) {
        CHECK(output[i] == 0xAA);
    }
}

// ============================================================
// Status folder representation tests
// ============================================================

static void test_status_folder_representation()
{
    std::array<uint8_t, messaging::STATUS_PAYLOAD_SIZE> output{};

    // Empty folder.
    Status original{};

    CHECK(serialize_payload(original, output) == 54);

    Status decoded{};

    CHECK(deserialize_payload(output, decoded));

    check_equal(decoded, original);

    // Maximum-length folder.
    original = STATUS_SAMPLE;

    std::fill_n(
        original.folder,
        sizeof(original.folder) - 1,
        'A'
    );

    original.folder[39] = '\0';

    CHECK(serialize_payload(original, output) == 54);

    CHECK(deserialize_payload(output, decoded));

    check_equal(decoded, original);

    // Ignore stale storage after the null terminator.
    original = STATUS_SAMPLE;

    original.folder[20] = 'X';
    original.folder[30] = 'Y';

    CHECK(serialize_payload(original, output) == 54);

    CHECK(output == STATUS_EXPECTED);

    CHECK(deserialize_payload(output, decoded));

    check_equal(decoded, STATUS_SAMPLE);
}

// ============================================================
// Status failure tests
// ============================================================

static void test_status_serialize_failure()
{
    std::array<uint8_t, messaging::STATUS_PAYLOAD_SIZE> output{};

    output.fill(0xAA);

    const auto original = output;

    // Insufficient capacity.
    CHECK(serialize_payload(
        STATUS_SAMPLE,
        std::span<uint8_t>(output).first(
            output.size() - 1
        )
    ) == -ENOSPC);

    CHECK(output == original);

    // Invalid state enumeration.
    Status invalid = STATUS_SAMPLE;
    invalid.state = static_cast<DaqState>(0xFF);

    CHECK(serialize_payload(invalid, output) == -EINVAL);
    CHECK(output == original);

    // Missing folder terminator.
    invalid = STATUS_SAMPLE;

    std::fill_n(
        invalid.folder,
        sizeof(invalid.folder),
        'A'
    );

    CHECK(serialize_payload(invalid, output) == -EINVAL);
    CHECK(output == original);
}

static void test_status_deserialize_failure()
{
    Status status = STATUS_SAMPLE;
    status.request_id = 999;

    const Status original = status;

    // Truncated input.
    CHECK(!deserialize_payload(
        std::span<const uint8_t>(STATUS_EXPECTED).first(53),
        status
    ));

    check_equal(status, original);

    // Unexpected trailing bytes.
    std::array<uint8_t, 55> oversized{};

    CHECK(!deserialize_payload(oversized, status));

    check_equal(status, original);

    // Invalid state enumeration.
    auto invalid = STATUS_EXPECTED;
    invalid[4] = 0xFF;

    CHECK(!deserialize_payload(invalid, status));

    check_equal(status, original);

    // Invalid Boolean representation.
    invalid = STATUS_EXPECTED;
    invalid[5] = 0x02;

    CHECK(!deserialize_payload(invalid, status));

    check_equal(status, original);

    // Missing folder terminator.
    invalid = STATUS_EXPECTED;

    std::fill_n(
        invalid.begin() + 6,
        40,
        0x41
    );

    CHECK(!deserialize_payload(invalid, status));

    check_equal(status, original);

    // Nonzero folder padding.
    invalid = STATUS_EXPECTED;
    invalid[45] = 0x41;

    CHECK(!deserialize_payload(invalid, status));

    check_equal(status, original);
}

// ============================================================
// Heartbeat test data
// ============================================================

static constexpr Heartbeat HEARTBEAT_SAMPLE{
    .time_boot_ms = 0x01020304
};

static constexpr std::array<uint8_t, 4> HEARTBEAT_EXPECTED{
    0x04, 0x03, 0x02, 0x01
};

// ============================================================
// Heartbeat known-answer tests
// ============================================================

static void test_heartbeat_serialize_known_answer()
{
    std::array<
        uint8_t,
        messaging::HEARTBEAT_PAYLOAD_SIZE
    > output{};

    CHECK(messaging::HEARTBEAT_PAYLOAD_SIZE ==
          HEARTBEAT_EXPECTED.size());

    CHECK(serialize_payload(
        HEARTBEAT_SAMPLE, output
    ) == 4);

    CHECK(output == HEARTBEAT_EXPECTED);
}

static void test_heartbeat_deserialize_known_answer()
{
    Heartbeat heartbeat{};

    CHECK(deserialize_payload(
        HEARTBEAT_EXPECTED, heartbeat
    ));

    CHECK(heartbeat.time_boot_ms ==
          HEARTBEAT_SAMPLE.time_boot_ms);
}

// ============================================================
// Heartbeat round-trip tests
// ============================================================

static void test_heartbeat_round_trip()
{
    constexpr std::array<uint32_t, 4> values{
        0,
        1000,
        0x01020304,
        std::numeric_limits<uint32_t>::max()
    };

    for (const auto value : values) {
        const Heartbeat original{
            .time_boot_ms = value
        };

        std::array<uint8_t, 8> output{};
        output.fill(0xAA);

        const int length = serialize_payload(
            original, output
        );

        CHECK(length == 4);

        Heartbeat decoded{};

        CHECK(deserialize_payload(
            std::span<const uint8_t>(output).first(
                static_cast<size_t>(length)
            ),
            decoded
        ));

        CHECK(decoded.time_boot_ms ==
              original.time_boot_ms);

        for (size_t i = static_cast<size_t>(length);
             i < output.size(); ++i) {
            CHECK(output[i] == 0xAA);
        }
    }
}

// ============================================================
// Heartbeat failure tests
// ============================================================

static void test_heartbeat_serialize_failure()
{
    std::array<uint8_t, 4> output{};
    output.fill(0xAA);

    const auto original = output;

    CHECK(serialize_payload(
        HEARTBEAT_SAMPLE,
        std::span<uint8_t>(output).first(3)
    ) == -ENOSPC);

    CHECK(output == original);
}

static void test_heartbeat_deserialize_failure()
{
    Heartbeat heartbeat{
        .time_boot_ms = 999
    };

    // Truncated input.
    CHECK(!deserialize_payload(
        std::span<const uint8_t>(
            HEARTBEAT_EXPECTED
        ).first(3),
        heartbeat
    ));

    CHECK(heartbeat.time_boot_ms == 999);

    // Unexpected trailing bytes.
    constexpr std::array<uint8_t, 5> oversized{};

    CHECK(!deserialize_payload(
        oversized, heartbeat
    ));

    CHECK(heartbeat.time_boot_ms == 999);

    // Empty input.
    CHECK(!deserialize_payload({}, heartbeat));

    CHECK(heartbeat.time_boot_ms == 999);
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

    // Sensors known-answer tests
    run_test("sensors_serialize_known_answer", test_sensors_serialize_known_answer);
    run_test("sensors_deserialize_known_answer", test_sensors_deserialize_known_answer);

    // Sensors round-trip tests
    run_test("sensors_round_trip", test_sensors_round_trip);

    // Sensors failure tests
    run_test("sensors_serialize_failure", test_sensors_serialize_failure);
    run_test("sensors_deserialize_failure", test_sensors_deserialize_failure);

    // Message known-answer tests
    run_test("message_serialize_known_answer", test_message_serialize_known_answer);
    run_test("message_deserialize_known_answer", test_message_deserialize_known_answer);

    // Message round-trip tests
    run_test("message_round_trip", test_message_round_trip);

    // Message failure tests
    run_test("message_serialize_failure", test_message_serialize_failure);
    run_test("message_deserialize_failure", test_message_deserialize_failure);

    // Status known-answer tests
    run_test("status_serialize_known_answer", test_status_serialize_known_answer);
    run_test("status_deserialize_known_answer", test_status_deserialize_known_answer);

    // Status round-trip tests
    run_test("status_round_trip", test_status_round_trip);

    // Status folder representation tests
    run_test("status_folder_representation", test_status_folder_representation);

    // Status failure tests
    run_test("status_serialize_failure", test_status_serialize_failure);
    run_test("status_deserialize_failure", test_status_deserialize_failure);

    // Heartbeat known-answer tests
    run_test("heartbeat_serialize_known_answer", test_heartbeat_serialize_known_answer);
    run_test("heartbeat_deserialize_known_answer", test_heartbeat_deserialize_known_answer);

    // Heartbeat round-trip tests
    run_test("heartbeat_round_trip", test_heartbeat_round_trip);

    // Heartbeat failure tests
    run_test("heartbeat_serialize_failure", test_heartbeat_serialize_failure);
    run_test("heartbeat_deserialize_failure", test_heartbeat_deserialize_failure);

    std::printf("\nAll 27 payload tests passed.\n");

    return 0;
}