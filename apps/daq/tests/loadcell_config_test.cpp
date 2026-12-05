#ifdef NDEBUG
#undef NDEBUG
#endif
#include "app/loadcell_config.hpp"
#include <cassert>
#include <initializer_list>
#include <cstring>
#include <climits>
#include <cstdio>
int main() {
    LoadCellConfig c;
    LoadCellConfigError error;
    const char* valid = "version=1\nenabled=true\npositive_input=0\nnegative_input=1\ngain=64\nbuffer_enabled=false\nreference_uv=2500000\nzero_raw=100\ncalibration_counts=-1000\ncalibration_force_mn=9810\n";
    assert(parse_loadcell_config(valid, strlen(valid), c, error) == 0);
    int32_t f;
    assert(load_cell::force_mn(-900, c, f) && f == 9810);
    assert(load_cell::force_mn(1100, c, f) && f == -9810);
    assert(!load_cell::force_mn(8388607, c, f));
    const uint8_t neg[] = {0xff, 0xff, 0xff}, min[] = {0x80, 0, 0}, max[] = {0x7f,0xff,0xff};
    assert(load_cell::signed24(neg) == -1 && load_cell::signed24(min) == -8388608);
    assert(load_cell::signed24(max) == 8388607);
    assert(load_cell::input_uv(4194304, c) == 39062);
    c.gain = 1; assert(load_cell::input_uv(-4194304, c) == -2500000);
    for (const char* bad : {"version=1\nenabled=true\n", "version=1\nenabled=false\ngain=3\n", "version=1\nenabled=false\nzero_raw=2147483648\n", "version=1\nenabled=false\nzero_raw=10000000000000000000000\n", "version=1\nenabled=false\nversion=1\n", "version=1\nenabled=false\ncalibration_counts=1\n"}) {
        const auto before = c.gain;
        assert(parse_loadcell_config(bad, strlen(bad), c, error) < 0);
        assert(c.gain == before);
    }
    c.calibration_counts = 1; c.calibration_force_mn = INT32_MAX;
    assert(!load_cell::force_mn(1000, c, f));
    const char* disabled = "version=1\nenabled=false\n";
    assert(parse_loadcell_config(disabled, strlen(disabled), c, error) == 0 && !c.enabled);
    assert(!load_cell::force_mn(0, c, f));
    std::puts("Load-cell configuration, signed conversion, calibration and overflow checks passed");
}
