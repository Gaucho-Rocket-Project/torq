#include "app/sensor_logging.hpp"

#include "drivers/thermocouples.hpp"
#include "drivers/pressure.hpp"
#include "drivers/adxl345.hpp"
#include "drivers/sd.hpp"
#include "drivers/rtc.hpp"

#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

#include <errno.h>
#include <string.h>

namespace {

constexpr uint32_t TEMPERATURE_PERIOD_US = 100000;
constexpr uint32_t PRESSURE_PERIOD_US = 1000;
constexpr uint32_t ACCELEROMETER_SAMPLE_US = 1000000 / ADXL345::RATE_HZ;

static_assert(1000000 % ADXL345::RATE_HZ == 0);
static_assert(
    CONFIG_SYS_CLOCK_TICKS_PER_SEC >= 1000,
    "1 kHz pressure acquisition requires at least 1000 kernel ticks/sec"
);

constexpr int PRESSURE_PRIORITY = 1;
constexpr int ACCELEROMETER_PRIORITY = 3;
constexpr int TEMPERATURE_PRIORITY = 5;
constexpr size_t THREAD_STACK_SIZE = 2048;

enum Mode {
    Stopped,
    Running,
    Stopping
};

atomic_t mode = Stopped;

K_MUTEX_DEFINE(control_mutex);

unsigned workers_pending = 0;

uint32_t acceleration_run = 0;

K_TIMER_DEFINE(temperature_timer, nullptr, nullptr);
K_TIMER_DEFINE(pressure_timer, nullptr, nullptr);
K_TIMER_DEFINE(accelerometer_timer, nullptr, nullptr);

K_SEM_DEFINE(temperature_start, 0, 1);
K_SEM_DEFINE(pressure_start, 0, 1);
K_SEM_DEFINE(accelerometer_start, 0, 1);
K_SEM_DEFINE(workers_stopped, 0, 3);

K_THREAD_STACK_DEFINE(temperature_stack, THREAD_STACK_SIZE);
K_THREAD_STACK_DEFINE(pressure_stack, THREAD_STACK_SIZE);
K_THREAD_STACK_DEFINE(accelerometer_stack, THREAD_STACK_SIZE);

k_thread temperature_thread;
k_thread pressure_thread;
k_thread accelerometer_thread;

Thermocouples* tc_driver = nullptr;
PressureTransducers* pressure_driver = nullptr;
ADXL345* accelerometer_driver = nullptr;

void timestamp_sample(storage::SensorSample& sample)
{
    sample.uptime_us = k_ticks_to_us_floor64(k_uptime_ticks());
    sample.uptime_ms = sample.uptime_us / 1000;
    const auto timestamp = rtc_clock::now();

    memcpy(
        sample.timestamp_utc,
        timestamp.utc,
        sizeof(sample.timestamp_utc)
    );
}

void acquire_temperature(storage::SensorSample& sample)
{
    for (size_t ch = 0; ch < Thermocouples::CHANNEL_COUNT; ++ch) {

        if (!tc_driver->channel_enabled(ch)) {
            continue;
        }

        const uint8_t bit = static_cast<uint8_t>(1U << ch);

        int ret = tc_driver->read_cold_junction(
            ch,
            sample.cold_junction_mc[ch]
        );
        if (ret == 0) {
            sample.cj_valid_mask |= bit;
        }

        Thermocouples::Reading reading{};
        ret = tc_driver->read(ch, reading);
        sample.tc_fault[ch] = reading.fault;

        if (ret == 0 || reading.fault != 0) {
            sample.fault_valid_mask |= bit;
        }

        if (ret == 0 && reading.valid) {
            sample.temperature_mc[ch] = reading.temperature_mc;
            sample.tc_valid_mask |= bit;
        }
    }
}

void acquire_pressure(storage::SensorSample& sample)
{
    PressureTransducers::Reading readings[PressureTransducers::CHANNEL_COUNT]{};

    (void)pressure_driver->read_all(readings, sample.pressure_valid_mask);

    for (size_t ch = 0; ch < PressureTransducers::CHANNEL_COUNT; ++ch) {

        if (!(sample.pressure_valid_mask & (1U << ch))) {
            continue;
        }
        sample.pressure_raw[ch] = readings[ch].raw;
        sample.pressure_ua[ch] = readings[ch].current_ua;
    }
}

void sampling_thread(void* argument, void*, void*)
{
    const bool pressure = argument != nullptr;

    k_timer* timer = pressure ? &pressure_timer : &temperature_timer;
    k_sem* start_signal = pressure ? &pressure_start : &temperature_start;

    while (true) {

        k_sem_take(start_signal, K_FOREVER);

        while (atomic_get(&mode) == Running) {

            const uint32_t expirations = k_timer_status_sync(timer);

            if (expirations == 0 || atomic_get(&mode) != Running) {
                break;
            }

            storage::SensorSample sample{};

            sample.type = pressure
                ? storage::SampleType::Pressure
                : storage::SampleType::Temperature;

            const uint32_t start_cycles = k_cycle_get_32();

            timestamp_sample(sample);

            if (pressure) {
                acquire_pressure(sample);
            } else {
                acquire_temperature(sample);
            }

            sample.acquisition_us = static_cast<uint32_t>(
                k_cyc_to_us_floor64(k_cycle_get_32() - start_cycles)
            );

            (void)storage::SDCard::instance().enqueue(sample);
        }
        k_sem_give(&workers_stopped);
    }
}

void acceleration_thread(void*, void*, void*)
{
    while (true) {

        k_sem_take(&accelerometer_start, K_FOREVER);

        uint64_t sequence = 0;
        uint32_t segment = 0;
        uint64_t segment_samples = 0;
        const uint32_t run = acceleration_run;

        while (atomic_get(&mode) == Running) {

            const uint32_t expirations = k_timer_status_sync(&accelerometer_timer);

            if (expirations == 0 ||atomic_get(&mode) != Running) {
                break;
            }

            // Drain at most one hardware FIFO depth.
            for (unsigned i = 0; i < ADXL345::FIFO_DEPTH && atomic_get(&mode) == Running; ++i) {

                const uint32_t start_cycles = k_cycle_get_32();

                storage::SensorSample sample{};

                sample.type = storage::SampleType::Acceleration;

                timestamp_sample(sample);

                ADXL345::Reading reading{};

                const int ret = accelerometer_driver->read(reading);

                if (ret < 0) {
                    if (ret != -EAGAIN) {
                        // A failed transfer may have consumed a FIFO entry.
                        ++segment;
                        segment_samples = 0;
                    }
                    break;
                }

                memcpy(
                    sample.acceleration_raw,
                    reading.raw,
                    sizeof(reading.raw)
                );

                memcpy(
                    sample.acceleration_mg,
                    reading.mg,
                    sizeof(reading.mg)
                );

                sample.acceleration_valid = true;

                sample.acceleration_fifo_overrun = reading.fifo_overrun;

                if (reading.fifo_overrun) {
                    ++segment;
                    segment_samples = 0;
                }

                sample.acceleration_run = run;
                sample.acceleration_sequence = sequence++;
                sample.acceleration_segment = segment;
                sample.acceleration_nominal_us = 
                    segment_samples++ * ACCELEROMETER_SAMPLE_US;
                sample.acceleration_odr_hz = ADXL345::RATE_HZ;

                sample.acquisition_us =
                    static_cast<uint32_t>(
                        k_cyc_to_us_floor64(k_cycle_get_32() - start_cycles)
                    );

                (void)storage::SDCard::instance().enqueue(sample);
            }
        }

        k_sem_give(&workers_stopped);
    }
}

} // namespace

