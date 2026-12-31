#include "interface.hpp"
#include "sensors.hpp"
#include "util.hpp"

#include <cstdio>
#include <type_traits>

using messaging::Sensors;
using messaging::LoadCell;
using messaging::valid;
using testing::run_test;

// ============================================================
// Data model tests
// ============================================================

static void test_sensors_default()
{
    Sensors s{};

    CHECK(s.sequence == 0);
    CHECK(s.time_boot_ms == 0);
    CHECK(s.temperature_time_ms == 0);
    CHECK(s.pressure_time_ms == 0);
    CHECK(s.acceleration_time_ms == 0);
}

static void test_sensors_default_arrays()
{
    Sensors s{};

    for (auto v : s.temperature_mc) {
        CHECK(v == 0);
    }

    for (auto v : s.cold_junction_mc) {
        CHECK(v == 0);
    }

    for (auto v : s.pressure_ua) {
        CHECK(v == 0);
    }

    for (auto v : s.acceleration_mg) {
        CHECK(v == 0);
    }

    for (auto v : s.pressure_raw) {
        CHECK(v == 0);
    }

    for (auto v : s.acceleration_raw) {
        CHECK(v == 0);
    }

    for (auto v : s.tc_fault) {
        CHECK(v == 0);
    }
}

static void test_sensors_default_status()
{
    Sensors s{};

    CHECK(s.tc_enabled_mask == 0);
    CHECK(s.tc_valid_mask == 0);
    CHECK(s.cj_valid_mask == 0);
    CHECK(s.fault_valid_mask == 0);
    CHECK(s.pressure_valid_mask == 0);
    CHECK(s.acceleration_flags == 0);
    CHECK(s.logging == 0);
}

static void test_load_cell_default()
{
    LoadCell s{};

    CHECK(s.sequence == 0);
    CHECK(s.time_boot_ms == 0);
    CHECK(s.sample_time_ms == 0);
    CHECK(s.raw == 0);
    CHECK(s.input_uv == 0);
    CHECK(s.force_mn == 0);
    CHECK(s.error == 0);
    CHECK(s.flags == 0);
}

// ============================================================
// Basic validation tests
// ============================================================

static void test_default_sensors_valid()
{
    const Sensors s{};

    CHECK(valid(s));
}

static void test_default_load_cell_valid()
{
    const LoadCell s{};

    CHECK(valid(s));
}

// ============================================================
// Data type tests
// ============================================================

static void test_sensors_type_properties()
{
    CHECK(std::is_standard_layout_v<Sensors>);
    CHECK(std::is_trivially_copyable_v<Sensors>);
    CHECK(std::is_default_constructible_v<Sensors>);
}

static void test_load_cell_type_properties()
{
    CHECK(std::is_standard_layout_v<LoadCell>);
    CHECK(std::is_trivially_copyable_v<LoadCell>);
    CHECK(std::is_default_constructible_v<LoadCell>);
}

// ============================================================
// Test runner
// ============================================================

int main()
{
    run_test("sensors_default", test_sensors_default);
    run_test("sensors_default_arrays", test_sensors_default_arrays);
    run_test("sensors_default_status", test_sensors_default_status);
    run_test("load_cell_default", test_load_cell_default);
    run_test("default_sensors_valid", test_default_sensors_valid);
    run_test("default_load_cell_valid", test_default_load_cell_valid);
    run_test("sensors_type_properties", test_sensors_type_properties);
    run_test("load_cell_type_properties", test_load_cell_type_properties);

    std::printf("\nAll 8 interface tests passed.\n");

    return 0;
}
