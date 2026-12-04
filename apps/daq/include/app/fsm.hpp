#ifndef APP_FSM_H
#define APP_FSM_H

#include <cstddef>
#include <cstdint>

#include <zephyr/kernel.h>
#include <zephyr/smf.h>

#include "app/telemetry.hpp"
#include "drivers/led.hpp"

class UART;
class Thermocouples;
class PressureTransducers;
class ADXL345;

/**
 * @brief Data acquisition application state machine.
 *
 * Manages the operating state and recording lifecycle
 * of the DAQ board.
 */
class FSM {
public:
    enum class State : uint8_t {
        IDLE,
        LOGGING,
        STOPPING,
        ERROR,
        EJECTED
    };

    enum class Event : uint8_t {
        START_LOGGING,
        STOP_LOGGING,
        EJECT_SD
    };

    /**
     * @brief Construct the application state machine.
     *
     * All referenced objects must remain valid for the
     * lifetime of the FSM.
     */
    FSM(
        LED& led,
        UART& uart,
        k_mutex& tx_mutex,
        Thermocouples& thermocouples,
        PressureTransducers& pressure,
        ADXL345& accelerometer
    );

    /**
     * @brief Initialize the application state machine.
     *
     * Must be called once from the application thread
     * before calling step().
     *
     * @return 0 on success.
     * @return Negative errno on failure.
     */
    int start();
    
    /**
     * @brief Execute the current state handler.
     *
     * Must be called exclusively by the FSM owner thread.
     *
     * @return SMF execution result.
     */
    int step();

    /**
     * @brief Submit an event to the state machine.
     *
     * This operation is nonblocking.
     *
     * @param event Event to submit.
     * @return 0 on success, negative error code otherwise.
     */
    int post(Event event);

    bool is_logging() const;
    
    // Call from the FSM owner thread.
    State state() const;
    int last_error() const;

private:
    static constexpr std::size_t EVENT_QUEUE_SIZE = 8;
    static constexpr std::size_t STATE_COUNT = 5;

    static constexpr std::size_t to_index(State state)
    {
        return static_cast<std::size_t>(state);
    }

    struct Context {
        struct smf_ctx smf{};
        FSM* app = nullptr;
    };

    Context ctx_{};
    LED& led_;

    TelemetryTask telemetry_;
    Thermocouples& thermocouples_;
    PressureTransducers& pressure_;
    ADXL345& accelerometer_;

    State state_ = State::IDLE;
    bool idle_initialized_ = false;
    int last_error_ = 0;

    struct k_msgq event_queue_{};
    char event_buffer_[EVENT_QUEUE_SIZE * sizeof(Event)]{};
    static const struct smf_state states_[STATE_COUNT];
    static Context& context(void* obj);

    bool next_event(Event& event);
    void transition(State state);
    void fail(int error);
    int startup_fail(int error);

    // IDLE
    static void idle_entry(void* obj);
    static smf_state_result idle_run(void* obj);
    // LOGGING
    static void logging_entry(void* obj);
    static smf_state_result logging_run(void* obj);
    // STOPPING
    static smf_state_result stopping_run(void* obj);
    // ERROR
    static void error_entry(void* obj);
    static smf_state_result error_run(void* obj);
};

#endif // APP_FSM_H