namespace sensor_logging {

int initialize(
    Thermocouples& thermocouples,
    PressureTransducers& pressure,
    ADXL345& accelerometer
)
{
    k_mutex_lock(&control_mutex, K_FOREVER);

    if (tc_driver != nullptr) {
        k_mutex_unlock(&control_mutex);
        return -EALREADY;
    }

    tc_driver = &thermocouples;
    pressure_driver = &pressure;
    accelerometer_driver = &accelerometer;

    k_thread_create(
        &temperature_thread,
        temperature_stack,
        K_THREAD_STACK_SIZEOF(temperature_stack),
        sampling_thread,
        nullptr,
        nullptr,
        nullptr,
        TEMPERATURE_PRIORITY,
        0,
        K_NO_WAIT
    );

    k_thread_create(
        &pressure_thread,
        pressure_stack,
        K_THREAD_STACK_SIZEOF(pressure_stack),
        sampling_thread,
        &pressure_thread,
        nullptr,
        nullptr,
        PRESSURE_PRIORITY,
        0,
        K_NO_WAIT
    );

    k_thread_create(
        &accelerometer_thread,
        accelerometer_stack,
        K_THREAD_STACK_SIZEOF(accelerometer_stack),
        acceleration_thread,
        nullptr,
        nullptr,
        nullptr,
        ACCELEROMETER_PRIORITY,
        0,
        K_NO_WAIT
    );

    k_thread_name_set(
        &temperature_thread,
        "temperature"
    );

    k_thread_name_set(
        &pressure_thread,
        "pressure"
    );

    k_thread_name_set(
        &accelerometer_thread,
        "accelerometer"
    );

    k_mutex_unlock(&control_mutex);

    return 0;
}

int start()
{
    k_mutex_lock(&control_mutex, K_FOREVER);

    if (tc_driver == nullptr) {
        k_mutex_unlock(&control_mutex);
        return -ENODEV;
    }

    if (atomic_get(&mode) != Stopped) {
        k_mutex_unlock(&control_mutex);
        return -EALREADY;
    }

    const bool accelerometer_started =
        accelerometer_driver->ready() &&
        accelerometer_driver->clear_fifo() == 0;

    ++acceleration_run;

    k_sem_reset(&workers_stopped);

    workers_pending = accelerometer_started ? 3 : 2;

    atomic_set(&mode, Running);

    k_timer_start(
        &temperature_timer,
        K_NO_WAIT,
        K_USEC(TEMPERATURE_PERIOD_US)
    );

    k_timer_start(
        &pressure_timer,
        K_NO_WAIT,
        K_USEC(PRESSURE_PERIOD_US)
    );

    if (accelerometer_started) {

        k_timer_start(
            &accelerometer_timer,
            K_USEC(ACCELEROMETER_POLL_US),
            K_USEC(ACCELEROMETER_POLL_US)
        );

        k_sem_give(&accelerometer_start);
    }

    k_sem_give(&temperature_start);
    k_sem_give(&pressure_start);

    k_mutex_unlock(&control_mutex);

    return 0;
}

int stop()
{
    k_mutex_lock(&control_mutex, K_FOREVER);

    if (atomic_get(&mode) == Stopped) {
        k_mutex_unlock(&control_mutex);
        return 0;
    }

    atomic_set(&mode, Stopping);

    k_timer_stop(&temperature_timer);
    k_timer_stop(&pressure_timer);
    k_timer_stop(&accelerometer_timer);

    while (workers_pending > 0) {
        const int ret = k_sem_take(
            &workers_stopped,
            K_SECONDS(10)
        );

        if (ret < 0) {
            k_mutex_unlock(&control_mutex);
            return ret;
        }
        --workers_pending;
    }

    atomic_set(&mode, Stopped);

    k_mutex_unlock(&control_mutex);

    return 0;
}

bool active()
{
    return atomic_get(&mode) != Stopped;
}

} // sensor_logging