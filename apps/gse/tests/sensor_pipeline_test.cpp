#include "daq/client.hpp"
#include "daq/mavlink.hpp"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <cerrno>

int main()
{
    messaging::Sensors input;
    input.sequence = UINT32_MAX; input.time_boot_ms = 12345;
    input.temperature_time_ms = 12300; input.pressure_time_ms = 12344;
    input.acceleration_time_ms = 12340;
    input.tc_enabled_mask = 15; input.tc_valid_mask = 7;
    input.cj_valid_mask = 15; input.fault_valid_mask = 15;
    input.pressure_valid_mask = 15; input.acceleration_flags = 3; input.logging = 1;
    for (int i = 0; i < 4; ++i) {
        input.temperature_mc[i] = -100000 + i;
        input.cold_junction_mc[i] = 25000 + i;
        input.pressure_raw[i] = 65535 - i;
        input.pressure_ua[i] = 4000 + i;
        input.tc_fault[i] = i == 3 ? 0x41 : 0;
    }
    for (int i = 0; i < 3; ++i) { input.acceleration_raw[i] = -32768 + i; input.acceleration_mg[i] = -16000 + i; }
    char frame[protocol::SENSOR_FRAME_CAPACITY];
    const int length = protocol::encode(input, frame, sizeof(frame));
    assert(length == 221);
    assert(protocol::encode(input, frame, length) == -ENOSPC);
    assert(protocol::encode(input, frame, sizeof(frame)) == length);
    messaging::Sensors decoded;
    assert(protocol::decode(frame, length, decoded));
    assert(decoded.sequence == input.sequence && decoded.temperature_mc[0] == -100000);
    assert(decoded.acceleration_raw[0] == -32768 && decoded.tc_fault[3] == 0x41);
    frame[30] = frame[30] == '0' ? '1' : '0';
    assert(!protocol::decode(frame, length, decoded));
    assert(decoded.sequence == input.sequence); // Failure leaves output unchanged.
    assert(protocol::encode(input, frame, sizeof(frame)) == length);
    assert(!protocol::decode(frame, length - 2, decoded));

    gse::daq::Client client(42);
    char command[128]; uint32_t id;
    assert(client.prepare(messaging::Command::START_LOGGING, command, sizeof(command), id, 0) > 0);
    messaging::Message reply{};
    for (int i = 0; i < length; ++i) {
        const auto received = client.receive(frame[i], reply, 1000);
        assert(received == (i == length - 1 ? gse::daq::Client::Received::Sensors : gse::daq::Client::Received::None));
    }
    assert(client.awaiting_reply()); // Telemetry does not complete a control operation.
    mavlink_message_t message{};
    gse::daq::pack_sensors(client.sensors(), message);
    uint8_t bytes[MAVLINK_MAX_PACKET_LEN];
    const int bytes_count = mavlink_msg_to_send_buffer(bytes, &message);
    mavlink_message_t rx{}, parsed{};
    mavlink_status_t status{}, parsed_status{};
    unsigned complete = 0;
    for (int i = 0; i < bytes_count; ++i) {
        if (mavlink_frame_char_buffer(&rx, &status, bytes[i], &parsed, &parsed_status) == MAVLINK_FRAMING_OK) { ++complete; }
    }
    assert(complete == 1 && parsed.msgid == 42001 && parsed.sysid == 1 && parsed.compid == 1);
    mavlink_daq_sensors_t ground{};
    mavlink_msg_daq_sensors_decode(&parsed, &ground);
    assert(ground.sequence == input.sequence && ground.time_boot_ms == input.time_boot_ms);
    assert(ground.temperature_time_ms == input.temperature_time_ms && ground.pressure_time_ms == input.pressure_time_ms);
    assert(ground.acceleration_time_ms == input.acceleration_time_ms);
#define CHECK_ARRAY(field) assert(std::memcmp(ground.field, input.field, sizeof(input.field)) == 0)
    CHECK_ARRAY(temperature_mc); CHECK_ARRAY(cold_junction_mc); CHECK_ARRAY(pressure_raw);
    CHECK_ARRAY(pressure_ua); CHECK_ARRAY(acceleration_raw); CHECK_ARRAY(acceleration_mg); CHECK_ARRAY(tc_fault);
    assert(ground.tc_valid_mask == 7 && ground.cj_valid_mask == 15 && ground.fault_valid_mask == 15);
    assert(ground.tc_enabled_mask == 15 && ground.pressure_valid_mask == 15 && ground.acceleration_flags == 3 && ground.logging == 1);
    for (const char* p = "42,COMPLETED,SUCCESS\n"; *p; ++p) { client.receive(*p, reply); }
    assert(!client.awaiting_reply());
    input.tc_enabled_mask = 0;
    assert(protocol::encode(input, frame, sizeof(frame)) == -EINVAL);
    messaging::LoadCell load;
    load.sequence = UINT32_MAX; load.time_boot_ms = 12345; load.sample_time_ms = 12340;
    load.raw = -123456; load.input_uv = -73585; load.force_mn = -10000;
    load.flags = messaging::LOAD_ENABLED | messaging::LOAD_RAW_VALID | messaging::LOAD_FORCE_VALID;
    const int loadLength = protocol::encode(load, frame, sizeof(frame));
    assert(loadLength == 69);
    assert(protocol::encode(load, frame, loadLength) == -ENOSPC);
    messaging::LoadCell readback;
    assert(protocol::decode(frame, loadLength, readback));
    assert(readback.raw == load.raw && readback.force_mn == load.force_mn);
    frame[20] ^= 1;
    assert(!protocol::decode(frame, loadLength, readback));
    assert(readback.raw == load.raw);
    assert(protocol::encode(load, frame, sizeof(frame)) == loadLength);
    assert(!protocol::decode(frame, loadLength - 2, readback));
    assert(client.prepare(messaging::Command::STOP_LOGGING, command, sizeof(command), id, 1000) > 0);
    for (int i = 0; i < loadLength; ++i) {
        const auto received = client.receive(frame[i], reply, 1100);
        assert(received == (i == loadLength - 1 ? gse::daq::Client::Received::LoadCell : gse::daq::Client::Received::None));
    }
    assert(client.awaiting_reply());
    gse::daq::pack_load_cell(client.load_cell(), message);
    const int n = mavlink_msg_to_send_buffer(bytes, &message);
    complete = 0;
    for (int i = 0; i < n; ++i) {
        if (mavlink_frame_char_buffer(&rx, &status, bytes[i], &parsed, &parsed_status) == MAVLINK_FRAMING_OK) { ++complete; }
    }
    assert(complete == 1 && parsed.msgid == 42006 && parsed.sysid == 1);
    mavlink_daq_load_cell_t groundLoad{};
    mavlink_msg_daq_load_cell_decode(&parsed, &groundLoad);
    assert(groundLoad.sequence == load.sequence && groundLoad.time_boot_ms == load.time_boot_ms);
    assert(groundLoad.sample_time_ms == load.sample_time_ms && groundLoad.raw == load.raw);
    assert(groundLoad.input_uv == load.input_uv && groundLoad.force_mn == load.force_mn);
    assert(groundLoad.flags == load.flags && groundLoad.error == 0);
    load.flags |= messaging::LOAD_SATURATED;
    assert(protocol::encode(load, frame, sizeof(frame)) == -EINVAL); // saturated force is never valid
    load.flags = messaging::LOAD_RAW_VALID;
    assert(!protocol::valid(load)); // disabled cannot be valid
    load.flags = messaging::LOAD_ENABLED; load.error = -ETIMEDOUT;
    assert(protocol::encode(load, frame, sizeof(frame)) == loadLength);
    assert(protocol::decode(frame, loadLength, readback) && readback.error == -ETIMEDOUT);
    load = {};
    assert(protocol::encode(load, frame, sizeof(frame)) == loadLength);
    assert(protocol::decode(frame, loadLength, readback) && readback.flags == 0);
    std::puts("UART-to-MAVLink sensor and load-cell pipeline tests passed");
}
