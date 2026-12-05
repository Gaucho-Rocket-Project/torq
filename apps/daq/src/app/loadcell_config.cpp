#include "app/loadcell_config.hpp"
#include <string_view>
#include <cerrno>
#include <climits>

namespace {
std::string_view trim(std::string_view s) {
    const auto first = s.find_first_not_of(" \t\r");
    return first == s.npos ? std::string_view{} : s.substr(first, s.find_last_not_of(" \t\r") - first + 1);
}
bool number(std::string_view s, int32_t& value) {
    const bool negative = s.front() == '-';
    if (negative) { s.remove_prefix(1); }
    if (s.empty()) { return false; }
    int64_t n = 0;
    for (char c : s) {
        if (c < '0' || c > '9') { return false; }
        n = n * 10 + c - '0';
        if (n > int64_t(INT32_MAX) + (negative ? 1 : 0)) { return false; }
    }
    value = static_cast<int32_t>(negative ? -n : n);
    return true;
}
}
int parse_loadcell_config(const char* text, size_t length, LoadCellConfig& output, LoadCellConfigError& error) {
    error = {};
    auto fail = [&](const char* message) { error.message = message; return -EINVAL; };
    if (!text || !length || length > 2048) { return fail("Expected 1-2048 bytes"); }
    LoadCellConfig c;
    uint32_t seen = 0;
    const char* keys[] = {"version", "enabled", "positive_input", "negative_input", "gain", "buffer_enabled",
        "reference_uv", "zero_raw", "calibration_counts", "calibration_force_mn"};
    for (size_t offset = 0; offset < length;) {
        ++error.line;
        const auto start = offset;
        while (offset < length && text[offset] != '\n') { ++offset; }
        std::string_view line(text + start, offset - start);
        if (offset < length) { ++offset; }
        if (line.find('\0') != line.npos) { return fail("Unexpected NUL"); }
        line = trim(line.substr(0, line.find_first_of("#;")));
        if (line.empty()) { continue; }
        const auto eq = line.find('=');
        if (eq == line.npos) { return fail("Expected key=value (no sections)"); }
        const auto key = trim(line.substr(0, eq));
        const auto val = trim(line.substr(eq + 1));
        if (val.empty()) { return fail("Empty value"); }
        size_t idx = 0;
        while (idx < 10 && key != keys[idx]) { ++idx; }
        if (idx == 10) { return fail("Unknown key"); }
        if (seen & (1U << idx)) { return fail("Duplicate key"); }
        seen |= 1U << idx;
        int32_t n = 0;
        if (idx == 1 || idx == 5) {
            if (val != "true" && val != "false") { return fail("Expected true or false"); }
            if (idx == 1) { c.enabled = val == "true"; }
            else { c.buffer_enabled = val == "true"; }
            continue;
        }
        if (!number(val, n)) { return fail("Expected signed decimal integer"); }
        switch (idx) {
        case 0: if (n != 1) { return fail("Expected version=1"); } break;
        case 2: if (n < 0 || n > 7) { return fail("positive_input must be 0-7"); } c.positive_input = n; break;
        case 3: if (n < 0 || n > 8) { return fail("negative_input must be 0-8"); } c.negative_input = n; break;
        case 4: if (n < 1 || n > 64) { return fail("gain must be 1,2,4,8,16,32,64"); } c.gain = n; break;
        case 6: if (n < 0) { return fail("reference_uv must be positive"); } c.reference_uv = n; break;
        case 7: c.zero_raw = n; break;
        case 8: c.calibration_counts = n; break;
        case 9: c.calibration_force_mn = n; break;
        }
    }
    error.line = 0;
    if ((seen & 3) != 3) { return fail("version and enabled are required"); }
    if (c.enabled && (seen & 0x7f) != 0x7f) { return fail("Enabled ADC requires explicit inputs, gain, buffer_enabled and reference_uv"); }
    if (!load_cell::valid_config(c)) { return fail("Invalid ADC or calibration settings"); }
    output = c;
    return 0;
}
