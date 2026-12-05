#include "sensor_protocol.hpp"
#include <errno.h>
#include <string.h>

namespace protocol {
namespace {
constexpr size_t payload_size = 105;
constexpr size_t frame_size = 6 + 2 * (payload_size + 2) + 1;
static_assert(frame_size < SENSOR_FRAME_CAPACITY);
uint16_t crc16(const uint8_t* data, size_t length)
{
    uint16_t crc = 0xffff;
    for (size_t i = 0; i < length; ++i) {
        crc ^= static_cast<uint16_t>(data[i]) << 8;
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1;
        }
    }
    return crc;
}
void put(uint8_t*& p, uint32_t value, size_t bytes)
{
    for (size_t i = 0; i < bytes; ++i) { *p++ = value & 0xff; value >>= 8; }
}
uint32_t get(const uint8_t*& p, size_t bytes)
{
    uint32_t value = 0;
    for (size_t i = 0; i < bytes; ++i) { value |= static_cast<uint32_t>(*p++) << (8 * i); }
    return value;
}
int hex(char c)
{
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    return -1;
}
bool valid(const Sensors& s)
{
    return !(s.tc_enabled_mask & 0xf0) && !(s.tc_valid_mask & ~s.tc_enabled_mask) &&
           !(s.cj_valid_mask & ~s.tc_enabled_mask) && !(s.fault_valid_mask & ~s.tc_enabled_mask) &&
           !(s.pressure_valid_mask & 0xf0) && !(s.acceleration_flags & ~3) && s.logging <= 1;
}
}
int encode(const Sensors& s, char* buffer, size_t capacity)
{
    if (!buffer || !valid(s)) { return -EINVAL; }
    if (capacity <= frame_size) { return -ENOSPC; }
    uint8_t bytes[payload_size + 2];
    uint8_t* p = bytes;
    put(p, s.sequence, sizeof(s.sequence));
    put(p, s.time_boot_ms, sizeof(s.time_boot_ms));
    put(p, s.temperature_time_ms, sizeof(s.temperature_time_ms));
    put(p, s.pressure_time_ms, sizeof(s.pressure_time_ms));
    put(p, s.acceleration_time_ms, sizeof(s.acceleration_time_ms));
    for (auto v : s.temperature_mc) { put(p, static_cast<uint32_t>(v), sizeof(v)); }
    for (auto v : s.cold_junction_mc) { put(p, static_cast<uint32_t>(v), sizeof(v)); }
    for (auto v : s.pressure_ua) { put(p, static_cast<uint32_t>(v), sizeof(v)); }
    for (auto v : s.acceleration_mg) { put(p, static_cast<uint32_t>(v), sizeof(v)); }
    for (auto v : s.pressure_raw) { put(p, static_cast<uint32_t>(v), sizeof(v)); }
    for (auto v : s.acceleration_raw) { put(p, static_cast<uint32_t>(v), sizeof(v)); }
    for (auto v : s.tc_fault) { put(p, static_cast<uint32_t>(v), sizeof(v)); }
    put(p, s.tc_enabled_mask, sizeof(s.tc_enabled_mask));
    put(p, s.tc_valid_mask, sizeof(s.tc_valid_mask));
    put(p, s.cj_valid_mask, sizeof(s.cj_valid_mask));
    put(p, s.fault_valid_mask, sizeof(s.fault_valid_mask));
    put(p, s.pressure_valid_mask, sizeof(s.pressure_valid_mask));
    put(p, s.acceleration_flags, sizeof(s.acceleration_flags));
    put(p, s.logging, sizeof(s.logging));
    const uint16_t crc = crc16(bytes, payload_size);
    put(p, crc, 2);
    memcpy(buffer, "SENS1,", 6);
    constexpr char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < sizeof(bytes); ++i) {
        buffer[6 + 2*i] = digits[bytes[i] >> 4];
        buffer[7 + 2*i] = digits[bytes[i] & 15];
    }
    buffer[frame_size - 1] = '\n';
    buffer[frame_size] = 0;
    return frame_size;
}
bool decode(const char* buffer, size_t length, Sensors& sensors)
{
    if (!buffer) { return false; }
    if (length && buffer[length - 1] == '\n') {
        --length;
        if (length && buffer[length - 1] == '\r') { --length; }
    }
    if (length != frame_size - 1 || memcmp(buffer, "SENS1,", 6) != 0) { return false; }
    uint8_t bytes[payload_size + 2];
    for (size_t i = 0; i < sizeof(bytes); ++i) {
        const int high = hex(buffer[6 + 2*i]), low = hex(buffer[7 + 2*i]);
        if (high < 0 || low < 0) { return false; }
        bytes[i] = (high << 4) | low;
    }
    const uint16_t expected = bytes[payload_size] | (bytes[payload_size + 1] << 8);
    if (crc16(bytes, payload_size) != expected) { return false; }
    Sensors s;
    const uint8_t* p = bytes;
    s.sequence = static_cast<uint32_t>(get(p, sizeof(s.sequence)));
    s.time_boot_ms = static_cast<uint32_t>(get(p, sizeof(s.time_boot_ms)));
    s.temperature_time_ms = static_cast<uint32_t>(get(p, sizeof(s.temperature_time_ms)));
    s.pressure_time_ms = static_cast<uint32_t>(get(p, sizeof(s.pressure_time_ms)));
    s.acceleration_time_ms = static_cast<uint32_t>(get(p, sizeof(s.acceleration_time_ms)));
    for (auto& v : s.temperature_mc) { const auto raw = get(p, sizeof(v)); v = static_cast<int32_t>(raw); }
    for (auto& v : s.cold_junction_mc) { const auto raw = get(p, sizeof(v)); v = static_cast<int32_t>(raw); }
    for (auto& v : s.pressure_ua) { const auto raw = get(p, sizeof(v)); v = static_cast<int32_t>(raw); }
    for (auto& v : s.acceleration_mg) { const auto raw = get(p, sizeof(v)); v = static_cast<int32_t>(raw); }
    for (auto& v : s.pressure_raw) { const auto raw = get(p, sizeof(v)); v = static_cast<uint16_t>(raw); }
    for (auto& v : s.acceleration_raw) { const auto raw = get(p, sizeof(v)); v = static_cast<int16_t>(raw); }
    for (auto& v : s.tc_fault) { const auto raw = get(p, sizeof(v)); v = static_cast<uint8_t>(raw); }
    s.tc_enabled_mask = static_cast<uint8_t>(get(p, sizeof(s.tc_enabled_mask)));
    s.tc_valid_mask = static_cast<uint8_t>(get(p, sizeof(s.tc_valid_mask)));
    s.cj_valid_mask = static_cast<uint8_t>(get(p, sizeof(s.cj_valid_mask)));
    s.fault_valid_mask = static_cast<uint8_t>(get(p, sizeof(s.fault_valid_mask)));
    s.pressure_valid_mask = static_cast<uint8_t>(get(p, sizeof(s.pressure_valid_mask)));
    s.acceleration_flags = static_cast<uint8_t>(get(p, sizeof(s.acceleration_flags)));
    s.logging = static_cast<uint8_t>(get(p, sizeof(s.logging)));
    if (!valid(s)) { return false; }
    sensors = s;
    return true;
}
bool valid(const LoadCell& s) {
    return !(s.flags & ~15) && s.raw >= -8388608 && s.raw <= 8388607 && s.error <= 0 &&
        (!(s.flags & 7) || (s.flags & LOAD_ENABLED)) &&
        (!(s.flags & LOAD_FORCE_VALID) || ((s.flags & LOAD_RAW_VALID) && !(s.flags & LOAD_SATURATED))) &&
        (!(s.flags & LOAD_SATURATED) || (s.flags & LOAD_RAW_VALID)) &&
        (!(s.flags & LOAD_RAW_VALID) || s.error == 0);
}
int encode(const LoadCell& s, char* buffer, size_t capacity) {
    constexpr size_t n = 29, frame = 6 + 2 * (n + 2) + 1;
    if (!buffer || !valid(s)) { return -EINVAL; }
    if (capacity <= frame) { return -ENOSPC; }
    uint8_t bytes[n + 2], *p = bytes;
    put(p, s.sequence, 4); put(p, s.time_boot_ms, 4); put(p, s.sample_time_ms, 4);
    put(p, static_cast<uint32_t>(s.raw), 4); put(p, static_cast<uint32_t>(s.input_uv), 4);
    put(p, static_cast<uint32_t>(s.force_mn), 4); put(p, static_cast<uint32_t>(s.error), 4);
    put(p, s.flags, 1); put(p, crc16(bytes, n), 2);
    memcpy(buffer, "LOAD1,", 6);
    constexpr char digits[] = "0123456789abcdef";
    for (size_t i = 0; i < sizeof(bytes); ++i) {
        buffer[6 + 2*i] = digits[bytes[i] >> 4]; buffer[7 + 2*i] = digits[bytes[i] & 15];
    }
    buffer[frame - 1] = '\n'; buffer[frame] = 0;
    return frame;
}
bool decode(const char* buffer, size_t length, LoadCell& output) {
    constexpr size_t n = 29;
    if (!buffer) { return false; }
    if (length && buffer[length-1] == '\n') {
        --length; if (length && buffer[length-1] == '\r') { --length; }
    }
    if (length != 6 + 2*(n+2) || memcmp(buffer, "LOAD1,", 6)) { return false; }
    uint8_t bytes[n+2];
    for (size_t i = 0; i < sizeof(bytes); ++i) {
        const int hi = hex(buffer[6+2*i]), lo = hex(buffer[7+2*i]);
        if (hi < 0 || lo < 0) { return false; }
        bytes[i] = (hi << 4) | lo;
    }
    if (crc16(bytes, n) != (bytes[n] | (bytes[n+1] << 8))) { return false; }
    const uint8_t* p = bytes;
    LoadCell s;
    s.sequence = get(p,4); s.time_boot_ms = get(p,4); s.sample_time_ms = get(p,4);
    s.raw = static_cast<int32_t>(get(p,4)); s.input_uv = static_cast<int32_t>(get(p,4));
    s.force_mn = static_cast<int32_t>(get(p,4)); s.error = static_cast<int32_t>(get(p,4));
    s.flags = get(p,1);
    if (!valid(s)) { return false; }
    output = s;
    return true;
}
} // namespace protocol
