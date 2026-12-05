#include "drivers/ads1256.hpp"
#include <climits>

namespace load_cell {
bool valid_config(const LoadCellConfig& c) {
    const bool gain_ok = c.gain && c.gain <= 64 && (c.gain & (c.gain - 1)) == 0;
    return c.positive_input <= 7 && c.negative_input <= 8 &&
        c.positive_input != c.negative_input && gain_ok &&
        c.reference_uv >= 500000 && c.reference_uv <= 2600000 &&
        c.zero_raw >= -8388608 && c.zero_raw <= 8388607 &&
        c.calibration_counts >= -16777215 && c.calibration_counts <= 16777215 &&
        ((c.calibration_counts == 0 && c.calibration_force_mn == 0) ||
         (c.calibration_counts != 0 && c.calibration_force_mn > 0));
}
int32_t signed24(const uint8_t b[3]) {
    const uint32_t n = (uint32_t(b[0]) << 16) | (uint32_t(b[1]) << 8) | b[2];
    return n & 0x800000 ? static_cast<int32_t>(n) - 0x1000000 : static_cast<int32_t>(n);
}
int32_t input_uv(int32_t raw, const LoadCellConfig& c) {
    if (!valid_config(c)) { return 0; }
    return static_cast<int32_t>(int64_t(raw) * 2 * c.reference_uv / (int64_t(c.gain) * 8388608));
}
bool force_mn(int32_t raw, const LoadCellConfig& c, int32_t& output) {
    output = 0;
    if (!valid_config(c) || !c.calibration_counts || raw <= -8388608 || raw >= 8388607) { return false; }
    const int64_t value = (int64_t(raw) - c.zero_raw) * c.calibration_force_mn / c.calibration_counts;
    if (value < INT32_MIN || value > INT32_MAX) { return false; }
    output = static_cast<int32_t>(value);
    return true;
}
}
