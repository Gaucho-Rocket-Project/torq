#ifdef NDEBUG
#undef NDEBUG
#endif
#include "drivers/utils/sample_csv.hpp"
#include <cassert>
#include <string>
#include <vector>
#include <cstdio>
std::vector<std::string> cells(std::string s) {
    s.erase(s.size() - 2); std::vector<std::string> v;
    size_t start = 0;
    while (true) {
        const auto end = s.find(',', start);
        v.push_back(s.substr(start, end - start));
        if (end == s.npos) return v;
        start = end + 1;
    }
}
int main() {
    storage::SensorSample s;
    s.type = storage::SampleType::LoadCell;
    s.load_cell_raw = -1234; s.load_cell_uv = -735; s.load_cell_force_mn = 9807;
    s.load_cell_flags = 3;
    char buf[storage::CSV_LINE_SIZE];
    assert(storage::format_sensor_csv(s, buf, sizeof(buf)) > 0);
    auto row = cells(buf), header = cells(storage::CSV_HEADER);
    assert(row.size() == 42 && row.size() == header.size() && row[2] == "load_cell");
    for (unsigned i = 5; i < 37; ++i) assert(row[i].empty());
    assert(row[37] == "-1234" && row[38] == "-735" && row[39] == "9807" && row[40] == "3" && row[41] == "0");
    s.load_cell_flags = 1;
    assert(storage::format_sensor_csv(s, buf, sizeof(buf)) > 0 && cells(buf)[39].empty());
    s.load_cell_flags = 0; s.load_cell_error = -ETIMEDOUT;
    assert(storage::format_sensor_csv(s, buf, sizeof(buf)) > 0);
    row = cells(buf); assert(row[37].empty() && row[38].empty() && row[39].empty());
    assert(row[41] == std::to_string(-ETIMEDOUT));
    s = {}; s.type = storage::SampleType::Pressure; s.pressure_valid_mask = 1;
    assert(storage::format_sensor_csv(s, buf, sizeof(buf)) > 0);
    row = cells(buf); assert(row[17] == "0");
    for (unsigned i = 37; i < 42; ++i) assert(row[i].empty());
    assert(storage::format_sensor_csv(s, buf, 10) == -ENOSPC);
    std::puts("Load-cell CSV validity, calibration blanks, errors and column alignment passed");
}
