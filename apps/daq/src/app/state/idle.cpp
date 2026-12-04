#include "app/fsm.hpp"
#include "app/config.hpp"
#include "app/system_log.hpp"
#include "app/sensor_logging.hpp"
#include "bsp.hpp"

#include "drivers/sd.hpp"
#include "drivers/thermocouples.hpp"
#include "drivers/pressure.hpp"
#include "drivers/adxl345.hpp"

int initialize_pressure(PressureTransducers& pressure) {
    const int pressure_ret = pressure.init();
    if (pressure_ret < 0) {
        SYS_LOG_ERR("Pressure ADC initialization failed: %d", pressure_ret);
        return pressure_ret;
    }
    SYS_LOG_INF("Pressure ADC inputs initialized (PC0-PC3, 130 ohm shunts)");
    return 0;
}

int initialize_axl(ADXL345& accelerometer, bool enabled) {
    if(!enabled) {
        SYS_LOG_INF("ADXL345 initialization skipped");
        return 0;
    }

    const int accel_ret = accelerometer.init();
    if (accel_ret < 0) {
        const auto& failure = accelerometer.startup_status();
        SYS_LOG_ERR(
            "ADXL345 initialization failed (%d): %s; register 0x%02X",
            accel_ret,
            failure.stage,
            failure.reg
        );

        if (failure.readback_valid) {
            SYS_LOG_ERR(
                "ADXL345 readback: 0x%02X (expected 0x%02X)",
                failure.actual,
                failure.expected
            );
        }
        if (failure.bus_stage) {
            SYS_LOG_ERR(
                "ADXL345 bus operation: %s",
                failure.bus_stage
            );
        }
        return accel_ret;
    }
    SYS_LOG_INF(
        "ADXL345 ready on CS%u/Y%u: %u Hz, full resolution, +/-16 g",
        bsp::accelerometer_decoder_address, 
        bsp::accelerometer_decoder_address,
        ADXL345::RATE_HZ
    );
    return 0;
}

void FSM::idle_entry(void* obj)
{
    auto& app = *context(obj).app;
    auto& sd = storage::SDCard::instance();
    auto& thermocouples = app.thermocouples_;
    auto& pressure = app.pressure_;
    auto& accelerometer = app.accelerometer_;

    SYS_LOG_INF("DAQ entered IDLE state <DEBUG MODE 4>");

    if (app.idle_initialized_) {
        return;
    }

    ThermocoupleConfig tc_config{};
    int config_ret = 0;
    const int present = sd.card_present();
    SYS_LOG_INF("SD card detect: %d (1=present, 0=absent)", present);

    if (present == 1) {
        config_ret = sd.mount();
        if (config_ret == 0) {
            config_ret = load_tc_config(sd, tc_config);
            if(config_ret < 0) {
                SYS_LOG_ERR("TC Config load failed: %d", config_ret);
                app.last_error_ = config_ret;
                return;
            }
        } else {
            SYS_LOG_ERR("SD card mount failed: %d", config_ret);
            app.last_error_ = config_ret;
            return;
        }
    }  else if (present == 0) {
        SYS_LOG_WRN("No SD card; using all four channels, Type K");
    } else {
        config_ret = present;
        SYS_LOG_ERR("SD card detection failed: %d", config_ret);
        app.last_error_ = config_ret;
        return;
    }

    if (config_ret == 0) {
        for (size_t ch = 0; ch < Thermocouples::CHANNEL_COUNT; ++ch) {
            SYS_LOG_INF(
                "TC%u requested: %s, type %s",
                static_cast<unsigned>(ch + 1),
                tc_config.channels[ch].enabled ? "enabled" : "disabled",
                thermocouple_type_name(tc_config.channels[ch].type)
            );
        }
    }
    
    if (config_ret == 0) {
        const int thermo_ret = thermocouples.init(tc_config);

        if (thermo_ret < 0) {
            const auto& startup = thermocouples.startup_status();

            SYS_LOG_ERR(
                "MAX31856 initialization failed (%d): %s",
                thermo_ret,
                startup.stage ? startup.stage : "Unknown"
            );

            if (startup.channel < Thermocouples::CHANNEL_COUNT) {
                SYS_LOG_ERR(
                    "Failed TC%u / decoder Y%u",
                    static_cast<unsigned>(startup.channel + 1),
                    static_cast<unsigned>(
                        bsp::thermocouple_decoder_addresses[startup.channel]
                    )
                );
            }

            if (startup.bus_stage) {
                SYS_LOG_ERR("MAX31856 bus operation: %s", startup.bus_stage);
            }

            if (startup.cr0_valid && startup.cr1_valid) {
                SYS_LOG_ERR(
                    "MAX31856 readback: CR0 0x%02X (expected 0x%02X), "
                    "CR1 0x%02X (expected 0x%02X)",
                    static_cast<unsigned>(startup.cr0),
                    static_cast<unsigned>(startup.expected_cr0),
                    static_cast<unsigned>(startup.cr1),
                    static_cast<unsigned>(startup.expected_cr1)
                );
            }
            app.last_error_ = thermo_ret;
            return;
        } else {
            SYS_LOG_INF(
                "Enabled MAX31856 amplifiers ready (mask 0x%02X)",
                static_cast<unsigned>(thermocouples.enabled_mask())
            );
        }
    } else {
        SYS_LOG_WRN("Thermocouple initialization skipped: %d", config_ret);
    }

    const int pressure_ret = initialize_pressure(pressure);
    if (pressure_ret < 0) {
        app.last_error_ = pressure_ret;
        return;
    }
    
    
    const int accel_ret = initialize_axl(accelerometer, false);
    if (accel_ret < 0) {
        app.last_error_ = accel_ret;
        return;
    }

    const int ret = sensor_logging::initialize(
        app.thermocouples_,
        app.pressure_,
        app.accelerometer_
    );

    if (ret < 0) {
        app.last_error_ = ret;
        SYS_LOG_ERR("Sensor logger initialization failed: %d", ret);
        return;
    }
    app.idle_initialized_ = true;
    SYS_LOG_INF("Sensor logging workers initialized");
}

smf_state_result FSM::idle_run(void* obj)
{
    auto& app = *context(obj).app;

    Event event;

    if (!app.next_event(event)) {
        return SMF_EVENT_HANDLED;
    }

    if(event == Event::START_LOGGING) {
        app.transition(State::LOGGING);
    } else if (event == Event::EJECT_SD) {
        app.transition(State::STOPPING);
    }

    return SMF_EVENT_HANDLED;
}
