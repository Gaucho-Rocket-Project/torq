#ifndef APP_FSM_H
#define APP_FSM_H

#include <cstddef>
#include <cstdint>

#include <zephyr/kernel.h>
#include <zephyr/smf.h>

#include "drivers/led.hpp"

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
        ERROR
    };

    enum class Event : uint8_t {
        START_LOGGING,
        STOP_LOGGING
    };

    /**
     * @brief Construct the application state machine.
     *
     * @param led Board status LED.
     */
    explicit FSM(LED& led);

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
    static constexpr std::size_t STATE_COUNT = 4;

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

    State state_ = State::IDLE;
    int last_error_ = 0;

    struct k_msgq event_queue_{};
    char event_buffer_[EVENT_QUEUE_SIZE * sizeof(Event)]{};
    static const struct smf_state states_[STATE_COUNT];
    static Context& context(void* obj);

    bool next_event(Event& event);
    void transition(State state);
    void fail(int error);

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