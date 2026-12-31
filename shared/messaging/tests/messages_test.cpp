#include "messages.hpp"
#include "util.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>

using messaging::Message;
using messaging::Status;
using messaging::MessageType;
using messaging::Result;
using messaging::Command;
using messaging::DaqState;
using messaging::to_string;
using testing::run_test;

static void test_default_message()
{
    const Message message{};

    CHECK(message.request_id == 0);
    CHECK(message.type == MessageType::UNKNOWN);
    CHECK(message.result == Result::NONE);
    CHECK(message.command == Command::NONE);
}

static void test_default_status()
{
    const Status status{};

    CHECK(status.request_id == 0);
    CHECK(status.state == DaqState::IDLE);
    CHECK(!status.sd_mounted);
    CHECK(status.error == 0);
    CHECK(status.sd_error == 0);
}

static void test_default_folder()
{
    const Status status{};

    CHECK(sizeof(status.folder) == 40);

    for (const char c : status.folder) {
        CHECK(c == '\0');
    }
}

static void test_message_type_values()
{
    CHECK(static_cast<uint8_t>(MessageType::UNKNOWN) == 0);
    CHECK(static_cast<uint8_t>(MessageType::REQUEST) == 1);
    CHECK(static_cast<uint8_t>(MessageType::ACCEPTED) == 2);
    CHECK(static_cast<uint8_t>(MessageType::COMPLETED) == 3);
    CHECK(static_cast<uint8_t>(MessageType::FAILED) == 4);
    CHECK(static_cast<uint8_t>(MessageType::REJECTED) == 5);
}

static void test_result_values()
{
    CHECK(static_cast<uint8_t>(Result::NONE) == 0);
    CHECK(static_cast<uint8_t>(Result::SUCCESS) == 1);
    CHECK(static_cast<uint8_t>(Result::INVALID_REQUEST) == 2);
    CHECK(static_cast<uint8_t>(Result::INVALID_STATE) == 3);
    CHECK(static_cast<uint8_t>(Result::INTERNAL_ERROR) == 4);
}

static void test_command_values()
{
    CHECK(static_cast<uint8_t>(Command::NONE) == 0);
    CHECK(static_cast<uint8_t>(Command::START_LOGGING) == 1);
    CHECK(static_cast<uint8_t>(Command::STOP_LOGGING) == 2);
    CHECK(static_cast<uint8_t>(Command::EJECT_SD) == 3);
    CHECK(static_cast<uint8_t>(Command::STATUS) == 4);
}

static void test_daq_state_values()
{
    CHECK(static_cast<uint8_t>(DaqState::IDLE) == 0);
    CHECK(static_cast<uint8_t>(DaqState::LOGGING) == 1);
    CHECK(static_cast<uint8_t>(DaqState::STOPPING) == 2);
    CHECK(static_cast<uint8_t>(DaqState::ERROR) == 3);
    CHECK(static_cast<uint8_t>(DaqState::EJECTED) == 4);
}

static void test_enum_underlying_types()
{
    CHECK((std::is_same_v<
        std::underlying_type_t<MessageType>, uint8_t>));

    CHECK((std::is_same_v<
        std::underlying_type_t<Result>, uint8_t>));

    CHECK((std::is_same_v<
        std::underlying_type_t<Command>, uint8_t>));

    CHECK((std::is_same_v<
        std::underlying_type_t<DaqState>, uint8_t>));
}

static void test_message_type_strings()
{
    CHECK(std::strcmp(
        to_string(MessageType::UNKNOWN), "UNKNOWN") == 0);

    CHECK(std::strcmp(
        to_string(MessageType::REQUEST), "REQUEST") == 0);

    CHECK(std::strcmp(
        to_string(MessageType::ACCEPTED), "ACCEPTED") == 0);

    CHECK(std::strcmp(
        to_string(MessageType::COMPLETED), "COMPLETED") == 0);

    CHECK(std::strcmp(
        to_string(MessageType::FAILED), "FAILED") == 0);

    CHECK(std::strcmp(
        to_string(MessageType::REJECTED), "REJECTED") == 0);
}

static void test_result_strings()
{
    CHECK(std::strcmp(
        to_string(Result::NONE), "NONE") == 0);

    CHECK(std::strcmp(
        to_string(Result::SUCCESS), "SUCCESS") == 0);

    CHECK(std::strcmp(
        to_string(Result::INVALID_REQUEST),
        "INVALID_REQUEST") == 0);

    CHECK(std::strcmp(
        to_string(Result::INVALID_STATE),
        "INVALID_STATE") == 0);

    CHECK(std::strcmp(
        to_string(Result::INTERNAL_ERROR),
        "INTERNAL_ERROR") == 0);
}

