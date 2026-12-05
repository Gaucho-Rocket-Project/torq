#ifndef APP_SENSOR_LOGGING_H
#define APP_SENSOR_LOGGING_H

#include <stdint.h>
#include "sensor_protocol.hpp"

class Thermocouples;
class PressureTransducers;
class ADXL345;
class ADS1256;

namespace sensor_logging {

inline constexpr uint32_t ACCELEROMETER_POLL_US = 1000;

/**
 * @brief Initialize sensor acquisition infrastructure.
 *
 * Creates the acquisition workers and binds the sensor drivers.
 * Workers remain inactive until start() is called.
 *
 * @param thermocouples Thermocouple driver.
 * @param pressure Pressure transducer driver.
 * @param accelerometer Accelerometer driver.
 *
 * @return 0 on success, negative errno on failure.
 */
int initialize(
    Thermocouples& thermocouples,
    PressureTransducers& pressure,
    ADXL345& accelerometer,
    ADS1256* load_cell = nullptr
);

int start();
// Waits for all active workers to terminate their current operation.
int stop();
bool active();
// Live snapshot: reads at 1 Hz when stopped, uses worker caches while recording.
int snapshot(protocol::Sensors& sensors, protocol::LoadCell* load_cell = nullptr);

} // sensor_logging

#endif // APP_SENSOR_LOGGING_H