static void test_command_strings()
{
    CHECK(std::strcmp(
        to_string(Command::NONE), "NONE") == 0);

    CHECK(std::strcmp(
        to_string(Command::START_LOGGING),
        "START_LOGGING") == 0);

    CHECK(std::strcmp(
        to_string(Command::STOP_LOGGING),
        "STOP_LOGGING") == 0);

    CHECK(std::strcmp(
        to_string(Command::EJECT_SD), "EJECT_SD") == 0);

    CHECK(std::strcmp(
        to_string(Command::STATUS), "STATUS") == 0);
}

static void test_daq_state_strings()
{
    CHECK(std::strcmp(
        to_string(DaqState::IDLE), "IDLE") == 0);

    CHECK(std::strcmp(
        to_string(DaqState::LOGGING), "LOGGING") == 0);

    CHECK(std::strcmp(
        to_string(DaqState::STOPPING), "STOPPING") == 0);

    CHECK(std::strcmp(
        to_string(DaqState::ERROR), "ERROR") == 0);

    CHECK(std::strcmp(
        to_string(DaqState::EJECTED), "EJECTED") == 0);
}

static void test_unknown_message_type()
{
    const auto value = static_cast<MessageType>(255);

    CHECK(std::strcmp(to_string(value), "UNKNOWN") == 0);
}

static void test_unknown_result()
{
    const auto value = static_cast<Result>(255);

    CHECK(std::strcmp(to_string(value), "UNKNOWN") == 0);
}

static void test_unknown_command()
{
    const auto value = static_cast<Command>(255);

    CHECK(std::strcmp(to_string(value), "UNKNOWN") == 0);
}

static void test_unknown_daq_state()
{
    const auto value = static_cast<DaqState>(255);

    CHECK(std::strcmp(to_string(value), "UNKNOWN") == 0);
}

static void test_message_properties()
{
    CHECK(std::is_standard_layout_v<Message>);
    CHECK(std::is_trivially_copyable_v<Message>);
    CHECK(std::is_default_constructible_v<Message>);
    CHECK(std::is_aggregate_v<Message>);
}

static void test_status_properties()
{
    CHECK(std::is_standard_layout_v<Status>);
    CHECK(std::is_trivially_copyable_v<Status>);
    CHECK(std::is_default_constructible_v<Status>);
    CHECK(std::is_aggregate_v<Status>);
}

static void test_message_copy()
{
    Message original{};
    original.request_id = 1234;

    Message copy = original;

    CHECK(copy.request_id == original.request_id);
    CHECK(copy.type == original.type);
    CHECK(copy.result == original.result);
    CHECK(copy.command == original.command);

    copy.request_id = 5678;

    CHECK(original.request_id == 1234);
    CHECK(copy.request_id == 5678);
}

static void test_status_copy()
{
    Status original{};

    original.request_id = 1234;

    const char name[] = "example";

    std::memcpy(
        original.folder,
        name,
        sizeof(name)
    );

    Status copy = original;

    CHECK(copy.request_id == original.request_id);
    CHECK(copy.state == original.state);
    CHECK(copy.sd_mounted == original.sd_mounted);
    CHECK(copy.error == original.error);
    CHECK(copy.sd_error == original.sd_error);

    CHECK(std::memcmp(
        copy.folder,
        original.folder,
        sizeof(original.folder)
    ) == 0);

    copy.folder[0] = 'E';

    CHECK(original.folder[0] == 'e');
    CHECK(copy.folder[0] == 'E');
}

int main()
{
    // Default initialization
    run_test("default_message", test_default_message);
    run_test("default_status", test_default_status);
    run_test("default_folder", test_default_folder);

    // Enumeration representation
    run_test("message_type_values", test_message_type_values);
    run_test("result_values", test_result_values);
    run_test("command_values", test_command_values);
    run_test("daq_state_values", test_daq_state_values);
    run_test("enum_underlying_types", test_enum_underlying_types);

    // String conversions
    run_test("message_type_strings", test_message_type_strings);
    run_test("result_strings", test_result_strings);
    run_test("command_strings", test_command_strings);
    run_test("daq_state_strings", test_daq_state_strings);

    // Unknown enumerations
    run_test("unknown_message_type", test_unknown_message_type);
    run_test("unknown_result", test_unknown_result);
    run_test("unknown_command", test_unknown_command);
    run_test("unknown_daq_state", test_unknown_daq_state);

    // Structure properties
    run_test("message_properties", test_message_properties);
    run_test("status_properties", test_status_properties);

    // Copy semantics
    run_test("message_copy", test_message_copy);
    run_test("status_copy", test_status_copy);

    std::printf("\nAll 20 message tests passed.\n");

    return 0;
}
